#include "files.h"

#include <algorithm>
#include <dirent.h>
#include <functional>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "emulators.h"
#include "sha256.h"
#include "text.h"

#ifdef ESP_PLATFORM
#include "ff.h"
#endif

static bool knownEmulator(std::string const & e) {
  const EmulatorInfo * k = findEmulator(e);
  return k && k->key == e;
}

std::string firmwarePath(std::string const & relative, bool firmware) {
  std::vector<std::string> parts = split(relative, '/');
  if (parts.size() < 2 || parts.size() > 5 || !knownEmulator(parts[0])) return "";
  for (size_t i = 1; i < parts.size(); ++i) {
    std::string const & p = parts[i];
    if (p.empty() || p.size() > MAX_NAME || p[0] == '.' || p.back() == ' ' || p.back() == '.') return "";
    for (unsigned char c : p)
      if (c < 32 || strchr("\\:*?\"<>|", c)) return "";
  }
  std::string const & name = parts.back();
  if (endsWithNoCase(name, UPLOAD_SUFFIX)) return "";
  if (firmware && !endsWithNoCase(name, ".bin") && !endsWithNoCase(name, ".upg") && !endsWithNoCase(name, ".zip"))
    return "";
  return FIRMWARES_DIR "/" + relative;
}

static void walk(std::string const & dir, std::string const & rel, int depth,
                 std::function<void(std::string const &, std::string const &, struct stat const &)> const & f) {
  DIR * d = opendir(dir.c_str());
  if (!d) return;
  while (struct dirent * e = readdir(d)) {
    if (e->d_name[0] == '.') continue;
    std::string abs = dir + "/" + e->d_name, r = rel + "/" + e->d_name;
    struct stat st;
    if (stat(abs.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      if (depth < 3) walk(abs, r, depth + 1, f);
    } else
      f(abs, r, st);
  }
  closedir(d);
}

void eachFirmware(std::string const & emulator, std::function<void(std::string const &)> const & f) {
  if (!knownEmulator(emulator)) return;
  walk(FIRMWARES_DIR "/" + emulator, emulator, 0, [&](std::string const &, std::string const & r, struct stat const &) {
    if (!endsWithNoCase(r, UPLOAD_SUFFIX)) f(r);
  });
}

std::vector<FileInfo> listFirmwares(std::string const & emulator) {
  std::vector<FileInfo> out;
  if (!knownEmulator(emulator)) return out;
  walk(FIRMWARES_DIR "/" + emulator, emulator, 0,
       [&](std::string const &, std::string const & r, struct stat const & st) {
         if (!endsWithNoCase(r, UPLOAD_SUFFIX)) out.push_back({ r, (uint32_t)st.st_size, (int64_t)st.st_mtime });
       });
  std::sort(out.begin(), out.end(), [](FileInfo const & a, FileInfo const & b) { return a.path < b.path; });
  return out;
}

void removePartial(std::string const & emulator) {
  walk(FIRMWARES_DIR "/" + emulator, emulator, 0,
       [](std::string const & abs, std::string const & r, struct stat const &) {
         if (endsWithNoCase(r, UPLOAD_SUFFIX)) remove(abs.c_str());
       });
}

bool makeParents(std::string const & absolute) {
  for (size_t at = sizeof(FIRMWARES_DIR); (at = absolute.find('/', at)) != std::string::npos; ++at) {
    std::string dir = absolute.substr(0, at);
    struct stat st;
    if (stat(dir.c_str(), &st) == 0) {
      if (!S_ISDIR(st.st_mode)) return false;
    } else if (mkdir(dir.c_str(), 0777) != 0)
      return false;
  }
  return true;
}

void removeEmptyParents(std::string const & absolute) {
  std::string dir = absolute;
  for (;;) {
    dir = dir.substr(0, dir.rfind('/'));
    // the emulator folder itself stays
    if (dir.size() <= sizeof(FIRMWARES_DIR) || dir.find('/', sizeof(FIRMWARES_DIR)) == std::string::npos) return;
    if (rmdir(dir.c_str()) != 0) return;  // not empty
  }
}

// The folder of the loader, by any of the names the card answers to: FatFs also finds a folder by its
// short name (LOADER~1)
static bool loaderFolder(std::string const & first) {
  if (strcasecmp(first.c_str(), ".loader") == 0) return true;
#ifdef ESP_PLATFORM
  std::unique_ptr<FILINFO> info(new FILINFO);
  if (f_stat(("0:/" + first).c_str(), info.get()) == FR_OK && strcasecmp(info->fname, ".loader") == 0) return true;
#endif
  return false;
}

std::string sdPath(std::string const & relative, bool write) {
  if (relative.empty()) return write ? "" : SD_ROOT;
  std::vector<std::string> parts = split(relative, '/');
  if (parts.size() > 10) return "";
  for (auto const & p : parts) {
    // FAT drops the spaces and the dots a name ends with: ".loader." would be ".loader" ("." and ".." end with one)
    if (p.empty() || p.size() > MAX_NAME || p.back() == ' ' || p.back() == '.') return "";
    for (unsigned char c : p)
      if (c < 32 || strchr("\\:*?\"<>|", c)) return "";
  }
  if (endsWithNoCase(parts.back(), UPLOAD_SUFFIX)) return "";
  if (write && loaderFolder(parts[0])) return "";
  return SD_ROOT "/" + relative;
}

#ifdef ESP_PLATFORM
bool SdDir::open(std::string const & absolute) {
  close();
  FF_DIR * d = new FF_DIR;
  // the only card is drive 0; its paths go without the point where it is mounted
  if (f_opendir(d, ("0:" + absolute.substr(sizeof(SD_ROOT) - 1)).c_str()) != FR_OK) {
    delete d;
    return false;
  }
  dir = d;
  return true;
}

bool SdDir::next(SdEntry & e) {
  std::unique_ptr<FILINFO> info(new FILINFO);  // 300 bytes, out of the stack
  while (dir && f_readdir((FF_DIR *)dir, info.get()) == FR_OK && info->fname[0]) {
    if (endsWithNoCase(info->fname, UPLOAD_SUFFIX)) continue;
    struct tm t = {};
    t.tm_year = (info->fdate >> 9) + 80;
    t.tm_mon = ((info->fdate >> 5) & 15) - 1;
    t.tm_mday = info->fdate & 31;
    t.tm_hour = info->ftime >> 11;
    t.tm_min = (info->ftime >> 5) & 63;
    t.tm_sec = (info->ftime & 31) * 2;
    t.tm_isdst = -1;
    e.name = info->fname;
    e.dir = info->fattrib & AM_DIR;
    e.size = e.dir ? 0 : (uint32_t)info->fsize;
    e.time = mktime(&t);
    return true;
  }
  return false;
}

void SdDir::close() {
  if (!dir) return;
  f_closedir((FF_DIR *)dir);
  delete (FF_DIR *)dir;
  dir = nullptr;
}
#else
bool SdDir::open(std::string const & absolute) {
  close();
  path = absolute;
  dir = opendir(absolute.c_str());
  return dir != nullptr;
}

bool SdDir::next(SdEntry & e) {
  while (struct dirent * d = dir ? readdir((DIR *)dir) : nullptr) {
    e.name = d->d_name;
    struct stat st;
    if (e.name == "." || e.name == ".." || endsWithNoCase(e.name, UPLOAD_SUFFIX) ||
        stat((path + "/" + e.name).c_str(), &st) != 0)
      continue;
    e.dir = S_ISDIR(st.st_mode);
    e.size = e.dir ? 0 : (uint32_t)st.st_size;
    e.time = (int64_t)st.st_mtime;
    return true;
  }
  return false;
}

void SdDir::close() {
  if (dir) closedir((DIR *)dir);
  dir = nullptr;
}
#endif

bool sdList(std::string const & absolute, std::vector<SdEntry> & out) {
  SdDir d;
  if (!d.open(absolute)) return false;
  SdEntry e;
  while (d.next(e)) out.push_back(e);
  std::sort(out.begin(), out.end(), [](SdEntry const & a, SdEntry const & b) {
    if (a.dir != b.dir) return a.dir;
    return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
  });
  return true;
}

static bool removeTree(std::string const & absolute, int depth) {
  struct stat st;
  if (stat(absolute.c_str(), &st) != 0) return false;
  if (!S_ISDIR(st.st_mode)) return remove(absolute.c_str()) == 0;
  if (depth > 12) return false;
  std::vector<SdEntry> inside;
  bool ok = sdList(absolute, inside);
  // partial uploads are not listed: they go too
  if (DIR * d = opendir(absolute.c_str())) {
    while (struct dirent * e = readdir(d))
      if (endsWithNoCase(e->d_name, UPLOAD_SUFFIX)) inside.push_back({ e->d_name, false, 0, 0 });
    closedir(d);
  }
  for (auto const & e : inside) ok = removeTree(absolute + "/" + e.name, depth + 1) && ok;
  return rmdir(absolute.c_str()) == 0 && ok;
}

bool sdRemove(std::string const & absolute) { return removeTree(absolute, 0); }

bool sdMakeParents(std::string const & absolute) {
  for (size_t at = sizeof(SD_ROOT); (at = absolute.find('/', at)) != std::string::npos; ++at) {
    std::string dir = absolute.substr(0, at);
    struct stat st;
    if (stat(dir.c_str(), &st) == 0) {
      if (!S_ISDIR(st.st_mode)) return false;
    } else if (mkdir(dir.c_str(), 0777) != 0)
      return false;
  }
  return true;
}

Content checkContent(std::string const & absolute, std::string const & name) {
  if (endsWithNoCase(name, ".zip")) {
    std::vector<ZipEntry> entries;
    if (!zipEntries(absolute, entries)) return CONTENT_NOT_FIRMWARE;
    for (auto const & e : entries)
      if (zipSupported(e) && (endsWithNoCase(e.name, ".bin") || endsWithNoCase(e.name, ".upg"))) return CONTENT_OK;
    return CONTENT_NO_BIN_IN_ZIP;
  }
  uint8_t head[4] = { 0 }, boot[1] = { 0 }, table[2] = { 0 };
  FILE * f = fopen(absolute.c_str(), "rb");
  if (!f) return CONTENT_NOT_FIRMWARE;
  bool ok = fread(head, 1, 4, f) == 4 && head[0] == 0xE9 && head[1] > 0 && head[1] <= 16;
  // merged image: bootloader at 0x1000 and partition table at 0x8000
  if (!ok && fseek(f, 0x1000, SEEK_SET) == 0 && fread(boot, 1, 1, f) == 1 && boot[0] == 0xE9 &&
      fseek(f, 0x8000, SEEK_SET) == 0 && fread(table, 1, 2, f) == 2 && table[0] == 0xAA && table[1] == 0x50)
    ok = true;
  fclose(f);
  return ok ? CONTENT_OK : CONTENT_NOT_FIRMWARE;
}

std::string urlDecode(std::string const & s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '+')
      out += ' ';
    else if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) &&
             isxdigit((unsigned char)s[i + 2])) {
      out += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
      i += 2;
    } else
      out += s[i];
  }
  return out;
}

std::string jsonString(std::string const & s) {
  std::string out = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (c < 32) {
      char t[8];
      snprintf(t, sizeof(t), "\\u%04x", c);
      out += t;
    } else
      out += c;
  }
  return out + "\"";
}

bool checkApp(std::string const & path, AppInfo & info) {
  CardFile f(path);
  if (!f.isOpen()) return false;
  uint8_t h[24 + 8 + 80];  // image header, first segment header, start of the app description
  bool ok = f.read(0, h, sizeof(h)) && h[0] == 0xE9 && h[1] > 0 && h[1] <= 16 && h[23] == 1;
  uint32_t magic;
  memcpy(&magic, h + 32, 4);
  ok = ok && magic == 0xABCD5432;  // ESP_APP_DESC_MAGIC_WORD
  uint32_t pos = 24;
  for (int i = 0; ok && i < h[1]; ++i) {
    uint32_t seg[2];
    ok = f.read(pos, seg, 8) && seg[1] < 0x400000;
    pos += 8 + seg[1];
  }
  // checksum byte at the end of a 16 byte boundary, then the digest
  uint32_t length = (pos / 16 + 1) * 16 + 32;
  Sha256 sha;
  // the web server task has a small stack: the buffer is reserved only while it runs
  const uint32_t BUF = 4096;
  uint8_t *buf = cardBuffer(BUF), want[32], got[32];
  ok = ok && buf;
  for (uint32_t done = 0; ok && done < length - 32;) {
    uint32_t n = std::min<uint32_t>(BUF, length - 32 - done);
    ok = f.read(done, buf, n);
    sha.update(buf, n);
    done += n;
  }
  free(buf);
  ok = ok && f.read(length - 32, want, 32);
  if (!ok) return false;
  sha.final(got);
  if (memcmp(got, want, 32) != 0) return false;
  info.version = std::string((const char *)h + 32 + 16, strnlen((const char *)h + 32 + 16, 32));
  info.project = std::string((const char *)h + 32 + 48, strnlen((const char *)h + 32 + 48, 32));
  info.length = length;
  return true;
}

std::string decimal(int64_t n) {
  uint64_t u = n < 0 ? 0 - (uint64_t)n : (uint64_t)n;
  std::string s;
  do {
    s.insert(s.begin(), (char)('0' + u % 10));
    u /= 10;
  } while (u);
  return n < 0 ? "-" + s : s;
}
