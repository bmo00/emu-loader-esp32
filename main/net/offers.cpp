#include "offers.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "emulators.h"
#include "manifest.h"
#include "text.h"
#include "versions.h"

std::string versionOfAsset(std::string const & name, const char * emulator) {
  std::string stem = name.substr(0, name.rfind('.'));
  size_t n = strlen(emulator);
  if (stem.size() > n && strncasecmp(stem.c_str(), emulator, n) == 0) {
    if (strchr("-_. ", stem[n])) return stem.substr(n + 1);
    if (isdigit((unsigned char)stem[n])) return stem.substr(n);  // "ESPectrum1.0rc1"
  }
  return stem;
}

// A name for the card: without the characters FAT does not take
static std::string fileName(std::string s) {
  for (auto & c : s)
    if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_';
  return s;
}

std::string targetKey(Target t) {
  return t >= 1 && t <= (int)emulators().size() ? emulators()[t - 1].key : t == TARGET_LOADER ? "loader" : "";
}

std::string targetTitle(Target t) {
  return t >= 1 && t <= (int)emulators().size() ? emulators()[t - 1].title : t == TARGET_LOADER ? "Loader" : "";
}

static OfferState againstRunning(std::string const & version, std::string const & running) {
  if (running.empty()) return OFFER_NEW;
  int c = compareVersions(version, running);
  return c > 0 ? OFFER_NEW : c == 0 ? OFFER_INSTALLED : OFFER_OLDER;
}

// loader-<version>.bin: the version starts with a digit (not loader-full- or loader-update-)
static const char LOADER_PREFIX[] = "loader-";
static const size_t LOADER_PREFIX_SIZE = sizeof(LOADER_PREFIX) - 1;

static bool isLoaderFile(std::string const & name) {
  return strncmp(name.c_str(), LOADER_PREFIX, LOADER_PREFIX_SIZE) == 0 && endsWithNoCase(name, ".bin") &&
         isdigit((unsigned char)name[LOADER_PREFIX_SIZE]);
}

// The files of the list of an emulator: the suffix of that one, nullptr if it is not there
static const std::string * suffixInList(EmulatorInfo const & e, std::string const & name) {
  for (auto const & f : e.files)
    if (strcasecmp(f.first.c_str(), name.c_str()) == 0) return &f.second;
  return nullptr;
}

// The images of an emulator without a list have its name first (not firmware.upg or firmware.bin, its own update):
// that name, as the emulator has it, nullptr if it is another file
static const std::string * nameInFile(EmulatorInfo const & e, std::string const & name) {
  if (!endsWithNoCase(name, ".bin") && !endsWithNoCase(name, ".zip")) return nullptr;
  for (const std::string * n : { &e.key, &e.title })
    if (strncasecmp(name.c_str(), n->c_str(), n->size()) == 0) return n;
  return nullptr;
}

bool offersAsset(Target emulator, std::string const & name) {
  if (emulator == TARGET_LOADER) return isLoaderFile(name);
  if (emulator < 1 || emulator > (int)emulators().size()) return false;
  EmulatorInfo const & e = emulators()[emulator - 1];
  return (e.files.empty() ? nameInFile(e, name) : suffixInList(e, name)) != nullptr;
}

std::vector<Offer> offersOf(std::string const & repo, Target emulator, std::vector<Release> const & releases,
                            bool prereleases, Installed const & have) {
  std::vector<Offer> out;
  for (auto const & r : releases) {
    if (r.draft || (r.prerelease && !prereleases)) continue;
    for (auto const & a : r.assets) {
      if (!offersAsset(emulator, a.name)) continue;
      Offer o;
      o.repo = repo;
      o.tag = r.tag;
      o.asset = a.name;
      o.sha256 = a.sha256;
      o.published = r.published;
      o.size = a.size;
      o.prerelease = r.prerelease;
      if (emulator == TARGET_LOADER) {
        o.target = TARGET_LOADER;
        o.version = a.name.substr(LOADER_PREFIX_SIZE, a.name.size() - LOADER_PREFIX_SIZE - 4);
        o.state = againstRunning(o.version, have.loader);
      } else {
        EmulatorInfo const & e = emulators()[emulator - 1];
        o.target = emulator;
        if (!e.files.empty()) {
          // the files of the list: the version is the tag; saved with it in the name
          const std::string * suffix = suffixInList(e, a.name);
          std::string tag = r.tag.size() > 1 && (r.tag[0] == 'v' || r.tag[0] == 'V') && isdigit((unsigned char)r.tag[1])
                                ? r.tag.substr(1)
                                : r.tag;
          o.version = tag + (suffix->empty() ? "" : "." + *suffix);
          size_t dot = a.name.rfind('.');
          o.file = fileName(e.title) + "." + o.version + (dot == std::string::npos ? ".bin" : a.name.substr(dot));
        } else {
          o.version = versionOfAsset(a.name, nameInFile(e, a.name)->c_str());
          o.file = a.name;
        }
        auto f = have.files.find(emulator);
        o.state = f != have.files.end() && f->second.count(toLower(o.file)) ? OFFER_ON_CARD : OFFER_NEW;
      }
      if (o.file.empty()) o.file = o.asset;
      out.push_back(o);
    }
  }
  return out;
}

std::string versionOnCard(Target emulator, std::string const & name) {
  if (emulator < 1 || emulator > (int)emulators().size() || !endsWithNoCase(name, ".bin")) return "";
  EmulatorInfo const & e = emulators()[emulator - 1];
  for (const std::string * n : { &e.key, &e.title }) {
    if (strncasecmp(name.c_str(), n->c_str(), n->size()) != 0) continue;
    std::string v = versionOfAsset(name, n->c_str());
    if (!parseVersion(v).release.empty()) return v;
  }
  return "";
}

void keepNewer(std::vector<Offer> & offers, std::string const & newestOnCard) {
  std::string top = newestOnCard;
  if (top.empty())  // nothing there: the most modern one that is offered
    for (auto const & o : offers)
      if (o.target != TARGET_LOADER && (top.empty() || compareVersions(o.version, top) > 0)) top = o.version;
  for (auto & o : offers) {
    if (o.target == TARGET_LOADER || o.state != OFFER_NEW) continue;
    int c = compareVersions(o.version, top);
    if (newestOnCard.empty() ? c < 0 : c <= 0) o.state = OFFER_OLDER;
  }
}

void newOnce(std::vector<Offer> & offers) {
  for (size_t i = 0; i < offers.size(); ++i) {
    Offer & o = offers[i];
    if (o.target == TARGET_LOADER || o.state != OFFER_NEW) continue;
    for (size_t j = 0; j < i && o.state == OFFER_NEW; ++j) {
      Offer & e = offers[j];
      if (e.target != o.target || e.state != OFFER_NEW || strcasecmp(e.version.c_str(), o.version.c_str()) != 0)
        continue;
      (!o.url.empty() && e.url.empty() ? e : o).state = OFFER_SAME;
    }
  }
}

std::vector<Offer> offersOfManifest(std::string const & manifestUrl, Target emulator, WebManifest const & m,
                                    Installed const & have) {
  std::vector<Offer> out;
  std::string url = manifestFileUrl(manifestUrl, m.path);
  if (emulator < 1 || emulator > (int)emulators().size() || url.empty() || m.version.empty()) return out;
  Offer o;
  o.target = emulator;
  o.repo = manifestUrl;
  o.url = url;
  o.version = m.version.size() > 1 && (m.version[0] == 'v' || m.version[0] == 'V') ? m.version.substr(1) : m.version;
  // "0.1 alpha" is the 0.1.alpha of the file names and of the list of known images
  std::replace(o.version.begin(), o.version.end(), ' ', '.');
  o.tag = o.version;
  o.asset = url.substr(url.rfind('/') + 1);
  o.file = fileName(emulators()[emulator - 1].title) + "." + o.version + ".bin";
  auto f = have.files.find(emulator);
  o.state = f != have.files.end() && f->second.count(toLower(o.file)) ? OFFER_ON_CARD : OFFER_NEW;
  out.push_back(o);
  return out;
}

static std::string escaped(std::string const & s) {
  // tags and file names are simple, but a space or '+' must not break the address
  std::string out;
  for (unsigned char c : s) {
    if (isalnum(c) || strchr("-._~", c))
      out += (char)c;
    else {
      char t[4];
      snprintf(t, sizeof(t), "%%%02X", c);
      out += t;
    }
  }
  return out;
}

std::string offerUrl(Offer const & o) {
  if (!o.url.empty()) return o.url;
  return "https://github.com/" + o.repo + "/releases/download/" + escaped(o.tag) + "/" + escaped(o.asset);
}

// Each text with its length in front (2 bytes), and then the numbers
void packOffer(Offer const & o, std::string & out) {
  for (std::string const * s : { &o.repo, &o.tag, &o.version, &o.asset, &o.sha256, &o.published, &o.file, &o.url }) {
    size_t n = std::min<size_t>(s->size(), 0xFFFF);
    out += (char)(n & 0xFF);
    out += (char)(n >> 8);
    out.append(*s, 0, n);
  }
  int32_t numbers[] = { (int32_t)o.target, (int32_t)o.size, o.prerelease, (int32_t)o.state, (int32_t)o.fit };
  out.append((const char *)numbers, sizeof(numbers));
}

bool unpackOffer(std::string const & in, Offer & o) {
  size_t at = 0;
  for (std::string * s : { &o.repo, &o.tag, &o.version, &o.asset, &o.sha256, &o.published, &o.file, &o.url }) {
    if (at + 2 > in.size()) return false;
    size_t n = (uint8_t)in[at] | (size_t)(uint8_t)in[at + 1] << 8;
    at += 2;
    if (at + n > in.size()) return false;
    s->assign(in, at, n);
    at += n;
  }
  int32_t numbers[5];
  if (at + sizeof(numbers) != in.size()) return false;
  memcpy(numbers, in.data() + at, sizeof(numbers));
  o.target = (Target)numbers[0];
  o.size = (uint32_t)numbers[1];
  o.prerelease = numbers[2] != 0;
  o.state = (OfferState)numbers[3];
  o.fit = numbers[4];
  return true;
}
