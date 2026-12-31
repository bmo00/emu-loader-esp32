#include "versions.h"

#include <algorithm>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "text.h"

static std::vector<unsigned long> numbers(const char * p) {
  std::vector<unsigned long> v;
  while (isdigit((unsigned char)*p)) {
    char * end;
    v.push_back(strtoul(p, &end, 10));
    p = end;
    if (*p == '.' && isdigit((unsigned char)p[1])) ++p;
  }
  return v;
}

// Where a tag starts, npos if it is not there. Not inside a word: "arcade" is no rc
static size_t findTag(std::string const & s, const char * tag) {
  size_t p = s.find(tag);
  while (p != std::string::npos && p && isalpha((unsigned char)s[p - 1])) p = s.find(tag, p + 1);
  return p;
}

Key parseVersion(std::string s) {
  s = toLower(s);
  if (!s.empty() && s[0] == 'v') s.erase(0, 1);  // tags such as v1.4.15
  Key k = { numbers(s.c_str()), {}, 4, false, {}, 0 };
  // the stage is the first tag of the text; a "pr" after it makes a prerelease of that stage
  static const char * const TAGS[] = { "alpha", "beta", "pr", "rc" };
  size_t at = std::string::npos;
  for (int i = 0; i < 4; ++i) {
    size_t p = findTag(s, TAGS[i]);
    if (p != std::string::npos && p < at) {
      at = p;
      k.stage = i;
    }
  }
  if (at != std::string::npos) {
    size_t after = at + strlen(TAGS[k.stage]);
    k.pre = numbers(s.c_str() + after);
    size_t pr = k.stage == 2 ? std::string::npos : s.find("pr", after);
    if (pr != std::string::npos) {
      k.prereleaseOf = true;
      k.sub = numbers(s.c_str() + pr + 2);
    }
  }
  size_t h = s.find("hotfix");
  if (h != std::string::npos) k.hotfix = strtoul(s.c_str() + h + 6, nullptr, 10);
  return k;
}

int versionKind(std::string const & version) {
  Key k = parseVersion(version);
  return k.prereleaseOf ? 2 : k.stage;
}

// -1, 0 or 1. The numbers that one of them does not have are 0: "1.2" is "1.2.0"
static int compareNumbers(std::vector<unsigned long> x, std::vector<unsigned long> y) {
  size_t most = std::max(x.size(), y.size());
  x.resize(most);
  y.resize(most);
  return x == y ? 0 : x < y ? -1 : 1;
}

// -1, 0 or 1
static int compareKeys(Key const & x, Key const & y) {
  if (int c = compareNumbers(x.release, y.release)) return c;
  if (x.stage != y.stage) return x.stage < y.stage ? -1 : 1;
  if (x.pre != y.pre) return x.pre < y.pre ? -1 : 1;
  if (x.prereleaseOf != y.prereleaseOf) return x.prereleaseOf ? -1 : 1;
  if (x.sub != y.sub) return x.sub < y.sub ? -1 : 1;
  if (x.hotfix != y.hotfix) return x.hotfix < y.hotfix ? -1 : 1;
  return 0;
}

bool releaseBefore(std::string const & version, const char * ref) {
  Key v = parseVersion(version);
  return !v.release.empty() && compareNumbers(v.release, parseVersion(ref).release) < 0;
}

bool versionBefore(std::string const & version, const char * ref) {
  Key v = parseVersion(version);
  return !v.release.empty() && compareKeys(v, parseVersion(ref)) < 0;
}

bool sameReleaseLine(std::string const & a, std::string const & b) {
  std::vector<unsigned long> x = parseVersion(a).release, y = parseVersion(b).release;
  if (x.size() < 2 || y.size() < 2) return false;
  return x[0] == y[0] && x[1] == y[1];
}

std::string releaseLine(std::string const & version) {
  std::vector<unsigned long> v = parseVersion(version).release;
  if (v.size() < 2) return "";
  return std::to_string(v[0]) + "." + std::to_string(v[1]);
}

bool settingsCarryOver(std::string const & emulator, std::string const & from, std::string const & to) {
  if (!sameReleaseLine(from, to) || compareVersions(from, to) > 0) return false;
  return emulator != "cpcesp" || versionBefore(to, "1.0") || !versionBefore(from, "1.0");
}

int compareVersions(std::string const & a, std::string const & b) {
  return compareKeys(parseVersion(a), parseVersion(b));
}
