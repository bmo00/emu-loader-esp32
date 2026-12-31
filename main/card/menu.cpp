#include "menu.h"

#include <algorithm>
#include <stdio.h>
#include <strings.h>
#include <sys/stat.h>

static bool allHidden = false;
static std::string keptHidden;

void hiddenView(bool all) { allHidden = all; }
bool hiddenViewAll() { return allHidden; }
void hiddenKeep(std::string const & id) { keptHidden = id; }
std::string const & hiddenKept() { return keptHidden; }
bool versionShown(Version const & v) { return !v.hidden || allHidden || v.id == keptHidden; }

bool emulatorShown(Emulator const & e) {
  for (auto const & v : e.versions)
    if (versionShown(v)) return true;
  return false;
}

std::vector<int> visibleVersions(Emulator const & e, Filter filter, std::string const & keep,
                                 std::string const & pinned) {
  std::vector<int> v;
  for (int i = 0; i < (int)e.versions.size(); ++i) {
    Version const & x = e.versions[i];
    if (!versionShown(x)) continue;
    bool ok = filter == FILTER_ALL || x.stage == STAGE_RELEASE + FILTER_RELEASE - filter;
    if (ok || x.id == keep || x.id == pinned) v.push_back(i);
  }
  return v;
}

static int position(std::vector<int> const & visible, int current) {
  auto it = std::lower_bound(visible.begin(), visible.end(), current);
  return it == visible.end() ? (int)visible.size() - 1 : (int)(it - visible.begin());
}

int snapVersion(std::vector<int> const & visible, int current) {
  return visible.empty() ? current : visible[position(visible, current)];
}

int stepVersion(std::vector<int> const & visible, int current, int delta, bool wrap) {
  int n = visible.size();
  if (!n) return current;
  int p = position(visible, current) + delta;
  if (wrap)
    p = ((p % n) + n) % n;
  else
    p = std::max(0, std::min(n - 1, p));
  return visible[p];
}

static bool same(std::string const & a, std::string const & b) { return strcasecmp(a.c_str(), b.c_str()) == 0; }

bool findVersion(std::vector<Emulator> const & list, std::string const & spec, int & emulator, int & version) {
  size_t slash = spec.find('/');
  std::string key = spec.substr(0, slash);
  for (int i = 0; i < (int)list.size(); ++i) {
    if (!same(list[i].key, key)) continue;
    if (slash == std::string::npos) {
      emulator = i;
      version = -1;
      return true;
    }
    std::string rest = spec.substr(slash + 1);
    for (int j = 0; j < (int)list[i].versions.size(); ++j) {
      Version const & v = list[i].versions[j];
      if (same(v.id, spec) || same(v.version, rest)) {
        emulator = i;
        version = j;
        return true;
      }
    }
  }
  return false;
}

static std::string selectionPath(std::string const & key) { return SETTINGS_DIR "/" + key + "/selected"; }

void rememberVersion(std::string const & id) {
  mkdir(LOADER_DIR, 0777);
  mkdir(SETTINGS_DIR, 0777);
  mkdir((SETTINGS_DIR "/" + emulatorKey(id)).c_str(), 0777);
  FILE * f = fopen(selectionPath(emulatorKey(id)).c_str(), "wb");
  if (!f) return;
  fwrite(id.data(), 1, id.size(), f);
  fclose(f);
}

int rememberedVersion(Emulator const & e) {
  char id[80] = { 0 };
  FILE * f = fopen(selectionPath(e.key).c_str(), "rb");
  if (!f) return -1;
  size_t n = fread(id, 1, sizeof(id) - 1, f);
  fclose(f);
  for (int j = 0; j < (int)e.versions.size(); ++j)
    if (e.versions[j].id == std::string(id, n)) return j;
  return -1;
}

int quickVersion(Emulator const & e, Filter filter, std::string const & loaded, std::string const & pinned) {
  for (auto const & id : { pinned, loaded })
    for (int j = 0; j < (int)e.versions.size(); ++j)
      if (e.versions[j].id == id) return j;
  int last = rememberedVersion(e);
  return snapVersion(visibleVersions(e, filter, loaded, pinned), last >= 0 ? last : defaultVersion(e));
}

bool numberVersion(std::vector<Emulator> const & list, std::string const & spec, std::string const & loaded,
                   std::string const & pinned, int & emulator, int & version) {
  if (!findVersion(list, spec, emulator, version)) return false;
  if (version < 0) version = quickVersion(list[emulator], FILTER_ALL, loaded, pinned);
  return true;
}

int numberEmulator(std::vector<Emulator> const & list, int number) {
  if (number < 0 || number >= (int)emulators().size() || emulators()[number].extra) return -1;
  for (int i = 0; i < (int)list.size(); ++i)
    if (list[i].key == emulators()[number].key) return i;
  return -1;
}

int NumberKeys::key(int digit, bool down) {
  if (down) {
    pending = digit == ignored ? 0 : digit;
    return 0;
  }
  if (!digit) return 0;
  if (digit == ignored) ignored = 0;
  if (digit != pending) return 0;
  pending = 0;
  return digit;
}

int NumberKeys::idle(int held) {
  if (held != ignored) ignored = 0;
  return pending && held != pending ? key(pending, false) : 0;
}

void NumberKeys::ignore(int held) {
  pending = 0;
  ignored = held;
}
