#include "catalog.h"

#include <algorithm>
#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#ifdef ESP_PLATFORM
#include "ff.h"
#endif

#include "binfile.h"
#include "charset.h"
#include "emulators.h"
#include "store.h"
#include "text.h"
#include "versions.h"

static bool isSep(char c) { return c == '-' || c == '_' || c == '.' || c == ' '; }

// True if the file name starts with the emulator name
static bool hasPrefix(std::string const & stem, std::string const & key) {
  return strncasecmp(stem.c_str(), key.c_str(), key.size()) == 0;
}

std::string emulatorKey(std::string const & id) { return id.substr(0, id.find('/')); }

#define FIRMWARES FIRMWARES_DIR
static const char * const BASES[] = { FIRMWARES };

static bool anyImage(std::string const & dir, int depth) {
  DIR * d = opendir(dir.c_str());
  if (!d) return false;
  std::vector<std::string> subdirs;
  bool found = false;
  while (dirent * e = readdir(d)) {
    if (e->d_name[0] == '.') continue;
    std::string name = e->d_name;
    if (e->d_type == DT_DIR)
      subdirs.push_back(dir + "/" + name);
    else if (endsWithNoCase(name, ".bin") || endsWithNoCase(name, ".upg") || endsWithNoCase(name, ".zip")) {
      found = true;
      break;
    }
  }
  closedir(d);
  if (!found && depth > 0)
    for (auto const & s : subdirs)
      if (anyImage(s, depth - 1)) return true;
  return found;
}

bool catalogEmpty() {
  for (const char * base : BASES)
    if (anyImage(base, 4)) return false;
  return true;
}

void createFolders() {
  mkdir(LOADER_DIR, 0777);
  mkdir(FIRMWARES, 0777);
  for (auto const & k : emulators()) mkdir((std::string(FIRMWARES "/") + k.key).c_str(), 0777);
}

static std::string versionOfStem(std::string const & key, std::string const & stem) {
  // after the name of the emulator ("Amiga 500.1.0" in amiga/) or that of its folder
  const EmulatorInfo * e = findEmulator(key);
  for (std::string const & name : { e ? e->title : key, key }) {
    if (!hasPrefix(stem, name) || stem.size() <= name.size()) continue;
    size_t p = name.size();
    if (isSep(stem[p])) ++p;
    if (p < stem.size()) return stem.substr(p);
  }
  return stem;
}

std::string versionOfId(std::string const & id) {
  size_t slash = id.find('/');
  return slash == std::string::npos ? id : versionOfStem(id.substr(0, slash), id.substr(slash + 1));
}

static bool newer(Version const & a, Version const & b) {
  // the whole order of versions.h, prereleases of a release candidate included ("1.0rc2.pr3" after
  // "1.0rc2.pr2")
  int c = compareVersions(a.version, b.version);
  if (c != 0) return c > 0;
  // same version: the plain build goes before variants such as ".villena"
  if (a.version.size() != b.version.size()) return a.version.size() < b.version.size();
  return a.version < b.version;
}

// Old merged images (ESPectrum up to 1.0) have a SPIFFS partition, which this layout lacks.
// COMPAT_OK, COMPAT_SPIFFS (its table has one), COMPAT_UNREADABLE (a zip entry this loader cannot
// read), -1 not known: the image could not be read now (no memory to decompress, card error), so it
// is not kept and is read again later
static int hasNoSpiffs(Version const & v) {
  if (v.app()) return COMPAT_OK;  // the app alone: no partition table of its own
  BinFile f;
  if (!f.open(v.path, v.entry)) return f.unsupported ? COMPAT_UNREADABLE : -1;
  uint8_t e[32];
  for (uint32_t o = 0x8000; o + 32 <= f.size(); o += 32) {
    if (!f.read(o, e, 32)) return -1;
    if (e[0] != 0xAA || e[1] != 0x50) break;
    if (e[2] == 0x01 && e[3] == 0x82) return COMPAT_SPIFFS;
  }
  return COMPAT_OK;
}

#define CACHE CACHE_DIR "/partitions.cache"

static bool cacheDirty = false;

bool isCompatible(Version const & v) {
  if (v.compat < 0) {
    v.compat = hasNoSpiffs(v);
    if (v.compat < 0) return true;  // not known now: not blocked, flashing reports a read error
    cacheDirty = true;
  }
  return v.compat == COMPAT_OK;
}

// A table with SPIFFS only matters when the program uses it (ESPectrum 1.0 betas and rc1 do; rc2, rc3
// and 1.0 keep the partition in their table but read the SD card): blocked until the image is read.
bool layoutBlocked(Version const & v) {
  if (isCompatible(v)) return false;
  if (v.compat == COMPAT_SPIFFS && v.features >= 0 && !(v.features & FEATURE_USES_SPIFFS)) return false;
  return true;
}

HostBoard hostBoard;

// CPCESP needs PSRAM, every version up to 1.0 as its author says, but goes on without it instead of
// stopping with the text the others print, so it is known by the emulator
static bool needsPsramByVersion(Version const & v) { return emulatorKey(v.id) == "cpcesp"; }

bool readsZxKeyboard(std::string const & emulator, int features, bool espectrumPlus) {
  if (emulator == "mspx") return false;
  // the ESPectrum+ keyboard is read by the images that have its code; the membrane of the ESPectrum
  // boards by every other emulator
  return !espectrumPlus || (features & FEATURE_MCP_KEYBOARD);
}

Problem problem(Version const & v) {
  if (layoutBlocked(v)) return PROBLEM_LAYOUT;
  if (needsPsramByVersion(v) && hostBoard.psramKB == 0) return PROBLEM_PSRAM;
  std::string emulator = emulatorKey(v.id);
  bool membraneOnly = hostBoard.zxBoard && !hostBoard.otherKeyboard;
  if (membraneOnly && emulator == "mspx") return PROBLEM_KEYBOARD;  // known without reading the image
  if (v.features < 0) return PROBLEM_NONE;                          // not read yet
  if ((v.features & FEATURE_NEEDS_PSRAM) && hostBoard.psramKB == 0) return PROBLEM_PSRAM;
  if (membraneOnly && !readsZxKeyboard(emulator, v.features, hostBoard.espectrumPlus)) return PROBLEM_KEYBOARD;
  return PROBLEM_NONE;
}

// One line per file: "<compat> <path>"
static void loadCompatCache(std::vector<Emulator> & list) {
  FILE * f = fopen(CACHE, "rb");
  if (!f) return;
  // the key of each version made once, not at every line of the cache (as loadFingerprints)
  std::vector<std::pair<Version *, std::string>> refs;
  for (auto & m : list)
    for (auto & v : m.versions) refs.push_back({ &v, v.key() });
  std::string text(LISTING_LINE, 0);
  char * line = &text[0];
  while (fgets(line, LISTING_LINE, f)) {
    size_t length = strlen(line);
    while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) line[--length] = 0;
    if (length < 3 || line[0] < '0' || line[0] > '2') continue;
    for (auto & r : refs)
      if (r.second.size() == length - 2 && r.second == line + 2) r.first->compat = line[0] - '0';
  }
  fclose(f);
}

void saveCompatCache(std::vector<Emulator> const & list) {
  if (!cacheDirty) return;
  mkdir(LOADER_DIR, 0777);
  mkdir(CACHE_DIR, 0777);
  FILE * f = fopen(CACHE, "wb");
  if (!f) return;
  for (auto const & m : list)
    for (auto const & v : m.versions)
      if (v.compat >= 0) fprintf(f, "%d %s\n", v.compat, v.key().c_str());
  fclose(f);
  cacheDirty = false;
}

bool Version::app() const {
  std::string const & n = entry.empty() ? path : entry;
  return endsWithNoCase(n, ".upg");
}

static bool hasDigit(std::string const & s) { return s.find_first_of("0123456789") != std::string::npos; }

// The id of a version, "<emulator>/<file name>": it goes in the state record of the flash and names its
// folder of settings, so it has a limit. A longer one keeps its start and ends in the CRC32 of the whole
// name, so two long names that start alike are told apart. Empty if the emulator leaves no room for it.
static std::string versionId(std::string const & key, std::string const & stem) {
  constexpr size_t MAX_ID = 63, MARK = 9;  // "~" and 8 digits
  std::string id = key + "/" + stem;
  if (id.size() <= MAX_ID) return id;
  if (key.size() + 1 + MARK >= MAX_ID) return "";
  std::string whole = toLower(stem);  // the card does not tell capitals apart either
  char mark[MARK + 1];
  snprintf(mark, sizeof(mark), "~%08x", (unsigned)crc32Update(0, whole.data(), whole.size()));
  return utf8Cut(id, MAX_ID - MARK) + mark;
}

// The names in a folder, with what stat() would tell of each one: FatFs has it in the same entry, and asked
// for apart it looks for the name from the root of the card again
struct CardEntry {
  std::string name;
  bool folder;
  uint32_t size, time;
};
#ifdef ESP_PLATFORM
static std::vector<CardEntry> cardEntries(std::string const & dir) {
  std::vector<CardEntry> list;
  FF_DIR d;
  FILINFO f;
  if (f_opendir(&d, ("0:" + dir.substr(sizeof(SD_ROOT) - 1)).c_str()) != FR_OK) return list;
  while (f_readdir(&d, &f) == FR_OK && f.fname[0]) {
    if (f.fname[0] == '.') continue;
    struct tm t = {};
    t.tm_mday = f.fdate & 31;
    t.tm_mon = (f.fdate >> 5 & 15) - 1;
    t.tm_year = (f.fdate >> 9) + 80;
    t.tm_sec = (f.ftime & 31) * 2;
    t.tm_min = f.ftime >> 5 & 63;
    t.tm_hour = f.ftime >> 11;
    t.tm_isdst = -1;
    list.push_back({ f.fname, (f.fattrib & AM_DIR) != 0, (uint32_t)f.fsize, (uint32_t)mktime(&t) });
  }
  f_closedir(&d);
  return list;
}
#else
static std::vector<CardEntry> cardEntries(std::string const & dir) {
  std::vector<CardEntry> list;
  DIR * d = opendir(dir.c_str());
  if (!d) return list;
  while (dirent * e = readdir(d)) {
    struct stat st;
    if (e->d_name[0] == '.' || stat((dir + "/" + e->d_name).c_str(), &st) != 0) continue;
    list.push_back({ e->d_name, S_ISDIR(st.st_mode), (uint32_t)st.st_size, (uint32_t)st.st_mtime });
  }
  closedir(d);
  return list;
}
#endif

// name: file name of the .bin or .upg; entry: its name inside the zip, empty for a plain file
static void addVersion(Emulator & m, std::string const & path, std::string const & entry, std::string const & name,
                       bool readable) {
  std::string stem = name.substr(0, name.size() - 4), named;
  bool upg = endsWithNoCase(name, ".upg");
  // an update file named after the jump it makes, firmware-1.4pr2-1.4pr3.upg: the version it
  // installs is the last one (the loader flashes the whole app, whatever runs before)
  if (upg && !hasPrefix(stem, m.key)) {
    size_t cut = stem.find_last_of("-_ ");
    if (cut != std::string::npos && cut + 1 < stem.size() && hasDigit(stem.substr(cut + 1))) {
      named = stem.substr(cut + 1);
    }
  }
  // a .upg without a version in its name (firmware.upg) takes the one of its folder
  if (upg && named.empty() && !hasDigit(versionOfStem(m.key, stem))) {
    std::string const & where = entry.empty() ? path : path + "/" + entry;
    size_t end = where.rfind('/'), start = end == std::string::npos ? end : where.rfind('/', end - 1);
    std::string folder = start == std::string::npos ? "" : where.substr(start + 1, end - start - 1);
    if (hasDigit(folder)) {
      stem = folder + "." + stem;
      named = versionOfStem(m.key, folder);
    }
  }
  std::string id = versionId(m.key, stem);
  if (id.empty()) return;
  std::string version = named.empty() ? versionOfStem(m.key, stem) : named;
  // the id names the settings folder, so it must be unique
  for (auto const & v : m.versions)
    if (strcasecmp(v.id.c_str(), id.c_str()) == 0) return;
  m.versions.push_back({ id, version, path, (signed char)versionKind(version),
                         (signed char)(readable ? -1 : COMPAT_UNREADABLE), CHECK_PENDING, nullptr, entry, -1, 0, 0, 0,
                         0 });
}

static void addNames(Emulator & m, std::string const & path, std::string const & name) {
  if (endsWithNoCase(name, ".bin") || endsWithNoCase(name, ".upg")) {
    addVersion(m, path, "", name, true);
    return;
  }
  if (!endsWithNoCase(name, ".zip")) return;
  std::vector<ZipEntry> entries;
  if (!zipEntries(path, entries)) return;
  for (auto const & e : entries) {
    std::string base = e.name.substr(e.name.rfind('/') + 1);
    // entries the loader cannot decompress are listed as not compatible
    if (endsWithNoCase(base, ".bin") || endsWithNoCase(base, ".upg"))
      addVersion(m, path, e.name, base, zipSupported(e));
  }
}

static void addFile(Emulator & m, std::string const & path, std::string const & name, uint32_t size = 0,
                    uint32_t time = 0) {
  size_t first = m.versions.size();
  addNames(m, path, name);
  for (size_t i = first; i < m.versions.size(); ++i) {
    m.versions[i].fileSize = size;
    m.versions[i].fileTime = time;
  }
}

static void scanDir(Emulator & m, std::string const & dir, int depth) {
  std::vector<CardEntry> entries = cardEntries(dir);
  for (auto const & e : entries)
    if (!e.folder) addFile(m, dir + "/" + e.name, e.name, e.size, e.time);
  for (auto const & e : entries)
    if (e.folder && depth > 0) scanDir(m, dir + "/" + e.name, depth - 1);
}

int defaultVersion(Emulator const & e) {
  for (int i = 0; i < (int)e.versions.size(); ++i)
    if (e.versions[i].stage == STAGE_RELEASE && bootable(e.versions[i])) return i;
  return 0;
}

void sortByDate(std::vector<Version> & versions) {
  // newest first: from the oldest up, an undated version takes the date of the one under it
  std::vector<std::pair<uint32_t, size_t>> order(versions.size());
  uint32_t carry = 0;
  for (size_t i = versions.size(); i-- > 0;) {
    if (versions[i].date) carry = versions[i].date;
    order[i] = { carry, i };
  }
  std::stable_sort(
      order.begin(), order.end(),
      [](std::pair<uint32_t, size_t> const & a, std::pair<uint32_t, size_t> const & b) { return a.first > b.first; });
  std::vector<Version> sorted;
  sorted.reserve(versions.size());
  for (auto const & o : order) sorted.push_back(std::move(versions[o.second]));
  versions.swap(sorted);
}

Emulator scanFiles(std::string const & key, std::vector<ScanFile> const & files) {
  const EmulatorInfo * k = findEmulator(key);
  std::vector<Emulator> one(1);
  Emulator & m = one[0];
  m.key = key;
  m.title = k ? k->title : key;
  if (k) m.system = k->system, m.models = k->models;
  m.versions.reserve(files.size());
  for (auto const & f : files) addFile(m, f.path, f.path.substr(f.path.rfind('/') + 1), f.size, f.time);
  loadCompatCache(one);
  return std::move(m);
}

Emulator scanFile(std::string const & key, std::string const & path) { return scanFiles(key, { { path, 0, 0 } }); }

std::vector<Emulator> scanCatalog(std::string const & only) {
  std::vector<Emulator> list;
  for (const char * base : BASES) {
    for (auto const & folder : cardEntries(base)) {
      if (!folder.folder) continue;
      std::string const & name = folder.name;
      const EmulatorInfo * k = findEmulator(name);
      std::string key = k ? k->key : name;
      if (!only.empty() && key != only) continue;
      // the same emulator may be in several folders: one entry
      auto it = std::find_if(list.begin(), list.end(), [&](Emulator const & m) { return m.key == key; });
      if (it == list.end()) {
        list.push_back({ key, k ? k->title : name, k ? k->system : "", k ? k->models : "", {} });
        it = list.end() - 1;
      }
      scanDir(*it, std::string(base) + "/" + name, 3);
    }
  }
  list.erase(std::remove_if(list.begin(), list.end(), [](Emulator const & m) { return m.versions.empty(); }),
             list.end());
  // built-in emulators first, then the extra ones of loader.ini, in their order; the rest alphabetically
  auto rank = [](Emulator const & m) {
    int i = emulatorIndex(m.key);
    return i < 0 ? (int)emulators().size() : i;
  };
  std::sort(list.begin(), list.end(), [&](Emulator const & a, Emulator const & b) {
    int ra = rank(a), rb = rank(b);
    return ra != rb ? ra < rb : a.key < b.key;
  });
  for (auto & m : list) std::sort(m.versions.begin(), m.versions.end(), newer);
  loadCompatCache(list);
  return list;
}
