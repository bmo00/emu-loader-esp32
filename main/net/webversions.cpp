// The versions on the web page: those of GitHub, the loader, the slots and the list of known images.
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <utime.h>
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_timer.h"

#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "customrom.h"
#include "emulators.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "github.h"
#include "logger.h"
#include "sha256.h"
#include "slotstate.h"
#include "store.h"
#include "swap.h"
#include "update.h"
#include "updates.h"
#include "webparts.h"
#include "wifi.h"

using namespace web;

void web::restartSoon() {
  std::lock_guard<std::mutex> g(activityLock);
  activity.restart = true;
  ++activity.serial;
}

// The answer to a loader image received (installSystem), and what follows
static esp_err_t systemAnswer(httpd_req_t * r, SystemResult res, AppInfo const & app) {
  switch (res) {
  case SYSTEM_REJECTED:
    event(N_REJECTED, app.project.empty() ? std::string("update") : app.project + " " + app.version);
    return error(r, "422 Unprocessable Entity", app.project.empty() ? "content" : "project");
  case SYSTEM_FAILED: event(N_LOADER_FAILED, app.version); return error(r, "500 Internal Server Error", "write");
  case SYSTEM_SAVED:
  default:
    // the menu installs it and comes back here: the page waits for the new version
    event(N_LOADER_UPDATED, app.version);
    json(r, std::string("{\"kind\":\"loader\",\"version\":") + jsonString(app.version) + "}");
    restartSoon();
    return ESP_OK;
  }
}

// loader-<v>.bin, checked whole before anything is replaced
esp_err_t web::updateApp(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string part = LOADER_DIR "/update" UPLOAD_SUFFIX;
  // what the page says it sends, only for the screen: the image itself is checked below
  std::string shown = query(r, "version").substr(0, 32);
  esp_err_t e =
      receive(r, part, shown.empty() ? std::string("update") : shown, shown.empty() ? N_RECEIVING : N_RECEIVING_LOADER);
  if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
  long mtime = atol(query(r, "mtime").c_str());
  if (mtime > 0) {
    struct utimbuf t = { mtime, mtime };
    utime(part.c_str(), &t);
  }
  AppInfo app;
  working(N_UPDATING, shown, 0, 0);
  SystemResult res = installSystem(part, app);
  working(N_COUNT, "", 0, 0);
  return systemAnswer(r, res, app);
}

static bool validRepo(std::string const & r) {
  size_t slash = r.find('/');
  if (slash == std::string::npos || slash == 0 || slash + 1 == r.size() || r.size() > 100) return false;
  for (size_t i = 0; i < r.size(); ++i)
    if (i != slash && !isalnum((unsigned char)r[i]) && !strchr("._-", r[i])) return false;
  return true;
}

static std::string statsJson(HttpsStats const & s) {
  return "{\"status\":" + decimal(s.status) + ",\"bytes\":" + decimal(s.bytes) + ",\"ms\":" + decimal(s.ms) +
         ",\"lowest_free\":" + decimal(s.lowestFree) + ",\"lowest_internal\":" + decimal(s.lowestInternal) +
         ",\"lowest_block\":" + decimal(s.lowestBlock) + "}";
}

// Updates from GitHub, phase 1: whether HTTPS fits on the board. Lists the releases of a
// repository, downloads one file (the first whose name contains 'asset') checking its SHA-256
// against the one GitHub gives, and with save=1 also writes it to the card, reads it back and
// deletes it. Answers with times, speed and the lowest free memory.
esp_err_t web::githubTest(httpd_req_t * r) {
  std::string repo = query(r, "repo"), want = query(r, "asset");
  if (repo.empty()) repo = updateRepo;
  if (want.empty()) want = ".bin";
  bool save = query(r, "save") == "1";
  int count = atoi(query(r, "count").c_str());
  if (count < 1 || count > 10) count = 3;
  if (!validRepo(repo)) return error(r, "400 Bad Request", "repo");
  std::string out;
  uint32_t before = esp_get_free_heap_size();
  LOG("github test: %s, %u bytes free", repo.c_str(), (unsigned)before);
  bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  if (noPsram) wifiPauseName(true);  // as a real download does
  runWithTlsStack([&]() {
    int64_t t = esp_timer_get_time();
    bool clock = githubClock(15000);
    int clockMs = (esp_timer_get_time() - t) / 1000;
    out = "{\"repo\":" + jsonString(repo) + ",\"free_before\":" + decimal(before) +
          ",\"clock\":" + (clock ? "true" : "false") + ",\"clock_ms\":" + decimal(clockMs);
    if (!clock) {
      out += ",\"error\":\"clock\"}";
      return;
    }
    std::vector<Release> releases;
    HttpsStats api;
    std::string err;
    bool listed = githubReleases(
        repo, count, [&want](std::string const & name) { return name.find(want) != std::string::npos; }, releases, api,
        err);
    out += ",\"api\":" + statsJson(api) + ",\"releases\":[";
    for (size_t i = 0; i < releases.size(); ++i)
      out += std::string(i ? "," : "") + "{\"tag\":" + jsonString(releases[i].tag) +
             ",\"prerelease\":" + (releases[i].prerelease ? "true" : "false") +
             ",\"assets\":" + decimal(releases[i].assets.size()) + "}";
    out += "]";
    LOG("github test: releases %s, %d found, %d ms, lowest free %u", listed ? "ok" : err.c_str(), (int)releases.size(),
        api.ms, (unsigned)api.lowestFree);
    if (!listed) {
      out += ",\"error\":" + jsonString("releases: " + err) + "}";
      return;
    }
    ReleaseAsset const * asset = nullptr;
    Offer o;  // for its address
    o.repo = repo;
    for (auto const & rel : releases)
      for (auto const & a : rel.assets)
        if (!asset && !rel.draft && a.name.find(want) != std::string::npos) {
          asset = &a;
          o.tag = rel.tag;
          o.asset = a.name;
        }
    if (!asset) {
      out += ",\"error\":\"no asset\"}";
      return;
    }
    // download: SHA-256 and CRC32 of what arrives, and the file on the card with save=1
    Sha256 sha;
    uint32_t crc = 0;
    std::unique_ptr<CardWriter> f;
    std::string part = LOADER_DIR "/github" UPLOAD_SUFFIX;
    if (save) {
      cardLock();
      f.reset(new CardWriter(part));
      cardUnlock();
    }
    HttpsStats dl;
    bool got = httpsGet(
        offerUrl(o), "application/octet-stream",
        [&](const uint8_t * d, size_t n) {
          sha.update(d, n);
          crc = crc32Update(crc, d, n);
          if (f) {
            cardLock();
            f->write(d, n);
            cardUnlock();
          }
          working(N_DOWNLOADING, asset->name, dl.bytes, asset->size);
          return true;
        },
        dl, err);
    working(N_COUNT, "", 0, 0);
    uint8_t digest[32];
    sha.final(digest);
    char hexDigest[65];
    for (int i = 0; i < 32; ++i) snprintf(hexDigest + i * 2, 3, "%02x", digest[i]);
    bool shaOk = !asset->sha256.empty() && asset->sha256 == hexDigest;
    uint32_t stored = 0;
    bool readBack = false;
    if (f) {
      cardLock();
      Piece piece;
      readBack = f->close() && piece.data && cardCrc(piece.data, part, 0, dl.bytes, stored) && stored == crc;
      remove(part.c_str());
      cardUnlock();
    }
    int kbs = dl.ms ? (int)((uint64_t)dl.bytes * 1000 / 1024 / dl.ms) : 0;
    out += ",\"asset\":" + jsonString(asset->name) + ",\"size\":" + decimal(asset->size) +
           ",\"download\":" + statsJson(dl) + ",\"kb_per_s\":" + decimal(kbs) + ",\"sha256\":\"" + hexDigest +
           "\",\"sha256_github\":" + jsonString(asset->sha256) + ",\"sha256_ok\":" + (shaOk ? "true" : "false");
    if (save) out += std::string(",\"saved_and_read_back\":") + (readBack ? "true" : "false");
    if (!got) out += ",\"error\":" + jsonString("download: " + err);
    out += "}";
    LOG("github test: %s %s, %u bytes in %d ms (%d KB/s), sha256 %s, lowest free %u, lowest block %u",
        asset->name.c_str(), got ? "downloaded" : err.c_str(), (unsigned)dl.bytes, dl.ms, kbs,
        shaOk                   ? "ok"
        : asset->sha256.empty() ? "not given"
                                : "WRONG",
        (unsigned)dl.lowestFree, (unsigned)dl.lowestBlock);
  });
  if (noPsram) wifiPauseName(false);
  if (out.empty()) return error(r, "503 Service Unavailable", "memory");  // no task for TLS
  return json(r, out);
}

// The versions found, sent a piece at a time from the list itself: without PSRAM, a copy of the list
// and the whole answer in one text did not always fit (and the loader stopped)
static esp_err_t sendOffers(httpd_req_t * r) {
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  bool running = updatesState() == SCAN_RUNNING, ok = true;
  auto send = [&](std::string const & s) { ok = ok && httpd_resp_send_chunk(r, s.data(), s.size()) == ESP_OK; };
  auto offer = [](size_t i, Offer const & o) {
    return std::string(i ? "," : "") + "{\"id\":" + decimal(i) + ",\"target\":" + jsonString(targetKey(o.target)) +
           ",\"repo\":" + jsonString(o.repo) + ",\"tag\":" + jsonString(o.tag) +
           ",\"version\":" + jsonString(o.version) + ",\"asset\":" + jsonString(o.file) +
           ",\"size\":" + decimal(o.size) + ",\"date\":" + jsonString(o.published) +
           ",\"prerelease\":" + (o.prerelease ? "true" : "false") + ",\"web\":" + (o.url.empty() ? "false" : "true") +
           ",\"sha256\":" + (o.sha256.empty() ? "false" : "true") + ",\"state\":\"" + OFFER_STATE_KEY[o.state] +
           "\",\"fit\":" + decimal(o.fit) + "}";
  };
  // while a search runs: only its steps
  updatesVisit([&](ScanResult const & res) {
    send("{\"running\":" + std::string(running ? "true" : "false") + ",\"fresh\":" + decimal(running ? 0 : res.fresh) +
         ",\"partial\":" + (!running && res.partial ? "true" : "false") + ",\"wait\":" + decimal(githubWait()) +
         ",\"offers\":[");
    if (!running)
      for (size_t i = 0; i < res.offers.size() && ok; ++i) send(offer(i, res.offers[i]));
    send("],\"errors\":[");
    if (!running)
      for (size_t i = 0; i < res.errors.size() && ok; ++i) send(std::string(i ? "," : "") + jsonString(res.errors[i]));
  });
  // the steps of the search running (or of the last one)
  static const char * const STEP_KEY[] = { "waiting", "working", "done", "failed" };
  send("],\"steps\":[");
  std::vector<ScanStep> steps = updatesSteps();
  for (size_t i = 0; i < steps.size() && ok; ++i)
    send(std::string(i ? "," : "") + "{\"what\":" +
         jsonString(steps[i].kind == TARGET_CLOCK  ? "clock"
                    : steps[i].kind == TARGET_LIST ? "list"
                                                   : targetKey(steps[i].kind)) +
         ",\"repo\":" + jsonString(steps[i].repo) + ",\"state\":\"" + STEP_KEY[steps[i].state] +
         "\",\"bytes\":" + decimal(steps[i].bytes) + ",\"offers\":" + decimal(steps[i].offers) +
         ",\"fresh\":" + decimal(steps[i].fresh) + ",\"limited\":" + (steps[i].limited ? "true" : "false") + "}");
  send("]}");
  if (!ok) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

esp_err_t web::versionsScan(httpd_req_t * r) {
  // peek=1: what was found already (and the steps of a search running), without searching
  if (query(r, "peek") == "1") return sendOffers(r);
  // a search of the loader alone does not count as one of everything
  if (query(r, "cached") != "1" || updatesState() == SCAN_NONE || updatesPartial()) {
    if (!updatesScan()) return error(r, "409 Conflict", "ftp");
  }
  // start=1: answers at once; the page follows the search with peek=1
  if (query(r, "start") == "1") return sendOffers(r);
  while (updatesState() == SCAN_RUNNING) vTaskDelay(pdMS_TO_TICKS(200));
  return sendOffers(r);
}

esp_err_t web::versionsGet(httpd_req_t * r) {
  std::string id = query(r, "id");
  if (id.empty() || updatesState() == SCAN_RUNNING) return error(r, "400 Bad Request", "id");
  if (id.find_first_not_of("0123456789") != std::string::npos) return error(r, "400 Bad Request", "id");
  size_t index = strtoul(id.c_str(), nullptr, 10);
  // its place in the list is of that search: after another one it can be of something else
  std::string tag = query(r, "tag"), asset = query(r, "asset"), name, version, err;
  uint64_t missing = 0;
  {
    // only what is needed: the whole list stays out of the memory left for TLS
    Offer o;
    if (!updatesOffer(index, o) || (!tag.empty() && tag != o.tag) || (!asset.empty() && asset != o.file))
      return error(r, "404 Not Found", "missing");
    name = o.file;
    version = o.version;
  }
  takeServer(r);
  GetResult got = updatesGet(
      index, [&](uint32_t done, uint32_t total) { working(N_DOWNLOADING, name, done, total); }, err,
      [&](NStr s) { working(s, name, 0, 0); }, &missing, turnAway);
  working(N_COUNT, "", 0, 0);
  switch (got) {
  case GET_SAVED: event(N_RECEIVED, name); return json(r, "{\"done\":\"saved\"}");
  case GET_UPDATE_SAVED:
    event(N_LOADER_UPDATED, version);
    json(r, "{\"done\":\"update\"}");
    restartSoon();
    return ESP_OK;
  default:
    event(N_REJECTED, name);
    if (err == "space")
      return json(r, "{\"error\":\"space\",\"missing\":" + decimal(missing) + "}", "507 Insufficient Storage");
    return error(r, "500 Internal Server Error",
                 err == "sha256"    ? "sha256"
                 : err == "ftp"     ? "ftp"
                 : err == "content" ? "content"
                                    : "download");
  }
}

// A version of the card to flash: the menu does it at its next start (BOOT_REQUEST), then starts it
// (then=boot) or comes back to the WiFi mode (then=flash), in the slot chosen (slot=<n>), if any. Answers with its id and version, and the
// board restarts.
esp_err_t web::bootRequest(httpd_req_t * r) {
  std::string rel = query(r, "path"), entry = query(r, "entry"), path = firmwarePath(rel, false);
  bool stay = query(r, "then") == "flash";
  std::string id = query(r, "id");  // or the id of a version, instead of its file
  if (path.empty() && id.empty()) return error(r, "400 Bad Request", "path");
  TlsMemory alone(TURN_MS);  // before the card: a search waits for it with the card free
  if (!alone.ok) return error(r, "503 Service Unavailable", "memory");
  if (!heap_caps_get_total_size(MALLOC_CAP_SPIRAM)) httpsDrop();
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  // that one alone, by its id: the first of the card with it is the one the menu would flash
  std::string key = emulatorKey(id.empty() ? rel : id), wanted = id;
  if (wanted.empty()) {
    Emulator file = scanFile(key, path);
    for (auto const & v : file.versions)
      if (v.entry == entry) wanted = v.id;
  }
  if (wanted.empty()) return error(r, "404 Not Found", "missing");
  std::vector<Emulator> catalog = scanCatalog(key, wanted);
  loadFingerprints(catalog);
  Version const * found = nullptr;
  for (auto const & e : catalog)
    for (auto const & v : e.versions)
      if (id.empty() ? v.path == path && v.entry == entry : v.id == id) found = &v;
  if (!found) return error(r, "404 Not Found", "missing");
  FILE * f = fopen(BOOT_REQUEST, "wb");
  if (!f) return error(r, "500 Internal Server Error", "write");
  std::string slot = query(r, "slot");
  if (!slot.empty()) slot = "\t" + decimal(atoi(slot.c_str()));
  fprintf(f, "%s\t%s%s\n", found->id.c_str(), stay ? "flash" : "boot", slot.c_str());
  if (fclose(f) != 0) return error(r, "500 Internal Server Error", "write");
  LOG("web: %s %s requested", stay ? "flashing" : "booting", found->id.c_str());
  json(r, "{\"id\":" + jsonString(found->id) + ",\"version\":" + jsonString(found->shown()) + "}");
  restartSoon();
  return ESP_OK;
}

// The slots of the flash (swap.h, SlotUse), empty on a board without them:
// [{"n":<number>,"name":<the one shown>,"size":<bytes>,"use":<0-5>,"id":<version>}...]. POST op=free&slot=<n> empties one
esp_err_t web::slotsApi(httpd_req_t * r) {
  // saving the settings of the version loaded has nothing to ask, and the screen is of another task
  struct : SwapUi {
    void step(Str, std::string const &) override {}
    const char * translate(Str) override { return ""; }
    void progress(int) override {}
    bool confirmCopy(std::string const &) override { return false; }
    bool confirm(Str) override { return false; }
    bool confirmReplace(std::vector<std::string> const &) override { return false; }
    void notice(Str) override {}
    Lang language() override { return LANG_EN; }
  } silent;
  std::lock_guard<std::recursive_mutex> g(card);
  if (r->method == HTTP_POST) cardCheck();
  if (r->method == HTTP_POST && failed(freeSlot(atoi(query(r, "slot").c_str()), silent)))
    return error(r, "409 Conflict", "slot");
  if (r->method == HTTP_POST) imagesChanged();
  std::string s = "[";
  for (auto const & i : slotList())
    s += std::string(s.size() > 1 ? "," : "") + "{\"n\":" + decimal(i.n) + ",\"name\":" + jsonString(slotLabel(i.n)) +
         ",\"size\":" + decimal(i.size) + ",\"use\":" + decimal(i.use) + ",\"id\":" + jsonString(i.id) + "}";
  return json(r, s + "]");
}

// The fingerprint database, so the page can tell what a file is before sending it
esp_err_t web::database(httpd_req_t * r) {
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-cache");  // it changes with the list of the card
  std::string s = "[";
  for (int i = 0; i < dbCount(); ++i) {
    DbEntry const & e = dbEntry(i);
    char sha[65];
    for (int k = 0; k < 32; ++k) snprintf(sha + 2 * k, 3, "%02x", e.sha[k]);
    s += std::string(i ? "," : "") + "[\"" + sha + "\"," + jsonString(e.emulator) + "," + jsonString(e.version) + "," +
         (e.official ? "1" : "0") + "," + decimal(e.origin) + "," + decimal(e.stage) + "," + decimal(e.needs) + "]";
    if (s.size() > 3000) {
      if (httpd_resp_send_chunk(r, s.data(), s.size()) != ESP_OK) return ESP_FAIL;
      s.clear();
    }
  }
  s += "]";
  if (httpd_resp_send_chunk(r, s.data(), s.size()) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The list of known images in use (GET): its revision, whether it is the one of the card, its lines.
// POST: a firmware.db sent from the page, kept as the list of the card if it is good and newer;
// POST op=builtin: the list of the card goes, and the one built into the loader is used.
esp_err_t web::knownImages(httpd_req_t * r) {
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_POST && query(r, "op") == "builtin") {
    remove(DB_CARD);
    dbUseBuiltIn();
    LOG("web: the list of known images built in is used, the one of the card deleted");
  } else if (r->method == HTTP_POST) {
    if (fileSize(r) > 262144) return error(r, "413 Payload Too Large", "size");
    std::string part = std::string(DB_CARD) + ".tmp";
    if (receive(r, part, "firmware.db") != ESP_OK) return ESP_OK;  // receive() answered
    working(N_COUNT, "", 0, 0);
    DbFileInfo info;
    bool checked = dbCheckFile(part, info);
    bool newer = checked && info.revision > dbRevision();
    if (newer) {
      newer = replaceFile(part, DB_CARD) && dbUseFile(DB_CARD, info);
    } else
      remove(part.c_str());
    LOG("web: firmware.db, revision %u, %d lines: %s", (unsigned)info.revision, info.lines,
        !checked ? info.error.c_str()
        : newer  ? "used"
                 : "not newer than the one in use");
    if (!checked) return json(r, "{\"error\":" + jsonString(info.error) + "}", "422 Unprocessable Entity");
    if (!newer) return json(r, "{\"error\":\"older\"}", "409 Conflict");
  }
  return json(r, "{\"revision\":" + decimal(dbRevision()) + ",\"builtin\":" + decimal(dbBuiltInRevision()) +
                     ",\"card\":" + (dbFromCard() ? "true" : "false") + ",\"lines\":" + decimal(dbCount()) + "}");
}
