#include "zipedit.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "binfile.h"
#include "charset.h"

static uint16_t u16(const uint8_t * p) { return p[0] | p[1] << 8; }
static uint32_t u32(const uint8_t * p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void put16(uint8_t * p, uint16_t v) {
  p[0] = v;
  p[1] = v >> 8;
}
static void put32(uint8_t * p, uint32_t v) {
  p[0] = v;
  p[1] = v >> 8;
  p[2] = v >> 16;
  p[3] = v >> 24;
}

bool zipEntryName(std::string const & name) {
  if (name.empty() || name.size() > 255 || name[0] == '/' || name.back() == '/') return false;
  size_t from = 0;
  for (;;) {
    size_t slash = name.find('/', from);
    std::string part = name.substr(from, slash == std::string::npos ? std::string::npos : slash - from);
    if (part.empty() || part == "." || part == "..") return false;
    if (slash == std::string::npos) break;
    from = slash + 1;
  }
  for (unsigned char c : name)
    if (c < 32 || c == '\\') return false;
  return true;
}

static bool readAt(FILE * f, uint32_t at, void * p, size_t n) {
  return fseek(f, at, SEEK_SET) == 0 && fread(p, 1, n, f) == n;
}

// The work of zipRewrite. Nothing that grows with the zip is held but the new place of each entry: the
// directory is read again for the end of the new file
struct Rewrite {
  static constexpr size_t BUF = 4096;
  static constexpr uint32_t LONGEST = 1000;  // a longer name is not one that was asked for (ZipDir)
  static constexpr uint32_t GONE = 0xFFFFFFFF;
  FILE *in = nullptr, *out = nullptr;
  uint8_t * buf = nullptr;
  uint32_t * places = nullptr;
  std::string const &entry, &newName;
  uint32_t dir = 0, dirSize = 0, written = 0;
  uint16_t count = 0;

  Rewrite(std::string const & entry, std::string const & newName) : entry(entry), newName(newName) {}
  ~Rewrite() {
    if (in) fclose(in);
    if (out) fclose(out);
    free(buf);
    free(places);
  }

  bool write(const void * p, size_t n) {
    written += n;
    return fwrite(p, 1, n, out) == n;
  }

  bool copy(uint32_t from, uint32_t n, std::function<void(uint32_t)> const & copied = nullptr) {
    if (n && fseek(in, from, SEEK_SET) != 0) return false;
    while (n) {
      uint32_t piece = n < BUF ? n : BUF;
      if (fread(buf, 1, piece, in) != piece || !write(buf, piece)) return false;
      n -= piece;
      if (copied) copied(piece);
    }
    return true;
  }

  // Each record of the directory: its first 46 bytes, where it is and the name as ZipDir gives it (empty if it is too
  // long). False if one is damaged or `each` says so
  bool walk(std::function<bool(int i, uint8_t * c, uint32_t at, std::string const & name)> const & each) {
    uint32_t p = 0;
    int i = 0;
    for (; p < dirSize; ++i) {
      uint8_t c[46];
      if (i >= count || dirSize - p < 46 || !readAt(in, dir + p, c, 46) || u32(c) != 0x02014b50) return false;
      uint32_t length = u16(c + 28), all = 46 + length + u16(c + 30) + u16(c + 32);
      if (all > dirSize - p) return false;
      std::string name(length <= LONGEST ? length : 0, 0);
      if (!name.empty() && fread(&name[0], 1, name.size(), in) != name.size()) return false;
      if (!each(i, c, dir + p, zipName(name, u16(c + 8) & 0x800))) return false;
      p += all;
    }
    return true;
  }

  bool run(std::string const & zip, std::string const & to, std::function<void(int percent)> const & progress);
};

bool Rewrite::run(std::string const & zip, std::string const & to, std::function<void(int percent)> const & progress) {
  // asked for with malloc: a `new` that fails restarts the board
  buf = (uint8_t *)malloc(BUF);
  if (!buf || !(in = fopen(zip.c_str(), "rb"))) return false;
  fseek(in, 0, SEEK_END);
  long size = ftell(in);
  uint8_t e[22];
  long eocd = size >= 22 ? zipEnd(in, size, e) : -1;
  if (eocd < 0) return false;
  count = u16(e + 10);
  dirSize = u32(e + 12);
  dir = u32(e + 16);
  uint32_t comment = std::min<long>(u16(e + 20), size - eocd - 22);
  if (dir > (uint32_t)size || dirSize > (uint32_t)size - dir || count > MAX_ZIP_ENTRIES) return false;
  places = (uint32_t *)malloc((count + 1) * sizeof(uint32_t));
  if (!places) return false;

  bool found = false;
  uint32_t total = 0, done = 0;
  if (!walk([&](int i, uint8_t * c, uint32_t, std::string const & name) {
        places[i] = GONE;
        if (name == entry)
          found = true;
        else if (!newName.empty() && name == newName)
          return false;
        total += u32(c + 20);
        return true;
      }) ||
      !found || !(out = fopen(to.c_str(), "wb")))
    return false;

  uint16_t kept = 0;
  bool ok = walk([&](int i, uint8_t * c, uint32_t at, std::string const & name) {
    bool renamed = name == entry;
    if (renamed && newName.empty()) return true;
    uint8_t h[30];
    uint32_t local = u32(c + 42);
    if (!readAt(in, local, h, 30) || u32(h) != 0x04034b50) return false;
    uint32_t nameLength = u16(h + 26), extra = u16(h + 28), stored = u16(c + 28);
    // sizes and CRC from the central directory, so no data descriptor is needed after the data. The new name is
    // UTF-8, and says so; the others stay as they were written
    put16(h + 6, (u16(h + 6) & ~8) | (renamed ? 0x800 : 0));
    memcpy(h + 14, c + 16, 12);
    put16(h + 26, renamed ? newName.size() : stored);
    places[i] = written;
    ++kept;
    return write(h, 30) && (renamed ? write(newName.data(), newName.size()) : copy(at + 46, stored)) &&
           copy(local + 30 + nameLength, extra) && copy(local + 30 + nameLength + extra, u32(c + 20), [&](uint32_t n) {
             done += n;
             if (progress && total) progress((int)((uint64_t)done * 100 / total));
           });
  });
  uint32_t newDir = written;
  // the directory: new name, places, no data descriptor
  ok = ok && walk([&](int i, uint8_t * c, uint32_t at, std::string const & name) {
         if (places[i] == GONE) return true;
         bool renamed = name == entry;
         uint32_t stored = u16(c + 28), rest = u16(c + 30) + u16(c + 32);
         put16(c + 8, (u16(c + 8) & ~8) | (renamed ? 0x800 : 0));
         if (renamed) put16(c + 28, newName.size());
         put32(c + 42, places[i]);
         return write(c, 46) && (renamed ? write(newName.data(), newName.size()) : copy(at + 46, stored)) &&
                copy(at + 46 + stored, rest);  // extra and comment
       });
  uint8_t end[22] = { 0x50, 0x4b, 0x05, 0x06 };
  put16(end + 8, kept);
  put16(end + 10, kept);
  put32(end + 12, written - newDir);
  put32(end + 16, newDir);
  put16(end + 20, comment);
  ok = ok && write(end, 22) && copy(eocd + 22, comment);
  ok = fclose(out) == 0 && ok;
  out = nullptr;
  if (!ok) remove(to.c_str());
  return ok;
}

bool zipRewrite(std::string const & zip, std::string const & entry, std::string const & newName,
                std::string const & out, std::function<void(int percent)> const & progress) {
  return Rewrite(entry, newName).run(zip, out, progress);
}

bool zipData(std::string const & zip, std::string const & entry, ZipData & d) {
  ZipDir dir;
  ZipEntry e;
  if (!dir.open(zip)) return false;
  while (dir.next(e)) {
    if (e.name != entry) continue;
    dir.pause();
    FILE * f = fopen(zip.c_str(), "rb");
    if (!f) return false;
    uint8_t h[30];
    bool ok = readAt(f, e.localHeader, h, 30) && u32(h) == 0x04034b50;
    fclose(f);
    if (!ok) return false;
    d.start = e.localHeader + 30 + u16(h + 26) + u16(h + 28);
    d.compressed = e.compressed;
    d.size = e.size;
    d.method = e.method;
    d.crc = e.crc;
    return true;
  }
  return false;
}
