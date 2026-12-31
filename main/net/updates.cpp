#include "updates.h"

#include <algorithm>
#include <atomic>
#include <ctype.h>
#include <iterator>
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bigstack.h"
#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "emulators.h"
#include "files.h"
#include "fingerprint.h"
#include "ftpserver.h"
#include "github.h"
#include "logger.h"
#include "manifest.h"
#include "resume.h"
#include "sdcard.h"
#include "sha256.h"
#include "stats.h"
#include "store.h"
#include "text.h"
#include "update.h"
#include "web.h"
#include "wifi.h"

static std::mutex lock;
static UpdateSettings settings;    // of the search running, or of the last one
static UpdateSettings configured;  // the ones given: a search takes them when it starts
static ScanResult result;
static std::atomic<ScanState> state(SCAN_NONE);
static std::vector<ScanStep> steps;
static HttpsStats * live = nullptr;  // of the request running, for its bytes

std::vector<ScanStep> updatesSteps() {
  std::lock_guard<std::mutex> g(lock);
  std::vector<ScanStep> s = steps;
  for (auto & x : s)
    if (x.state == STEP_WORKING && live) x.bytes = live->bytes;
  return s;
}

static void setStep(size_t i, StepState st, int offers = 0, int fresh = 0) {
  std::lock_guard<std::mutex> g(lock);
  if (i >= steps.size()) return;
  steps[i].state = st;
  steps[i].offers = offers;
  steps[i].fresh = fresh;
  if (live) steps[i].bytes = live->bytes;
}

void updatesConfigure(UpdateSettings const & s) {
  std::lock_guard<std::mutex> g(lock);
  configured = s;
  if (state != SCAN_RUNNING) settings = s;  // a search running goes on with the ones it started with
}

ScanState updatesState() { return state; }

void updatesSummary(uint32_t & serial, int & fresh, bool & limited) {
  std::lock_guard<std::mutex> g(lock);
  serial = result.serial;
  fresh = result.fresh;
  limited = result.limited;
}

ScanResult updatesResult() {
  std::lock_guard<std::mutex> g(lock);
  return result;
}

void updatesVisit(std::function<void(ScanResult const &)> const & f) {
  std::lock_guard<std::mutex> g(lock);
  f(result);
}

bool updatesOffer(size_t index, Offer & out) {
  std::lock_guard<std::mutex> g(lock);
  if (index >= result.offers.size()) return false;
  out = result.offers[index];
  return true;
}

bool updatesPartial() {
  std::lock_guard<std::mutex> g(lock);
  return result.partial;
}

// Which of the offers of an emulator are on its card, in a file or inside a zip. The names go by one at a time: a list
// of them (94 of ESPectrum) took 8 KB in one piece, and without PSRAM the board restarted when there was none
static void findOnCard(std::vector<Offer> & offers, Target target) {
  if (offers.empty() || target < 1 || target > (int)emulators().size()) return;
  std::string newest;  // the most modern version there, by the names
  auto found = [&](std::string const & path) {
    const char * name = path.c_str() + path.rfind('/') + 1;  // the whole of it without a folder: npos + 1 is 0
    for (auto & o : offers)
      if (strcasecmp(o.file.c_str(), name) == 0) o.state = OFFER_ON_CARD;
    std::string v = versionOnCard(target, name);
    if (!v.empty() && (newest.empty() || compareVersions(v, newest) > 0)) newest = v;
  };
  cardLock();
  eachFirmware(emulators()[target - 1].key, [&](std::string const & path) {
    found(path);
    ZipDir zip;
    if (endsWithNoCase(path, ".zip") && zip.open(FIRMWARES_DIR "/" + path))
      for (ZipEntry z; zip.next(z);) found(z.name);
  });
  cardUnlock();
  keepNewer(offers, newest);
}

// The manifest of a web installer (manifest.h), read whole: it is small
static bool readManifest(std::string const & url, WebManifest & m, HttpsStats & stats, std::string & err) {
  static const size_t MAX_MANIFEST = 8192;
  std::string text;
  bool got = httpsGet(
      url, "application/json",
      [&](const uint8_t * d, size_t n) {
        text.append((const char *)d, n);
        return text.size() <= MAX_MANIFEST;
      },
      stats, err);
  if (!got) return false;
  if (!parseManifest(text, m)) {
    err = "not a manifest of a web installer";
    return false;
  }
  return true;
}

// What httpsGet says of a connection that did not open
static bool notOpened(std::string const & err) {
  return err.compare(0, 7, "connect") == 0 || err.compare(0, 9, "no memory") == 0;
}

static bool loaderOnlyScan = false;
static std::atomic<bool> cancelled(false);  // updatesCancel()

// The list of known images (fingerprint.h): firmware.json says its revision; when newer than the one in
// use, firmware.db is downloaded next to the list of the card, checked (size, SHA-256, every line) and
// used from now on, before the offers are given what suits this board
static void updateList(size_t step, ScanResult & r) {
  setStep(step, STEP_WORKING);
  HttpsStats stats;
  {
    std::lock_guard<std::mutex> g(lock);
    live = &stats;
  }
  std::string err, json, why;
  int before = dbCount();
  bool ok = httpsGet(
      settings.listUrl + "firmware.json", "application/json",
      [&](const uint8_t * d, size_t n) {
        if (json.size() + n > 1024) return false;
        json.append((const char *)d, n);
        return true;
      },
      stats, err);
  DbRemote remote;
  if (ok && !dbRemoteInfo(json, remote)) {
    ok = false;
    err = "firmware.json not understood";
  }
  if (ok && remote.format != DB_FORMAT)
    why = "format " + std::to_string(remote.format) + ", this loader reads " + std::to_string(DB_FORMAT);
  else if (ok && remote.revision <= dbRevision())
    why = "revision " + std::to_string(remote.revision) + ", the one in use";
  else if (ok) {
    std::string part = std::string(DB_CARD) + ".tmp";
    Sha256 sha;
    uint32_t size = 0;
    cardLock();
    FILE * f = fopen(part.c_str(), "wb");
    cardUnlock();
    ok = f && httpsGet(
                  settings.listUrl + "firmware.db", "application/octet-stream",
                  [&](const uint8_t * d, size_t n) {
                    sha.update(d, n);
                    size += n;
                    cardLock();
                    bool written = size <= 262144 && fwrite(d, 1, n, f) == n;
                    cardUnlock();
                    return written;
                  },
                  stats, err);
    cardLock();
    if (f) ok = fclose(f) == 0 && ok;
    uint8_t digest[32];
    sha.final(digest);
    char hex[65];
    for (int i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    DbFileInfo info;
    if (ok && (size != remote.size || remote.sha256 != hex)) {
      ok = false;
      err = "firmware.db is not the one firmware.json describes";
    } else if (ok && !dbCheckFile(part, info)) {
      ok = false;
      err = "firmware.db: " + info.error;
    } else if (ok && info.revision != remote.revision) {
      ok = false;
      err = "firmware.db has another revision";
    }
    if (ok) {
      ok = replaceFile(part, DB_CARD) && dbUseFile(DB_CARD, info);
      if (!ok) err = "firmware.db not used: " + info.error;
    } else
      remove(part.c_str());
    cardUnlock();
  }
  {
    std::lock_guard<std::mutex> g(lock);
    live = nullptr;
  }
  if (!ok) {
    setStep(step, STEP_FAILED);
    r.errors.push_back("firmware.db: " + err);
    LOG("known images: %s failed, %s", settings.listUrl.c_str(), err.c_str());
    return;
  }
  int added = dbCount() - before;
  setStep(step, STEP_DONE, dbCount(), added > 0 ? added : 0);
  if (why.empty())
    LOG("known images: list revision %u used, %d lines (%d before)", (unsigned)dbRevision(), dbCount(), before);
  else
    LOG("known images: nothing to get (%s)", why.c_str());
}

// Releases read from each repository: fewer without PSRAM, where every offer kept in memory is taken
// from what TLS needs for the next connection
static int releasesWanted = 10;

static void scan() {
  const bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  releasesWanted = noPsram ? 4 : 10;
  bool withList = !loaderOnlyScan && settings.dbUpdate && !settings.listUrl.empty();
  ScanResult r;
  r.partial = loaderOnlyScan;
  // a GitHub repository (owner/repo) or the manifest of a web installer (https://...)
  struct Source {
    std::string repo;
    Target kind;
    bool web;
  };
  std::vector<Source> sources = { { settings.loaderRepo, TARGET_LOADER, false } };
  for (int e = 0; e < (int)emulators().size() && !loaderOnlyScan; ++e) {
    if (e < (int)settings.emulatorRepo.size()) sources.push_back({ settings.emulatorRepo[e], 1 + e, false });
    if (e < (int)settings.emulatorWeb.size()) sources.push_back({ settings.emulatorWeb[e], 1 + e, true });
  }
  {
    // the last result goes now: its memory is for TLS (a search running offers nothing)
    std::lock_guard<std::mutex> g(lock);
    uint32_t serial = result.serial;
    result = ScanResult();
    result.serial = serial;
    steps.clear();
    ScanStep clock;
    clock.kind = TARGET_CLOCK;
    clock.repo = "pool.ntp.org";
    steps.push_back(clock);
    if (withList) {
      ScanStep list;
      list.kind = TARGET_LIST;
      list.repo = settings.listUrl + "firmware.db";
      steps.push_back(list);
    }
    for (auto const & s : sources)
      if (!s.repo.empty()) {
        ScanStep x;
        x.kind = s.kind;
        x.repo = s.repo;
        steps.push_back(x);
      }
  }
  setStep(0, STEP_WORKING);
  logMemoryStep("search");
  // without PSRAM, TLS takes what is left: with less than this no connection opens, and meanwhile the rest of the
  // loader has no memory either
  const size_t SEARCH_MEMORY = 30 * 1024;
  const size_t RETRY_MEMORY = 24 * 1024;  // with the offers of the sources before
  const size_t FILES_MEMORY = 8 * 1024;
  auto waitMemory = [&](size_t bytes, int ms) {
    for (; ms > 0 && noPsram && heap_caps_get_free_size(MALLOC_CAP_8BIT) < bytes && !cancelled; ms -= 200)
      vTaskDelay(pdMS_TO_TICKS(200));
  };
  // the memory of a list of files being sent comes back in a moment
  waitMemory(SEARCH_MEMORY, 10000);
  if (noPsram && heap_caps_get_free_size(MALLOC_CAP_8BIT) < SEARCH_MEMORY) {
    LOG("versions: no memory for the search, %u bytes free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    setStep(0, STEP_FAILED);
    std::lock_guard<std::mutex> g(lock);
    r.errors.push_back(ERROR_SEARCH_MEMORY);
    r.serial = result.serial + 1;
    result = std::move(r);
    return;
  }
  if (!githubClock(15000)) {
    r.errors.push_back(ERROR_SEARCH_CLOCK);
    LOG("versions: no search, pool.ntp.org did not answer");
    setStep(0, STEP_FAILED);
  } else {
    setStep(0, STEP_DONE);
    size_t step = 0;
    if (withList) updateList(++step, r);
    logMemoryPeak("list of known images");
    // the step of each on the screen, and the ones of GitHub first: they share a connection
    std::vector<std::pair<size_t, Source const *>> order;
    for (auto const & s : sources)
      if (!s.repo.empty()) order.push_back({ ++step, &s });
    std::stable_partition(order.begin(), order.end(),
                          [](std::pair<size_t, Source const *> const & x) { return !x.second->web; });
    HttpsKeep connection;
    for (auto const & x : order) {
      if (cancelled) break;
      step = x.first;
      Source const & s = *x.second;
      std::vector<Release> releases;
      HttpsStats stats;
      std::string err;
      {
        std::lock_guard<std::mutex> g(lock);
        live = &stats;
      }
      setStep(step, STEP_WORKING);
      // fewer releases of the extra emulators: the offers of every repository stay in memory
      bool extra = s.kind > 0 && s.kind <= (int)emulators().size() && emulators()[s.kind - 1].extra;
      int wanted = extra ? EXTRA_RELEASES : releasesWanted;
      if (noPsram && s.kind == TARGET_LOADER) wanted = 2;
      WebManifest manifest;
      auto read = [&]() {
        return s.web ? readManifest(s.repo, manifest, stats, err)
                     : githubReleases(
                           s.repo, wanted, [&s](std::string const & name) { return offersAsset(s.kind, name); },
                           releases, stats, err);
      };
      bool ok = read();
      // a connection that did not open (connect 0x7002) is tried once more, and twice without PSRAM: there, a moment
      // without memory for TLS made one source of six fail now and then
      for (int again = noPsram ? 2 : 1; !ok && again && !cancelled && notOpened(err); --again) {
        LOG("versions: %s, %s, trying again", s.repo.c_str(), err.c_str());
        vTaskDelay(pdMS_TO_TICKS(1000));
        waitMemory(RETRY_MEMORY, 15000);
        err.clear();
        releases.clear();
        manifest = WebManifest();
        ok = read();
      }
      if (!ok) {
        setStep(step, STEP_FAILED);
        {
          std::lock_guard<std::mutex> g(lock);
          if (step < steps.size()) steps[step].limited = err == ERROR_LIMIT;
          live = nullptr;
        }
        if (err != ERROR_LIMIT)
          r.errors.push_back(s.repo + ": " + err);
        else if (!r.limited) {  // the web installers are still read
          r.limited = true;
          r.errors.push_back(ERROR_SEARCH_LIMIT);
        }
        LOG("versions: %s failed, %s, internal %u, block %u", s.repo.c_str(), err.c_str(),
            (unsigned)stats.lowestInternal, (unsigned)stats.lowestBlock);
        continue;
      }
      if (s.kind == TARGET_LOADER) r.loaderRead = true;
      // prereleases too with update_channel=prerelease, or when the board runs one already (a beta)
      Installed have;
      have.loader = esp_ota_get_app_description()->version;
      bool pre = settings.prereleases || have.loader.find('-') != std::string::npos;
      std::vector<Offer> o =
          s.web ? offersOfManifest(s.repo, s.kind, manifest, have) : offersOf(s.repo, s.kind, releases, pre, have);
      const int count = releases.size();
      std::vector<Release>().swap(releases);
      waitMemory(FILES_MEMORY, 5000);  // a file that opens without memory restarts the board
      findOnCard(o, s.kind);
      int fresh = 0;
      for (auto const & x : o)
        if (x.state == OFFER_NEW) ++fresh;
      setStep(step, STEP_DONE, o.size(), fresh);
      {
        std::lock_guard<std::mutex> g(lock);
        live = nullptr;
      }
      if (s.web)
        LOG("versions: %s, %s %s, internal %u, block %u", s.repo.c_str(), manifest.name.c_str(),
            manifest.version.c_str(), (unsigned)stats.lowestInternal, (unsigned)stats.lowestBlock);
      else
        LOG("versions: %s, %d releases, %d files, lowest free %u, internal %u, block %u", s.repo.c_str(), count,
            (int)o.size(), (unsigned)stats.lowestFree, (unsigned)stats.lowestInternal, (unsigned)stats.lowestBlock);
      logMemoryPeak(s.repo.c_str());
      r.offers.reserve(r.offers.size() + o.size());  // its room and no more
      r.offers.insert(r.offers.end(), std::make_move_iterator(o.begin()), std::make_move_iterator(o.end()));
    }
  }
  // what the database says of each version for this board; nothing of the loader, nor of the extra
  // emulators: what theirs need is not always told by a text in the image
  for (auto & o : r.offers) {
    int e = o.target - 1;
    if (o.target == TARGET_LOADER || e < 0 || e >= (int)emulators().size() || emulators()[e].extra) continue;
    o.fit = versionFit(targetKey(o.target), o.version, hostBoard);
    // a version on the card: what its image is, when the name of the release is not that of the database
    if (o.fit == FIT_UNKNOWN && o.state == OFFER_ON_CARD)
      o.fit =
          fileFit(targetKey(o.target), std::string(FIRMWARES_DIR "/") + targetKey(o.target) + "/" + o.file, hostBoard);
  }
  // loader and WiFi mode first, then the emulators, as in TARGET order; newest first in each
  std::stable_sort(r.offers.begin(), r.offers.end(),
                   [](Offer const & a, Offer const & b) { return a.target < b.target; });
  newOnce(r.offers);
  for (auto const & o : r.offers)
    if (o.state == OFFER_NEW) ++r.fresh;
  std::lock_guard<std::mutex> g(lock);
  r.serial = result.serial + 1;
  result = std::move(r);          // not a copy: without PSRAM a second list did not always fit
  result.offers.shrink_to_fit();  // the room the list grew into, given back (some KB without PSRAM)
  result.errors.shrink_to_fit();
}

bool updatesCancel(int ms) {
  cancelled = true;
  for (; state == SCAN_RUNNING && ms > 0; ms -= 50) vTaskDelay(pdMS_TO_TICKS(50));
  return state != SCAN_RUNNING;
}

static void scanTask(void *) {
  // the name on the network waits, as in a download: its memory is for TLS
  bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  if (noPsram) wifiPauseName(true);
  scan();
  if (noPsram) wifiPauseName(false);
  if (cancelled) LOG("versions: the search was left");
  logMemory("versions looked for");
  ftpRelease();
  state = cancelled ? SCAN_NONE : SCAN_DONE;
  bigStackEnd();
}

std::vector<size_t> updatesFirstInstall() {
  std::lock_guard<std::mutex> g(lock);
  std::vector<size_t> out;
  for (int e = 0; e < (int)emulators().size(); ++e) {
    if (emulators()[e].extra) continue;
    Target t = 1 + e;
    int web = -1, stable = -1, any = -1;
    for (size_t i = 0; i < result.offers.size(); ++i) {
      Offer const & o = result.offers[i];
      if (o.target != t || o.fit != FIT_OK) continue;  // only what is known to suit the board
      if (any < 0) any = i;                            // newest first in each target
      if (!o.url.empty() && web < 0) web = i;
      if (!o.prerelease && stable < 0) stable = i;
    }
    int pick = web >= 0 ? web : stable >= 0 ? stable : any;
    if (pick >= 0) out.push_back(pick);
  }
  return out;
}

std::vector<size_t> updatesNew(uint64_t * bytes) {
  std::lock_guard<std::mutex> g(lock);
  std::vector<size_t> out;
  if (bytes) *bytes = 0;
  for (size_t i = 0; i < result.offers.size(); ++i) {
    Offer const & o = result.offers[i];
    if (o.target == TARGET_LOADER || o.state != OFFER_NEW || o.fit != FIT_OK) continue;
    out.push_back(i);
    if (bytes) *bytes += o.size;
  }
  return out;
}

static std::atomic<bool> getStopped{ false };
void updatesGetStop() { getStopped = true; }

bool updatesScan(bool loaderOnly) {
  // asked for twice at once (the page and the menu): only one starts it
  ScanState before = state.exchange(SCAN_RUNNING);
  if (before == SCAN_RUNNING) return true;
  if (!ftpHold()) {
    state = before;
    return false;
  }
  {
    std::lock_guard<std::mutex> g(lock);
    settings = configured;
  }
  loaderOnlyScan = loaderOnly;
  cancelled = false;
  // its own stack is the one of TLS (core 0, with WiFi: see runWithTlsStack)
  if (!bigStackTask(scanTask, "versions", TLS_STACK, nullptr, 5)) {
    state = SCAN_DONE;
    ftpRelease();
  }
  return true;
}

// Without PSRAM the list found leaves its memory (some 9 KB) to a download, and waits on the card. With less, the WiFi
// lost packets: 3 KB/s, and the download cut before its end
static const char OFFERS_FILE[] = LOADER_DIR "/offers.tmp";

static bool stashOffers(uint32_t & serial) {
  cardLock();
  bool ok = false;
  {
    CardWriter f(OFFERS_FILE);
    std::lock_guard<std::mutex> g(lock);
    serial = result.serial;
    std::string one;
    ok = f.isOpen();
    for (Offer const & o : result.offers) {
      one.clear();
      packOffer(o, one);
      uint32_t n = one.size();
      ok = ok && f.write(&n, sizeof(n)) && f.write(one.data(), n);
    }
    ok = f.close() && ok;
    if (ok) std::vector<Offer>().swap(result.offers);
  }
  if (!ok) remove(OFFERS_FILE);
  cardUnlock();
  return ok;
}

static void unstashOffers(uint32_t serial) {
  cardLock();
  std::vector<Offer> offers;
  bool ok = false;
  {
    CardFile f(OFFERS_FILE);
    long size = f.isOpen() ? f.size() : -1, at = 0;
    std::string one;
    uint32_t n = 0;
    ok = size >= 0;
    while (ok && at < size) {
      ok = f.read(at, &n, sizeof(n)) && at + (long)sizeof(n) + (long)n <= size;
      if (!ok) break;
      one.resize(n);
      offers.emplace_back();
      ok = f.read(at + sizeof(n), &one[0], n) && unpackOffer(one, offers.back());
      at += sizeof(n) + n;
    }
  }
  remove(OFFERS_FILE);
  cardUnlock();
  std::lock_guard<std::mutex> g(lock);
  if (state == SCAN_RUNNING || result.serial != serial) return;  // another search came
  if (ok) {
    offers.shrink_to_fit();
    result.offers = std::move(offers);
    return;
  }
  LOG("versions: the list could not be read back from the card");  // looked for again when asked
  result = ScanResult();
  result.serial = serial;
  state = SCAN_NONE;
}

GetResult updatesGet(size_t index, std::function<void(uint32_t, uint32_t)> const & progress, std::string & error,
                     std::function<void(NStr)> const & stage, uint64_t * missing, void (*waiting)()) {
  Offer o;
  {
    std::lock_guard<std::mutex> g(lock);
    if (index >= result.offers.size()) {
      error = "no such offer";
      return GET_FAILED;
    }
    o = result.offers[index];
  }
  getStopped = false;
  bool emulator = o.target != TARGET_LOADER;
  std::string dest = emulator ? std::string(FIRMWARES_DIR "/") + targetKey(o.target) + "/" + o.file : "";
  std::string part = emulator ? dest + UPLOAD_SUFFIX : std::string(LOADER_DIR "/update" UPLOAD_SUFFIX);
  if (emulator && firmwarePath(targetKey(o.target) + "/" + o.file, true).empty()) {
    error = "file name not allowed";
    return GET_FAILED;
  }
  if (!ftpHold()) {
    error = "ftp";
    return GET_FAILED;
  }
  // with the card locked
  auto fits = [&](uint32_t size) {
    uint64_t need = (uint64_t)size + STORE_MARGIN;
    if (sdFits(need)) return true;
    uint64_t left = sdSpaceKnown().free;
    if (missing) *missing = need > left ? need - left : 0;
    LOG("versions: %s does not fit in the card: %u bytes, %u KB free", o.asset.c_str(), (unsigned)size,
        (unsigned)(left / 1024));
    error = "space";
    return false;
  };
  cardLock();
  bool room = fits(o.size);
  cardUnlock();
  if (!room) {
    ftpRelease();
    return GET_FAILED;
  }
  GetResult res = GET_FAILED;
  LOG("versions: getting %s, %u bytes free, largest block %u", o.asset.c_str(), (unsigned)esp_get_free_heap_size(),
      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  // without PSRAM the handshake of TLS needs what is left: the name on the network waits meanwhile
  bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  uint32_t serial = 0;
  bool stashed = false;
  if (noPsram) {
    stashed = stashOffers(serial);
    wifiPauseName(true);
    LOG("versions: name on the network off for the download, %u bytes free, largest block %u",
        (unsigned)esp_get_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  }
  auto get = [&]() {
    cardLock();
    if (emulator) makeParents(dest);
    std::unique_ptr<CardWriter> f(new CardWriter(part));
    cardUnlock();
    if (!f->isOpen()) {
      error = "write";
      return;
    }
    Sha256 sha;
    bool written = true, asked = false;
    HttpsStats stats;
    // for the log, to know why one was slow: the longest time without anything, and the weakest signal
    int64_t start = esp_timer_get_time(), last = start, measured = 0;
    int longest = 0, signal = 0;
    uint32_t received = 0;
    auto msSince = [](int64_t t) { return (int)((esp_timer_get_time() - t) / 1000); };
    auto measure = [&]() {
      int now = wifiSignal();
      if (now && (!signal || now < signal)) signal = now;
      measured = esp_timer_get_time();
    };
    auto sink = [&](const uint8_t * d, size_t n) {
      longest = std::max(longest, msSince(last));
      if (msSince(measured) >= 2000) measure();
      sha.update(d, n);
      received += n;
      cardLock();
      // its size was not in the list: known now
      if (!o.size && !asked && stats.length) written = fits(stats.length);
      asked = true;
      written = written && f->write(d, n);
      cardUnlock();
      progress(stats.bytes, o.size ? o.size : stats.length);
      last = esp_timer_get_time();
      if (getStopped) written = false;
      return written;
    };
    // a download cut goes on where it was, with a new connection
    Retries retries;
    bool got = false;
    for (;;) {
      last = esp_timer_get_time();
      got = httpsGet(offerUrl(o), "application/octet-stream", sink, stats, error, true);
      if (got || !written || !worthRetry(error, stats.status)) break;
      longest = std::max(longest, msSince(last));
      measure();
      int wait = retries.wait(stats.bytes, msSince(start));
      if (wait < 0) break;
      LOG("versions: %s %s, signal %d dBm, trying again from %u in %d s", o.asset.c_str(), error.c_str(), wifiSignal(),
          (unsigned)stats.bytes, wait / 1000);
      vTaskDelay(pdMS_TO_TICKS(wait));
      error.clear();
      if (stats.bytes) continue;
      // from the start: nothing had come, or the server does not give the rest
      cardLock();
      f.reset();
      f.reset(new CardWriter(part));
      written = f->isOpen();
      cardUnlock();
      sha.reset();
      asked = false;
      if (!written) break;
    }
    if (getStopped) {
      error = "stopped";
      got = false;
    }
    if (got && o.size && stats.bytes != o.size) {
      // not the file of the list: published again since, or something else in its place
      error = "size " + std::to_string(stats.bytes) + ", not " + std::to_string(o.size);
      got = false;
    }
    stats.ms = msSince(start);
    cardLock();
    written = f->close() && written;
    cardUnlock();
    uint8_t digest[32];
    sha.final(digest);
    char hex[65];
    for (int i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    LOG("versions: %s %s, %u bytes in %d ms, sha256 %s, lowest free %u, lowest block %u", o.asset.c_str(),
        got ? "downloaded" : error.c_str(), (unsigned)stats.bytes, stats.ms,
        !got               ? "not checked"
        : o.sha256.empty() ? "not given"
        : o.sha256 == hex  ? "ok"
                           : "WRONG",
        (unsigned)stats.lowestFree, (unsigned)stats.lowestBlock);
    LOG("versions: %u KB/s, cut %d times, longest pause %d ms, weakest signal %d dBm",
        stats.ms > 0 ? (unsigned)((uint64_t)received * 1000 / 1024 / stats.ms) : 0, retries.count, longest, signal);
    cardLock();
    if (!got || !written) {
      if (error.empty()) error = "write";
      remove(part.c_str());
    } else if (!o.sha256.empty() && o.sha256 != hex) {
      error = "sha256";
      remove(part.c_str());
    } else if (emulator) {
      if (stage) stage(N_CHECKING);
      // without a SHA-256 to compare, the image itself says whether it came whole; a zip has its directory at the end
      bool whole = checkContent(part, o.file) == CONTENT_OK &&
                   (!o.sha256.empty() || endsWithNoCase(o.file, ".zip") || wholeImage(part));
      if (!whole) {
        error = "content";
        remove(part.c_str());
      } else {
        if (replaceFile(part, dest))
          res = GET_SAVED;
        else
          error = "write";
      }
    } else {
      AppInfo app;
      if (stage) stage(N_UPDATING);
      SystemResult s = installSystem(part, app);
      if (s == SYSTEM_SAVED)
        res = GET_UPDATE_SAVED;
      else
        error = s == SYSTEM_REJECTED ? "content" : "write";
    }
    cardUnlock();
  };
  runWithTlsStack(get, waiting);
  if (noPsram) wifiPauseName(false);
  if (stashed) unstashOffers(serial);
  ftpRelease();
  if (res == GET_SAVED) {
    // its fingerprint now, so the page and the menu know what it is
    if (stage) stage(N_CHECKING);
    cardLock();
    fingerprintFile(targetKey(o.target).c_str(), dest);
    cardUnlock();
  }
  if (res != GET_FAILED) {
    // the offer is now on the card or installed
    std::lock_guard<std::mutex> g(lock);
    if (index < result.offers.size() && result.offers[index].state == OFFER_NEW) {
      result.offers[index].state = emulator ? OFFER_ON_CARD : OFFER_INSTALLED;
      --result.fresh;
    }
  }
  return res;
}
