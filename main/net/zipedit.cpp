#include "zipedit.h"

#include <algorithm>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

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

struct Record {
  std::vector<uint8_t> raw;
  std::string name;  // as zipEntries gives it
  std::string stored;
};  // central directory record

static bool readAt(FILE * f, uint32_t at, void * p, size_t n) {
  return fseek(f, at, SEEK_SET) == 0 && fread(p, 1, n, f) == n;
}

bool zipRewrite(std::string const & zip, std::string const & entry, std::string const & newName,
                std::string const & out, std::function<void(int percent)> const & progress) {
  FILE * in = fopen(zip.c_str(), "rb");
  if (!in) return false;
  fseek(in, 0, SEEK_END);
  long size = ftell(in);
  uint8_t e[22];
  long eocd = size >= 22 ? zipEnd(in, size, e) : -1;
  if (eocd < 0) {
    fclose(in);
    return false;
  }
  bool ok = true;
  uint16_t count = u16(e + 10);
  uint32_t cdSize = u32(e + 12), cdOffset = u32(e + 16);
  std::vector<uint8_t> comment(std::min<long>(u16(e + 20), size - eocd - 22));
  if (!comment.empty() && !readAt(in, eocd + 22, comment.data(), comment.size())) {
    fclose(in);
    return false;
  }
  if (count == 0xFFFF || cdOffset == 0xFFFFFFFF || cdOffset > (uint32_t)size || cdSize > (uint32_t)size - cdOffset ||
      count > MAX_ZIP_ENTRIES) {
    fclose(in);
    return false;
  }
  // asked for with malloc: a `new` that fails restarts the board
  std::unique_ptr<uint8_t, void (*)(void *)> directory((uint8_t *)malloc(cdSize ? cdSize : 1), free);
  uint8_t * const cd = directory.get();
  if (!cd || !readAt(in, cdOffset, cd, cdSize)) {
    fclose(in);
    return false;
  }

  std::vector<Record> records;
  bool found = false;
  for (size_t p = 0; p < cdSize;) {
    if (p + 46 > cdSize || u32(&cd[p]) != 0x02014b50 || records.size() >= MAX_ZIP_ENTRIES) {
      fclose(in);
      return false;
    }
    size_t len = 46 + u16(&cd[p + 28]) + u16(&cd[p + 30]) + u16(&cd[p + 32]);
    if (p + len > cdSize) {
      fclose(in);
      return false;
    }
    Record r;
    r.raw.assign(cd + p, cd + p + len);
    r.stored.assign((const char *)&cd[p + 46], u16(&cd[p + 28]));
    r.name = zipName(r.stored, u16(&cd[p + 8]) & 0x800);
    if (r.name == entry) found = true;
    if (!newName.empty() && r.name == newName && newName != entry) {
      fclose(in);
      return false;
    }
    records.push_back(r);
    p += len;
  }
  if (!found) {
    fclose(in);
    return false;
  }

  FILE * o = fopen(out.c_str(), "wb");
  if (!o) {
    fclose(in);
    return false;
  }
  std::vector<uint8_t> central;
  uint32_t written = 0, total = 0, done = 0;
  uint16_t kept = 0;
  for (auto const & r : records) total += u32(&r.raw[20]);
  // only while it runs (no exceptions on the ESP32: malloc, checked)
  const size_t BUF = 4096;
  uint8_t * buf = (uint8_t *)malloc(BUF);
  if (!buf) {
    fclose(in);
    fclose(o);
    remove(out.c_str());
    return false;
  }
  for (auto & r : records) {
    if (r.name == entry && newName.empty()) continue;
    bool renamed = r.name == entry;
    const std::string & name = renamed ? newName : r.stored;
    // the new name is UTF-8, and says so; the others stay as they were written
    uint16_t utf8Mark = renamed ? 0x800 : 0;
    uint8_t * c = r.raw.data();
    uint32_t local = u32(c + 42), compressed = u32(c + 20);
    uint8_t h[30];
    if (!readAt(in, local, h, 30) || u32(h) != 0x04034b50) {
      ok = false;
      break;
    }
    std::vector<uint8_t> extra(u16(h + 28));
    if (!extra.empty() && !readAt(in, local + 30 + u16(h + 26), extra.data(), extra.size())) {
      ok = false;
      break;
    }
    uint32_t data = local + 30 + u16(h + 26) + u16(h + 28);
    // sizes and CRC from the central directory, so no data descriptor is needed after the data
    put16(h + 6, (u16(h + 6) & ~8) | utf8Mark);
    memcpy(h + 14, c + 16, 12);
    put16(h + 26, name.size());
    uint32_t at = written;
    ok = fwrite(h, 1, 30, o) == 30 && fwrite(name.data(), 1, name.size(), o) == name.size() &&
         (extra.empty() || fwrite(extra.data(), 1, extra.size(), o) == extra.size());
    written += 30 + name.size() + extra.size();
    ok = ok && fseek(in, data, SEEK_SET) == 0;
    for (uint32_t left = compressed; ok && left > 0;) {
      size_t n = left < BUF ? left : BUF;
      ok = fread(buf, 1, n, in) == n && fwrite(buf, 1, n, o) == n;
      left -= n;
      written += n;
      done += n;
      if (progress && total) progress((int)((uint64_t)done * 100 / total));
    }
    if (!ok) break;
    // central record: new name, offset, no data descriptor
    std::vector<uint8_t> rec(c, c + 46);
    put16(&rec[8], (u16(&rec[8]) & ~8) | utf8Mark);
    put16(&rec[28], name.size());
    put32(&rec[42], at);
    rec.insert(rec.end(), name.begin(), name.end());
    rec.insert(rec.end(), r.raw.begin() + 46 + r.stored.size(), r.raw.end());  // extra and comment
    central.insert(central.end(), rec.begin(), rec.end());
    ++kept;
  }
  free(buf);
  fclose(in);
  uint8_t end[22] = { 0x50, 0x4b, 0x05, 0x06 };
  put16(end + 8, kept);
  put16(end + 10, kept);
  put32(end + 12, central.size());
  put32(end + 16, written);
  put16(end + 20, comment.size());
  // a zip left with no entries has no directory to write: its data() may be null
  ok = ok && (central.empty() || fwrite(central.data(), 1, central.size(), o) == central.size()) &&
       fwrite(end, 1, 22, o) == 22 &&
       (comment.empty() || fwrite(comment.data(), 1, comment.size(), o) == comment.size());
  ok = fclose(o) == 0 && ok;
  if (!ok) remove(out.c_str());
  return ok;
}

bool zipData(std::string const & zip, std::string const & entry, ZipData & d) {
  std::vector<ZipEntry> entries;
  if (!zipEntries(zip, entries)) return false;
  for (auto const & e : entries) {
    if (e.name != entry) continue;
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
