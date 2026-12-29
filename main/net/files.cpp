#include "files.h"

#include <algorithm>
#include <dirent.h>
#include <functional>
#include <memory>
#include <new>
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
#include "room.h"
#include "sha256.h"
#include "text.h"

#ifdef ESP_PLATFORM
#include "ff.h"
// after ff.h: they use its types
#include "diskio.h"

#include "fatsweep.h"
#include "sdcard.h"
#endif

// A file on its way, or one being replaced
static bool hiddenFile(std::string const & name) {
  return endsWithNoCase(name, UPLOAD_SUFFIX) || endsWithNoCase(name, REPLACED_SUFFIX);
}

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
  if (hiddenFile(name)) return "";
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
    if (!hiddenFile(r)) f(r);
  });
}

std::vector<FileInfo> listFirmwares(std::string const & emulator, bool & cut) {
  std::vector<FileInfo> out;
  cut = false;
  if (!knownEmulator(emulator)) return out;
  walk(FIRMWARES_DIR "/" + emulator, emulator, 0,
       [&](std::string const &, std::string const & r, struct stat const & st) {
         if (hiddenFile(r)) return;
         FileInfo f = { r, (uint32_t)st.st_size, (int64_t)st.st_mtime };
         if (out.size() >= MOST_FILES || !addWithRoom(out, std::move(f), ROOM_SERVERS + 8192, r.size() + 16))
           cut = true;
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

#define UPLOADING LOADER_DIR "/uploads.pending"
static std::string notedFolder;  // the last one: a folder sent whole is noted once

void noteUpload(std::string const & part) {
  std::string folder = part.substr(0, part.rfind('/'));
  if (folder == notedFolder) return;
  FILE * f = fopen(UPLOADING, "ab");
  if (!f) return;
  if (fprintf(f, "%s\n", folder.c_str()) > 0) notedFolder = folder;
  fclose(f);
}

void removeNotedUploads() {
  notedFolder.clear();
  FILE * f = fopen(UPLOADING, "rb");
  if (!f) return;
  std::string folder;
  for (int c; (c = fgetc(f)) != EOF;) {
    if (c != '\n') {
      if (folder.size() < 4096) folder += (char)c;
      continue;
    }
    for (bool found = true; found;) {  // the folder is not changed while it is read
      std::string name;
      if (DIR * d = opendir(folder.c_str())) {
        while (struct dirent * e = readdir(d))
          if (endsWithNoCase(e->d_name, UPLOAD_SUFFIX)) name = e->d_name;
        closedir(d);
      }
      found = !name.empty() && remove((folder + "/" + name).c_str()) == 0;
    }
    folder.clear();
  }
  fclose(f);
  remove(UPLOADING);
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
  if (hiddenFile(parts.back())) return "";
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
    if (hiddenFile(info->fname)) continue;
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
    if (e.name == "." || e.name == ".." || hiddenFile(e.name) || stat((path + "/" + e.name).c_str(), &st) != 0)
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

static __attribute__((noinline)) bool isFolder(std::string const & path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// A folder being emptied: its names one after another, partial uploads too, each deleted before the next. One pass:
// starting it again for each file, or for a few, read all the deleted ones every time (fatsweep.h)
#ifdef ESP_PLATFORM
struct Emptying {
  Emptying() { sdSkip(&gone); }
  ~Emptying() { sdSkip(nullptr); }
  FILINFO info;  // 300 bytes, one for all the levels
  uint8_t sector[512];
  DeletedSectors gone;
};
class Names {
public:
  explicit Names(Emptying & all) : all(all), sweep(all.gone) {}
  bool open(std::string const & path) { return sweep.open(("0:" + path.substr(sizeof(SD_ROOT) - 1)).c_str()); }
  const char * next() { return sweep.next(all.info, all.sector) ? all.info.fname : nullptr; }
  void close() { sweep.close(); }

private:
  Emptying & all;
  FatSweep sweep;
};
#else
struct Emptying {};
class Names {
public:
  explicit Names(Emptying &) {}
  ~Names() { close(); }
  bool open(std::string const & path) { return (dir = opendir(path.c_str())) != nullptr; }
  const char * next() {
    while (struct dirent * e = readdir(dir))
      if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) return e->d_name;
    return nullptr;
  }
  void close() {
    if (dir) closedir(dir);
    dir = nullptr;
  }

private:
  DIR * dir = nullptr;
};
#endif

static bool removeTree(std::string & path, int depth, Emptying & all);

// What is in a folder; `some`: whether any of it was deleted. The folder is closed by then
static __attribute__((noinline)) void removeInside(std::string & path, int depth, Emptying & all, bool & some) {
  some = false;
  std::unique_ptr<Names> names(new (std::nothrow) Names(all));
  if (!names || !names->open(path)) return;
  const size_t length = path.size();
  while (const char * name = names->next()) {
    path += '/';
    path += name;
    if (removeTree(path, depth + 1, all)) some = true;
    path.resize(length);
  }
}

// path: the same text for all the levels, for the stack
static bool removeTree(std::string & path, int depth, Emptying & all) {
  if (remove(path.c_str()) == 0) return true;  // a file, or an empty folder: it is looked for once
  if (depth > 12 || !isFolder(path)) return false;
  for (bool some = true; some;) {
    removeInside(path, depth, all, some);
    if (rmdir(path.c_str()) == 0) return true;
  }
  return false;
}

bool sdRemove(std::string const & absolute) {
  std::string path = absolute;
  if (remove(path.c_str()) == 0) return true;
  std::unique_ptr<Emptying> all(new (std::nothrow) Emptying);
  return all && removeTree(path, 0, *all);
}

#ifdef ESP_PLATFORM
// The last name of a path as the card has it
static bool storedName(std::string const & path, std::string & name) {
  std::unique_ptr<FILINFO> info(new (std::nothrow) FILINFO);
  if (!info || f_stat(("0:" + path.substr(sizeof(SD_ROOT) - 1)).c_str(), info.get()) != FR_OK) return false;
  name = info->fname;
  return true;
}
#endif

bool sdInside(std::string const & path, std::string const & folder) {
  size_t end = 0;
  for (char c : folder)
    if (c == '/') end = path.find('/', end) == std::string::npos ? std::string::npos : path.find('/', end) + 1;
  if (end == std::string::npos) return false;  // fewer folders
  end = path.find('/', end);
  std::string start = path.substr(0, end);  // as many of them as `folder`
  if (strcasecmp(start.c_str(), folder.c_str()) == 0) return true;
#ifdef ESP_PLATFORM
  for (size_t a = sizeof(SD_ROOT), b = a; a != std::string::npos;) {
    a = start.find('/', a);
    b = folder.find('/', b);
    std::string one, other;
    if (!storedName(start.substr(0, a), one) || !storedName(folder.substr(0, b), other) || one != other) return false;
    if (a != std::string::npos) ++a, ++b;
  }
  return true;
#else
  struct stat a, b;
  return stat(start.c_str(), &a) == 0 && stat(folder.c_str(), &b) == 0 && a.st_ino == b.st_ino && a.st_dev == b.st_dev;
#endif
}

// The replacement being done: the file received and its place, a line each
#define REPLACING LOADER_DIR "/replace.pending"

static bool there(std::string const & path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0;
}

// The old file, already replaced. A read-only one can be moved aside but not deleted
static void removeOld(std::string const & old) {
#ifdef ESP_PLATFORM
  sdWritable(old.c_str());
#endif
  remove(old.c_str());
}

// Ends a replacement: the old file is aside, and the new one is in its place or was going to be
static bool replaceEnd(std::string const & part, std::string const & path) {
  std::string old = path + REPLACED_SUFFIX;
  bool ok = rename(part.c_str(), path.c_str()) == 0;
  if (there(path))
    removeOld(old);
  else
    rename(old.c_str(), path.c_str());
  return ok;
}

bool replaceFile(std::string const & part, std::string const & path) {
  if (!there(path)) return rename(part.c_str(), path.c_str()) == 0;
  if (isFolder(path)) {  // moved aside, what is in it would look lost
    remove(part.c_str());
    return false;
  }
  if (FILE * f = fopen(REPLACING, "wb")) {
    fprintf(f, "%s\n%s\n", part.c_str(), path.c_str());
    fclose(f);
  }
  std::string old = path + REPLACED_SUFFIX;
  removeOld(old);
  bool ok = rename(path.c_str(), old.c_str()) == 0 && replaceEnd(part, path);
  remove(REPLACING);
  return ok;
}

void replaceRecover() {
  std::string part, path;
  FILE * f = fopen(REPLACING, "rb");
  if (!f) return;
  std::string * line = &part;
  for (int c; line && (c = fgetc(f)) != EOF && part.size() + path.size() < 4096;)
    if (c == '\n')
      line = line == &part ? &path : nullptr;
    else
      *line += (char)c;
  fclose(f);
  if (!line && there(path + REPLACED_SUFFIX)) {  // both lines are there
    if (!there(path))
      replaceEnd(part, path);
    else
      removeOld(path + REPLACED_SUFFIX);
  }
  remove(REPLACING);
}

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
    ZipDir zip;
    if (!zip.open(absolute)) return CONTENT_NOT_FIRMWARE;
    bool image = false;
    for (ZipEntry e; zip.next(e);) image = image || (zipSupported(e) && zipImage(e.name));
    return !zip.whole() ? CONTENT_NOT_FIRMWARE : image ? CONTENT_OK : CONTENT_NO_BIN_IN_ZIP;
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

// Whether the app image that starts at `start` is all in the file: its segments, the checksum at their end and, when
// its header says so, the SHA-256 after it. length: what it takes
static bool wholeApp(CardFile & f, uint32_t start, uint32_t & length) {
  uint8_t h[24];
  const uint32_t size = std::max(0L, f.size());
  if (!f.read(start, h, sizeof(h)) || h[0] != 0xE9 || h[1] == 0 || h[1] > 16 || h[23] > 1) return false;
  uint32_t from[16], to[16], pos = start + sizeof(h);  // the data of each segment
  for (int i = 0; i < h[1]; ++i) {
    uint32_t seg[2];
    if (!f.read(pos, seg, 8) || seg[1] > size) return false;
    from[i] = pos + 8;
    pos = to[i] = from[i] + seg[1];
    if (pos >= size) return false;
  }
  // the checksum is the last byte of a line of 16
  const uint32_t end = start + ((pos - start) / 16 + 1) * 16;
  length = end - start + (h[23] ? 32 : 0);
  if (start + length > size) return false;
  // not in the stack: that of the web server is small. In whole sectors, which is how the card is fastest
  const uint32_t BUF = 4096;
  std::unique_ptr<uint8_t, void (*)(void *)> buffer(cardBuffer(BUF), free);
  uint8_t * buf = buffer.get();
  if (!buf) return false;
  Sha256 sha;
  uint8_t sum = 0xEF, want[32], got[32];
  for (uint32_t at = start; at < end;) {
    uint32_t n = std::min(BUF, end - at);
    if (!f.read(at, buf, n)) return false;
    if (h[23]) sha.update(buf, n);
    for (int i = 0; i < h[1]; ++i)
      for (uint32_t p = std::max(at, from[i]), last = std::min(at + n, to[i]); p < last; ++p) sum ^= buf[p - at];
    at += n;
    if (at == end && sum != buf[n - 1]) return false;
  }
  if (!h[23]) return true;
  sha.final(got);
  return f.read(end, want, 32) && memcmp(got, want, 32) == 0;
}

bool wholeImage(std::string const & path) {
  CardFile f(path);
  uint8_t e[32] = { 0 };
  uint32_t length;
  if (!f.read(0, e, 1)) return false;
  if (e[0] == 0xE9) return wholeApp(f, 0, length);
  // merged: the first app of its partition table, past the places left empty (0xFF). What is around it is not checked
  for (uint32_t at = 0x8000; at < 0x8000 + TABLE_ROWS * 32 && f.read(at, e, 32) && e[0] == 0xAA && e[1] == 0x50;
       at += 32)
    if (e[2] == 0) {
      uint32_t app;
      memcpy(&app, e + 4, 4);
      if (!f.read(app, e, 1)) return false;  // cut before it
      if (e[0] != 0xFF) return wholeApp(f, app, length);
    }
  return false;
}

bool checkApp(std::string const & path, AppInfo & info) {
  CardFile f(path);
  uint8_t h[24 + 8 + 80];  // image header, first segment header, start of the app description
  uint32_t magic;
  if (!f.read(0, h, sizeof(h))) return false;
  memcpy(&magic, h + 32, 4);
  // ESP_APP_DESC_MAGIC_WORD, and an image with its SHA-256
  if (magic != 0xABCD5432 || h[23] != 1 || !wholeApp(f, 0, info.length)) return false;
  info.version = std::string((const char *)h + 32 + 16, strnlen((const char *)h + 32 + 16, 32));
  info.project = std::string((const char *)h + 32 + 48, strnlen((const char *)h + 32 + 48, 32));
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

bool localHost(std::string host) {
  if (!host.empty() && host[0] == '[') return true;  // an IPv6 address
  host = toLower(host.substr(0, host.find(':')));
  if (!host.empty() && host.back() == '.') host.pop_back();
  if (host.empty()) return false;
  if (host.find('.') == std::string::npos) return true;
  if (host.find_first_not_of("0123456789.") == std::string::npos) return true;  // no name ends in a number
  for (const char * end :
       { ".local", ".lan", ".home", ".internal", ".intranet", ".private", ".localdomain", ".home.arpa", ".fritz.box" })
    if (endsWithNoCase(host, end)) return true;
  return false;
}
