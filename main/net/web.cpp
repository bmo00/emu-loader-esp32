#include "web.h"

#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <memory>
#include <mutex>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <utime.h>
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvsedit.h"
#include "nvsread.h"

#include "bigstack.h"
#include "binfile.h"
#include "board.h"
#include "cardfile.h"
#include "catalog.h"
#include "config.h"
#include "customrom.h"
#include "emulators.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "ftpserver.h"
#include "github.h"
#include "input.h"
#include "logger.h"
#include "logos.h"
#include "room.h"
#include "screen.h"
#include "sdcard.h"
#ifdef LOADER_TEST_MEMORY
#include "../../tools/test_memory.h"
#endif
#include "sha256.h"
#include "slotstate.h"
#include "stats.h"
#include "store.h"
#include "swap.h"
#include "text.h"
#include "update.h"
#include "updates.h"
#include "versions.h"
#include "zipedit.h"

// page.html, compressed when built (main/CMakeLists.txt)
extern const char PAGE_START[] asm("_binary_page_html_gz_start");
extern const char PAGE_END[] asm("_binary_page_html_gz_end");

static httpd_handle_t server = nullptr;
static Lang language = LANG_EN;
static std::string runningOn;

void webSetBoard(std::string const & name) { runningOn = name; }
static int psramKB = -1;
void webSetPsram(int kb) { psramKB = kb; }
static Config * settings = nullptr;
void webSetConfig(Config * c) { settings = c; }

static std::string updateRepo;
void webSetUpdateRepo(std::string const & repo) { updateRepo = repo; }
static std::mutex activityLock;
static Activity activity;
static std::recursive_mutex card;
static const int CHUNK = 4096;
// A piece of a transfer, reserved only while a request needs it: the memory is for TLS otherwise
struct Piece {
  char * data;  // whole sectors go straight from and to the card
  // waitForMemory() lets a request in with less than this in one piece: it is waited for a moment
  Piece() {
    for (int i = 0; !(data = (char *)cardBuffer(CHUNK)) && i < 20; ++i) vTaskDelay(pdMS_TO_TICKS(100));
  }
  ~Piece() { free(data); }
  Piece(Piece const &) = delete;
  Piece & operator=(Piece const &) = delete;
};

void cardLock() { card.lock(); }
void cardUnlock() { card.unlock(); }
static bool cardTryLock() { return card.try_lock(); }

static int cardKHz = 19000;
static int remounts = 0;
static bool (*holdMenu)(bool) = nullptr;
void webHoldMenu(bool (*hold)(bool)) { holdMenu = hold; }

// The card can stop answering while WiFi sends (seen on a TTGO VGA32 during downloads): it is
// mounted again. Called with the card locked.
static bool remount(const char * why) {
  ++remounts;
  if (holdMenu && !holdMenu(true)) {
    LOG("web: card not mounted again (%s): the menu is using it", why);
    return false;
  }
  ftpCardGone();
  sdUnmount();
  vTaskDelay(pdMS_TO_TICKS(100));
  bool ok = sdMount(cardKHz);
  if (holdMenu) holdMenu(false);
  LOG("web: card mounted again (%s, %d times): %s", why, remounts, ok ? "ok" : "FAILED");
  return ok;
}

// Checked before each request: a card that stopped answering is mounted again
static void cardCheck() {
  struct stat st;
  if (stat(LOADER_DIR, &st) != 0) remount("not answering");
}

// images: what the menu shows may have changed
static void event(NStr what, std::string const & name, bool images = true) {
  std::lock_guard<std::mutex> g(activityLock);
  if (images && what != N_SENT && what != N_REJECTED) ++activity.images;
  activity.events.push_back({ what, name });
  if (activity.events.size() > 3) activity.events.erase(activity.events.begin());
  ++activity.serial;
}

static void imagesChanged() {
  std::lock_guard<std::mutex> g(activityLock);
  ++activity.images;
}

static void working(NStr doing, std::string const & name, uint32_t done, uint32_t total) {
  std::lock_guard<std::mutex> g(activityLock);
  if (doing != activity.doing || name != activity.name) activity.startedMs = esp_timer_get_time() / 1000;
  activity.doing = doing;
  activity.name = name;
  activity.done = done;
  activity.total = total;
  ++activity.serial;
}

Activity webActivity() {
  std::lock_guard<std::mutex> g(activityLock);
  return activity;
}

void webLeft() {
  std::lock_guard<std::mutex> g(activityLock);
  activity.leave = false;
}

static std::string query(httpd_req_t * r, const char * key) {
  size_t n = httpd_req_get_url_query_len(r);
  if (!n) return "";
  std::string q(n + 1, 0), v(n + 1, 0);
  if (httpd_req_get_url_query_str(r, &q[0], n + 1) != ESP_OK) return "";
  if (httpd_query_key_value(q.c_str(), key, &v[0], n + 1) != ESP_OK) return "";
  return urlDecode(v.c_str());
}

// The whole body of a request, whose length was checked. Not a std::string: a `new` that fails restarts the board
struct Body {
  char * data = nullptr;
  size_t size = 0;
  Body() {}
  ~Body() { free(data); }
  Body(Body const &) = delete;
  Body & operator=(Body const &) = delete;
  std::string text() const { return std::string(data, size); }
};

static esp_err_t json(httpd_req_t * r, std::string const & body, const char * status = "200 OK") {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, body.data(), body.size());
}

static esp_err_t error(httpd_req_t * r, const char * status, const char * code) {
  return json(r, std::string("{\"error\":\"") + code + "\"}", status);
}

// Without PSRAM a `new` that fails restarts the board (there are no C++ exceptions): a request waits here for memory
// for a moment (a TLS connection takes nearly all of it), and is refused if there is none
static bool waitForMemory() {
  const size_t FREE = 8192, BLOCK = 3072;
  for (int i = 0;
       heap_caps_get_free_size(MALLOC_CAP_8BIT) < FREE || heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < BLOCK;
       ++i) {
    if (i == 20) {
      LOG("web: no memory for a request, %u bytes free", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
      return false;
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  return true;
}

static esp_err_t noMemory(httpd_req_t * r) { return error(r, "503 Service Unavailable", "memory"); }

// Reads it. False if it was not: `e` is what the handler returns then (the connection was lost, or there is no memory
// for it, already answered)
static bool readBody(httpd_req_t * r, Body & body, esp_err_t & e) {
  const size_t LEFT = 6144;  // for the answer, and for what is done with it
  body.data = roomFor(r->content_len, LEFT) ? (char *)malloc(r->content_len + 1) : nullptr;
  if (!body.data) {
    LOG("web: no memory for the %u bytes of a request", (unsigned)r->content_len);
    e = noMemory(r);
    return false;
  }
  for (int timeouts = 0; body.size < r->content_len;) {
    int n = httpd_req_recv(r, body.data + body.size, r->content_len - body.size);
    if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
    if (n <= 0) {
      e = ESP_FAIL;
      return false;
    }
    body.size += n;
  }
  return true;
}

// How long a request waits for the end of a connection of the search (TlsMemory): each takes about 6 s
static constexpr int TURN_MS = 15000;

// Its turn of the memory (`alone`, taken before the card: a search waits for it with the card free) for a request that
// needs a good piece of it. False if there is none: 503
static bool memoryTurn(TlsMemory const & alone) {
  if (!alone.ok) return false;
  if (roomIsShort()) httpsDrop();
  return waitForMemory();
}

// A JSON answer sent in pieces while it is written: a long list is never whole in memory (without PSRAM it did not
// always fit, and a `new` that fails restarts the board)
class Pieces {
public:
  explicit Pieces(httpd_req_t * r) : r(r) {
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  }
  void add(std::string const & s) {
    text += s;
    if (text.size() >= 1024) send();
  }
  esp_err_t end() {
    send();
    return ok ? httpd_resp_send_chunk(r, nullptr, 0) : ESP_FAIL;
  }

private:
  void send() {
    ok = ok && (text.empty() || httpd_resp_send_chunk(r, text.data(), text.size()) == ESP_OK);
    text.clear();
  }
  httpd_req_t * r;
  std::string text;
  bool ok = true;
};

static std::string baseName(std::string const & p) { return p.substr(p.rfind('/') + 1); }

static bool exists(std::string const & p) {
  struct stat st;
  return stat(p.c_str(), &st) == 0;
}

// Files that come in pieces, each in its own request (at= and total=), so that the card and the web server are free
// between them. With the card locked.
struct Partial {
  std::string part;                 // the file written
  uint32_t at, total, crc, stored;  // the CRC32 of what came, and of what the card gives back
  int64_t lastMs;
};
static std::vector<Partial> partials;
static constexpr int PARTIAL_WAIT_MS = 20000;  // without another piece: the page was closed

static void forgetPartial(std::string const & part) {
  for (size_t i = partials.size(); i-- > 0;)
    if (partials[i].part == part) partials.erase(partials.begin() + i);
}

static void dropPartials(int waitMs = PARTIAL_WAIT_MS) {
  int64_t now = esp_timer_get_time() / 1000;
  for (size_t i = partials.size(); i-- > 0;) {
    if (now - partials[i].lastMs < waitMs) continue;
    std::string part = partials[i].part;
    LOG("web: %s not finished, %u of %u bytes", part.c_str(), (unsigned)partials[i].at, (unsigned)partials[i].total);
    partials.erase(partials.begin() + i);
    remove(part.c_str());
    if (part.compare(0, sizeof(FIRMWARES_DIR), FIRMWARES_DIR "/") == 0) removeEmptyParents(part);
    std::string name = baseName(part);
    event(N_REJECTED, name.substr(0, name.rfind(UPLOAD_SUFFIX)));
    working(N_COUNT, "", 0, 0);
  }
}

// Size of the file a request brings, whole or a piece of it
static uint32_t fileSize(httpd_req_t * r) {
  std::string total = query(r, "total");
  return total.empty() ? r->content_len : strtoul(total.c_str(), nullptr, 10);
}

// Images received whose fingerprint is not known yet: read by whoever has the screen (webFingerprints), in small
// steps, so that no request waits for it
static std::vector<std::pair<std::string, std::string>> unread;  // emulator, path; with activityLock

void webFingerprint(std::string const & emulator, std::string const & path) {
  std::lock_guard<std::mutex> g(activityLock);
  unread.push_back({ emulator, path });
}

static std::vector<Emulator> reading;  // the one being read, alone in it
static std::unique_ptr<FingerprintWorker> worker;

bool webFingerprints() {
  if (reading.empty()) {
    std::pair<std::string, std::string> next;
    {
      std::lock_guard<std::mutex> g(activityLock);
      if (unread.empty()) return false;
      next = unread.front();
      unread.erase(unread.begin());
    }
    uint8_t known[32];
    cardLock();
    bool read = cachedDigest(next.second, known);  // the menu did, meanwhile
    cardUnlock();
    if (read) return true;
    reading = fingerprintList(next.first, next.second);
    worker.reset(new FingerprintWorker);
  }
  std::lock_guard<std::recursive_mutex> g(card);
  worker->step(reading, nullptr, 32768);
  if (!worker->idle(reading)) return true;
  worker.reset();
  reading.clear();
  return true;
}

void webCardCheck() { cardCheck(); }
uint64_t webCardFree() { return sdSpace().free; }
void webCardSpace() {
  if (!card.try_lock()) return;  // in use: next time
  sdSpace();
  dropPartials();
  logFlush();  // what was logged while the card was in use
  card.unlock();
}
void webEvent(NStr what, std::string const & name) { event(what, name); }
void webWorking(NStr doing, std::string const & name, uint32_t done, uint32_t total) {
  working(doing, name, done, total);
}

// A file of the card as the next pieces of the answer; with the card locked
static esp_err_t sendPieces(httpd_req_t * r, CardFile & f, char * buffer, uint32_t at = 0, uint32_t end = ~0u) {
  long n = 0;
  for (; at < end && (n = f.readSome(at, buffer, std::min<uint32_t>(CHUNK, end - at))) > 0; at += n)
    if (httpd_resp_send_chunk(r, buffer, n) != ESP_OK) return ESP_FAIL;
  return n >= 0 ? ESP_OK : ESP_FAIL;
}

// The part of a file a request asks for: at= and len=, or the whole of it
static void partOf(httpd_req_t * r, uint32_t size, uint32_t & from, uint32_t & end) {
  std::string len = query(r, "len");
  from = std::min<uint32_t>(size, strtoul(query(r, "at").c_str(), nullptr, 10));
  end = len.empty() ? size : from + std::min<uint32_t>(size - from, strtoul(len.c_str(), nullptr, 10));
}

static esp_err_t page(httpd_req_t * r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  return httpd_resp_send(r, PAGE_START, PAGE_END - PAGE_START);
}

static esp_err_t info(httpd_req_t * r) {
  cardLock();
  cardCheck();
  SdSpace space = sdSpace();
  cardUnlock();
  // the network: joined (its name and signal) or the own one of the board
  wifi_mode_t mode = WIFI_MODE_NULL;
  esp_wifi_get_mode(&mode);
  std::string network;
  wifi_ap_record_t ap;
  if (mode == WIFI_MODE_AP) {
    wifi_config_t c;
    if (esp_wifi_get_config(WIFI_IF_AP, &c) == ESP_OK)
      network = "{\"ap\":true,\"ssid\":" + jsonString((const char *)c.ap.ssid) + "}";
  } else if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
    network = "{\"ap\":false,\"ssid\":" + jsonString((const char *)ap.ssid) + ",\"rssi\":" + decimal(ap.rssi) + "}";
  // what is loaded in the emulator slot
  cardLock();
  std::string loaded = loadedId();
  int shots = 0;
  if (DIR * d = opendir(LOADER_DIR "/screenshots")) {
    while (dirent * e = readdir(d))
      if (e->d_name[0] != '.') ++shots;
    closedir(d);
  }
  cardUnlock();
  std::string s =
      "{\"version\":" + jsonString(esp_ota_get_app_description()->version) + ",\"board\":" + jsonString(runningOn) +
      ",\"psram\":" + decimal(psramKB) + (hostBoard.zxBoard ? ",\"zx\":true" : "") +
      ",\"network\":" + (network.empty() ? std::string("null") : network) + ",\"loaded\":" + jsonString(loaded) +
      ",\"shots\":" + decimal(shots) + ",\"lang\":\"" + LANG_CODE[language] + "\",\"free\":" + decimal(space.free) +
      ",\"total\":" + decimal(space.total) + ",\"emulators\":[";
  for (size_t i = 0; i < emulators().size(); ++i)
    s += std::string(i ? "," : "") + "{\"key\":" + jsonString(emulators()[i].key) +
         ",\"title\":" + jsonString(emulators()[i].title) + (emulators()[i].extra ? ",\"extra\":true}" : "}");
  return json(r, s + "]}");
}

// Whether a version runs on this board, as the menu says it (Problem, catalog.h); -1 while its image has not been
// looked at (the menu does): it is not opened here
static int fitHere(Version const & v) {
  if (v.compat < 0) return -1;
  Problem p = problem(v);
  return p == PROBLEM_NONE && v.features < 0 ? -1 : p;
}

// What the menu knows of an image: its version (from the fingerprint database when it is there),
// kind, fingerprint, where it is published, the version an update file updates, loaded, PSRAM
static std::string described(Version const * v, std::string const & loaded, std::vector<std::string> const & flashed) {
  if (!v) return "";
  std::string shown = v->shown();
  bool psram = v->features > 0 && (v->features & FEATURE_NEEDS_PSRAM) && psramKB == 0;
  return ",\"v\":" + jsonString(shown) + ",\"stage\":" + decimal(v->stage) + ",\"check\":" + decimal(v->check) +
         ",\"origin\":" + decimal(v->origin) + (v->date ? ",\"date\":" + decimal(v->date) : std::string()) +
         (v->app() ? std::string(",\"upg\":true") : std::string()) +
         (v->id == loaded                                                     ? ",\"loaded\":true"
          : std::find(flashed.begin(), flashed.end(), v->id) != flashed.end() ? ",\"flashed\":true"
                                                                              : "") +
         (psram ? ",\"psram\":true" : "") + ",\"fit\":" + decimal(fitHere(*v));
}

static esp_err_t list(httpd_req_t * r) {
  std::string emu = query(r, "emu");
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  cardLock();
  cardCheck();
  bool cut;
  std::vector<FileInfo> files = listFirmwares(emu, cut);
  std::string loaded = loadedId();
  std::vector<std::string> flashed = flashedIds();
  cardUnlock();
  if (files.empty()) return json(r, "[]");
  // What the menu knows of them, with the fingerprints it cached: of that emulator alone (the whole card took 3.5 s
  // for each list of the page). Without PSRAM a few files at a time: those of ESPectrum at once did not fit, and a
  // `new` that fails restarts the board
  const size_t together = heap_caps_get_total_size(MALLOC_CAP_SPIRAM) ? files.size() : 12;
  std::vector<Emulator> catalog;
  auto look = [&](size_t from) {
    catalog.clear();
    std::vector<ScanFile> some;
    for (size_t i = from; i < files.size() && i < from + together; ++i)
      some.push_back({ FIRMWARES_DIR "/" + files[i].path, files[i].size, (uint32_t)files[i].time });
    cardLock();
    catalog.push_back(scanFiles(emu, some));
    loadFingerprints(catalog);
    cardUnlock();
  };
  auto find = [&](std::string const & rel, std::string const & entry) -> Version const * {
    std::string path = FIRMWARES_DIR "/" + rel;
    for (auto const & e : catalog)
      for (auto const & v : e.versions)
        if (v.path == path && v.entry == entry) return &v;
    return nullptr;
  };
  Pieces s(r);
  s.add("[");
  for (size_t i = 0; i < files.size(); ++i) {
    if (i % together == 0) {
      // cut short, and the page says that it could not be read
      if (!waitForMemory()) return ESP_FAIL;
      look(i);
    }
    s.add(std::string(i ? "," : "") + "{\"path\":" + jsonString(files[i].path) + ",\"size\":" + decimal(files[i].size) +
          ",\"time\":" + decimal(files[i].time) + described(find(files[i].path, ""), loaded, flashed));
    // the entries of a zip, as a subtree
    std::string const & p = files[i].path;
    ZipDir zip;
    ZipEntry z;
    // the card is not held, nor the zip open, while they are sent
    auto next = [&](bool first) {
      std::lock_guard<std::recursive_mutex> g(card);
      bool there = (first ? zip.open(FIRMWARES_DIR "/" + p) : zip.resume()) && zip.next(z);
      zip.pause();
      return there;
    };
    if (endsWithNoCase(p, ".zip")) {
      bool any = next(true);
      if (any || zip.whole()) {
        s.add(",\"entries\":[");
        for (bool first = true; any; any = next(false)) {
          if (zipJunk(z.name)) continue;
          s.add(std::string(first ? "" : ",") + "{\"name\":" + jsonString(z.name) + ",\"size\":" + decimal(z.size) +
                ",\"ok\":" + (zipSupported(z) ? "true" : "false") + described(find(p, z.name), loaded, flashed) + "}");
          first = false;
        }
        s.add("]");
      }
    }
    s.add("}");
  }
  if (cut) s.add(files.empty() ? "{\"cut\":true}" : ",{\"cut\":true}");  // more than fit in memory: the page says so
  s.add("]");
  return s.end();
}

// Goes on with the CRC32 of a file on the card, read back from a place to its end; mounted again if the card stops
// answering. False too when it does not end at `end`. The buffer (of CHUNK bytes) is the one of who asks: a second one
// did not fit with little memory, and that was told as an error of the card
static bool cardCrc(char * buffer, std::string const & path, uint32_t from, uint32_t end, uint32_t & crc) {
  const uint32_t before = crc;
  for (int attempt = 0; attempt < 3; ++attempt) {
    {
      CardFile f(path);
      crc = before;
      uint32_t done = from;
      long n;
      while ((n = f.readSome(done, buffer, CHUNK)) > 0) {
        crc = crc32Update(crc, buffer, n);
        done += n;
      }
      if (n == 0) return done == end;
    }  // closed before the card is mounted again
    remount("read back");
  }
  return false;
}

static std::string hex(uint32_t v) {
  char t[9];
  snprintf(t, sizeof(t), "%08x", (unsigned)v);
  return t;
}

// Writes the body of the request to a file. ESP_OK when complete; otherwise the answer was sent or
// the connection is to be closed, and the file is removed. Each piece is read back when it is written: with the
// whole file at the end, the last request took seconds, and the server attends one at a time.
static esp_err_t receive(httpd_req_t * r, std::string const & part, std::string const & name,
                         NStr doing = N_RECEIVING) {
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) {
    noMemory(r);
    return ESP_ERR_INVALID_STATE;
  }
  // chunked, or without its length, it is not known what comes: taken as nothing, it left an empty file, over the one
  // there was. An empty file says that it is empty
  if (!httpd_req_get_hdr_value_len(r, "Content-Length")) {
    error(r, "411 Length Required", "net");
    return ESP_ERR_INVALID_STATE;
  }
  const uint32_t total = fileSize(r), first = strtoul(query(r, "at").c_str(), nullptr, 10);
  uint32_t received = 0, stored = 0;  // CRC32 of what came over the network, and of what is on the card
  bool follows = first == 0;
  for (auto const & p : partials)
    if (first && p.part == part && p.at == first && p.total == total) {
      follows = true;
      received = p.crc;
      stored = p.stored;
    }
  forgetPartial(part);  // again below, when this piece is on the card
  if (!follows || first > total || r->content_len > total - first) {
    remove(part.c_str());
    working(N_COUNT, "", 0, 0);
    error(r, "400 Bad Request", "net");
    return ESP_ERR_INVALID_STATE;
  }
  if (first == 0 && !sdFits((uint64_t)total + STORE_MARGIN)) {
    error(r, "507 Insufficient Storage", "space");
    return ESP_ERR_INVALID_STATE;
  }
  int f = ::open(part.c_str(), first ? O_WRONLY : O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (f >= 0 && first && lseek(f, first, SEEK_SET) != (off_t)first) {
    ::close(f);
    f = -1;
  }
  if (f < 0) {
    remove(part.c_str());
    working(N_COUNT, "", 0, 0);
    error(r, "500 Internal Server Error", "write");
    return ESP_ERR_INVALID_STATE;
  }
  if (first == 0) LOG("web: receiving %s, %u bytes", name.c_str(), (unsigned)total);
  size_t left = r->content_len;
  int timeouts = 0, writeRetries = 0;
  bool ok = true;
  working(doing, name, first, total);
  while (left > 0) {
    // whole pieces: what comes from the network at a time is not a whole number of sectors, and the card would
    // read and write each one several times
    size_t want = std::min<size_t>(left, CHUNK), n = 0;
    while (n < want) {
      int got = httpd_req_recv(r, buffer + n, want - n);
      if (got == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
      if (got <= 0) break;
      timeouts = 0;
      n += got;
    }
    if (n < want) {
      ok = false;
      break;
    }
    errno = 0;
    const ssize_t wrote = ::write(f, buffer, n);
    if (wrote != (ssize_t)n && (errno == ENOSPC || (wrote >= 0 && !errno))) {
      LOG("web: the card is full");  // it does answer: not mounted again, which would cut what goes over FTP
      ok = false;
      break;
    }
    if (wrote != (ssize_t)n) {
      // the card stopped answering: mounted again, and the piece written again at its place
      long at = first + r->content_len - left;
      ::close(f);
      f = -1;
      LOG("web: write error at %ld", at);
      if (++writeRetries > 3 || !remount("write error") || (f = ::open(part.c_str(), O_WRONLY)) < 0 ||
          lseek(f, at, SEEK_SET) != (off_t)at || ::write(f, buffer, n) != (ssize_t)n) {
        if (f >= 0) ::close(f);
        f = -1;
        ok = false;
        break;
      }
    }
    received = crc32Update(received, buffer, n);
    left -= n;
    working(doing, name, first + r->content_len - left, total);
  }
  if (f >= 0) ok = ::close(f) == 0 && ok;
  const uint32_t end = first + r->content_len;
  if (ok && end == total) working(N_CHECKING, name, 0, 0);  // whole in one request, it takes a moment
  bool same = ok && cardCrc(buffer, part, first, end, stored) && stored == received;
  if (same && end < total) {  // more to come: the screen goes on with it
    partials.push_back({ part, end, total, received, stored, esp_timer_get_time() / 1000 });
    json(r, "{}");
    return ESP_ERR_INVALID_STATE;  // answered
  }
  if (!ok) working(N_COUNT, name, 0, 0);
  if (ok) {
    // the CRC32 the page computed, what arrived, and what the card holds now must be the same
    std::string want = query(r, "crc");
    const char * bad = nullptr;
    if (!same)
      bad = "crc_card";
    else if (!want.empty() && strtoul(want.c_str(), nullptr, 16) != received)
      bad = "crc_net";
    LOG("web: %s CRC32 page %s, received %s, on the card %s", name.c_str(), want.empty() ? "-" : want.c_str(),
        hex(received).c_str(), hex(stored).c_str());
    if (!bad) return ESP_OK;  // the caller says when it is done (working N_COUNT)
    working(N_COUNT, "", 0, 0);
    remove(part.c_str());
    event(N_REJECTED, name);
    json(r,
         std::string("{\"error\":\"") + bad + "\",\"received\":\"" + hex(received) + "\",\"card\":\"" + hex(stored) +
             "\"}",
         "422 Unprocessable Entity");
    return ESP_ERR_INVALID_STATE;
  }
  remove(part.c_str());
  event(N_REJECTED, name);
  LOG("web: %s not received", name.c_str());
  if (left > 0) return ESP_FAIL;  // closes the connection
  error(r, "500 Internal Server Error", "write");
  return ESP_ERR_INVALID_STATE;  // answered
}

static esp_err_t upload(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, true), name = baseName(rel);
  if (path.empty()) return error(r, "400 Bad Request", "path");
  bool replace = query(r, "replace") == "1";
  long mtime = atol(query(r, "mtime").c_str());
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (exists(path) && !replace) return error(r, "409 Conflict", "exists");
  std::string part = path + UPLOAD_SUFFIX;
  if (!makeParents(path)) return error(r, "500 Internal Server Error", "write");
  esp_err_t e = receive(r, part, name);
  if (e != ESP_OK) {
    removeEmptyParents(path);
    return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
  }
  Content c = checkContent(part, name);
  if (c != CONTENT_OK) {
    working(N_COUNT, "", 0, 0);
    remove(part.c_str());
    removeEmptyParents(path);
    event(N_REJECTED, name);
    LOG("web: %s rejected, content %d", rel.c_str(), (int)c);
    return error(r, "422 Unprocessable Entity", c == CONTENT_NO_BIN_IN_ZIP ? "zip" : "content");
  }
  // the loader notices replaced files by size and date: the date of the original file is kept
  if (mtime > 0) {
    struct utimbuf t = { mtime, mtime };
    utime(part.c_str(), &t);
  }
  if (!replaceFile(part, path)) {
    working(N_COUNT, "", 0, 0);
    return error(r, "500 Internal Server Error", "write");
  }
  event(N_RECEIVED, name);
  LOG("web: %s received", rel.c_str());
  // its fingerprint next, so the page and the menu know what it is (zips: the menu does it)
  if (endsWithNoCase(name, ".bin") || endsWithNoCase(name, ".upg")) webFingerprint(rel.substr(0, rel.find('/')), path);
  working(N_COUNT, "", 0, 0);
  return json(r, "{}");
}

static void restartSoon() {
  std::lock_guard<std::mutex> g(activityLock);
  activity.restart = true;
  ++activity.serial;
}

// loader-<v>.bin, checked whole before anything is replaced
// the answer to a loader image received (installSystem), and what follows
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

static esp_err_t updateApp(httpd_req_t * r) {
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

// Deletes (newName empty) or renames an entry of a zip, through a new copy of the zip
static esp_err_t rewriteZip(httpd_req_t * r, std::string const & path, std::string const & entry,
                            std::string const & newName) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return error(r, "404 Not Found", "missing");
  if (!sdFits((uint64_t)st.st_size + STORE_MARGIN)) return error(r, "507 Insufficient Storage", "space");
  std::string tmp = path + UPLOAD_SUFFIX, name = baseName(path);
  LOG("web: %s %s in %s%s%s", newName.empty() ? "deleting" : "renaming", entry.c_str(), path.c_str(),
      newName.empty() ? "" : " to ", newName.c_str());
  working(N_REWRITING, name, 0, 100);
  bool ok = zipRewrite(path, entry, newName, tmp, [&](int pc) { working(N_REWRITING, name, pc, 100); });
  working(N_COUNT, "", 0, 0);
  if (!ok) {
    remove(tmp.c_str());
    return error(r, "422 Unprocessable Entity", "zipedit");
  }
  ZipDir left;
  ZipEntry any;
  bool empty = left.open(tmp) && !left.next(any) && left.whole();
  left.pause();
  if (empty) {  // nothing left in it
    remove(path.c_str());
    remove(tmp.c_str());
    removeEmptyParents(path);
  } else if (!replaceFile(tmp, path))
    return error(r, "500 Internal Server Error", "write");
  event(newName.empty() ? N_DELETED : N_RENAMED, baseName(newName.empty() ? entry : newName));
  return json(r, "{}");
}

static esp_err_t erase(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, false), entry = query(r, "entry");
  if (path.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (!entry.empty()) return rewriteZip(r, path, entry, "");
  if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
  removeEmptyParents(path);
  event(N_DELETED, baseName(rel));
  LOG("web: %s deleted", rel.c_str());
  return json(r, "{}");
}

// The new name comes in the body: with both names in the address, long ones would not fit in it
static constexpr size_t MAX_TO = 1400;  // 4 folders and a file

static esp_err_t move(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, false);
  std::string entry = query(r, "entry");
  if (r->content_len > MAX_TO) return error(r, "400 Bad Request", "path");
  Body name;
  esp_err_t e;
  if (!readBody(r, name, e)) return e;
  std::string to = name.text();
  std::string target = firmwarePath(to, false);
  if (!entry.empty()) {  // to: the new name inside the zip
    if (path.empty() || !zipEntryName(to)) return error(r, "400 Bad Request", "path");
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    return rewriteZip(r, path, entry, to);
  }
  if (path.empty() || target.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (!exists(path)) return error(r, "404 Not Found", "missing");
  if (exists(target)) return error(r, "409 Conflict", "exists");
  if (sdInside(target, path)) return error(r, "400 Bad Request", "path");  // a folder into itself
  if (!makeParents(target) || rename(path.c_str(), target.c_str()) != 0) {
    removeEmptyParents(target);
    return error(r, "500 Internal Server Error", "write");
  }
  removeEmptyParents(path);
  event(N_RENAMED, baseName(to));
  LOG("web: %s renamed to %s", rel.c_str(), to.c_str());
  return json(r, "{}");
}

// A file, or the data of an entry of a zip as it is stored: decompressing needs about 44 KB in one
// piece, more than this app has, so the page decompresses it (headers X-Zip-Method, X-Zip-Size,
// X-Zip-Crc) and checks its CRC32.
static esp_err_t download(httpd_req_t * r) {
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) return noMemory(r);
  std::string rel = query(r, "path"), path = firmwarePath(rel, false), entry = query(r, "entry");
  if (path.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  uint32_t start = 0, length = 0, sent = 0, end = 0;
  char method[8], size[16], crc[16];
  if (!entry.empty()) {
    ZipData d;
    if (!zipData(path, entry, d)) return error(r, "404 Not Found", "missing");
    start = d.start;
    length = d.compressed;
    snprintf(method, sizeof(method), "%u", (unsigned)d.method);
    snprintf(size, sizeof(size), "%u", (unsigned)d.size);
    snprintf(crc, sizeof(crc), "%08x", (unsigned)d.crc);
    httpd_resp_set_hdr(r, "X-Zip-Method", method);
    httpd_resp_set_hdr(r, "X-Zip-Size", size);
    httpd_resp_set_hdr(r, "X-Zip-Crc", crc);
    end = length;
  } else {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return error(r, "404 Not Found", "missing");
    length = st.st_size;
    partOf(r, length, sent, end);
  }
  CardFile f(path);
  if (!f.isOpen()) return error(r, "404 Not Found", "missing");
  std::string name = baseName(entry.empty() ? rel : entry), disposition = "attachment; filename=\"";
  for (char c : name) disposition += c == '"' ? '_' : c;
  disposition += "\"";
  httpd_resp_set_type(r, "application/octet-stream");
  httpd_resp_set_hdr(r, "Content-Disposition", disposition.c_str());
  if (!sent)
    LOG("web: sending %s%s%s, %u bytes, %u bytes free", rel.c_str(), entry.empty() ? "" : " : ", entry.c_str(),
        (unsigned)length, (unsigned)esp_get_free_heap_size());
  esp_err_t e = ESP_OK;
  uint32_t shown = sent;
  int retries = 0;
  while (e == ESP_OK && sent < end) {
    uint32_t n = std::min<uint32_t>(CHUNK, end - sent);
    if (!f.read(start + sent, buffer, n)) {
      // the card stopped answering: mounted again, and the file read again from where it was
      LOG("web: read error at %u", (unsigned)sent);
      f.close();
      if (++retries > 3 || !remount("read error") || !f.open(path)) {
        e = ESP_FAIL;
        break;
      }
      continue;
    }
    e = httpd_resp_send_chunk(r, buffer, n);
    if (e != ESP_OK) {
      LOG("web: send error 0x%x at %u, %u bytes free", (unsigned)e, (unsigned)sent, (unsigned)esp_get_free_heap_size());
      break;
    }
    sent += n;
    if (sent - shown >= 65536 || sent == length) {
      working(N_SENDING, name, sent, length);
      shown = sent;
    }
  }
  f.close();
  working(N_COUNT, "", 0, 0);
  if (e != ESP_OK) return ESP_FAIL;
  if (end < length) return httpd_resp_send_chunk(r, nullptr, 0);  // the page asks for the rest
  LOG("web: %s sent, lowest free memory %u bytes", name.c_str(),
      (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
  event(N_SENT, name);
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// POST: the log files are deleted (a new one starts with the next message)
static esp_err_t clearLog(httpd_req_t * r) {
  {
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    remove(SD_ROOT "/loader.old.log");
    remove(SD_ROOT "/loader.log");
  }
  LOG("web: log cleared");
  return json(r, "{}");
}

static esp_err_t sendLog(httpd_req_t * r) {
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  for (const char * name : { SD_ROOT "/loader.old.log", SD_ROOT "/loader.log" }) {
    CardFile f(name);
    if (f.isOpen() && sendPieces(r, f, buffer) != ESP_OK) return ESP_FAIL;
  }
  return httpd_resp_send_chunk(r, nullptr, 0);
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
static esp_err_t githubTest(httpd_req_t * r) {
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

static esp_err_t versionsScan(httpd_req_t * r) {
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

static esp_err_t versionsGet(httpd_req_t * r) {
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
  GetResult got = updatesGet(
      index, [&](uint32_t done, uint32_t total) { working(N_DOWNLOADING, name, done, total); }, err,
      [&](NStr s) { working(s, name, 0, 0); }, &missing);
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

// The whole card, for the explorer of the page (files.h, sdPath): GET op=list&dir=D, op=get&path=P;
// POST op=upload&path=P&mtime=T&crc=C[&replace=1] (body: the file), op=mkdir&path=P,
// op=delete&path=P (a folder with everything inside), op=rename&path=P (the new path in the body). Nothing inside /.loader
// is changed here.
// loader.ini written, renamed or deleted from the explorer or by FTP: the menu reads it again, and what is saved
// before does not undo it
void webCardChanged(std::string const & path) {
  if (strcasecmp(path.c_str(), SD_ROOT "/loader.ini") != 0) return;
  iniReplaced();
  std::lock_guard<std::mutex> g(activityLock);
  ++activity.settings;
}

static esp_err_t sdFiles(httpd_req_t * r) {
  std::string op = query(r, "op");
  bool post = r->method == HTTP_POST;
  if (!post && op == "list") {
    std::string dir = sdPath(query(r, "dir"), false);
    if (dir.empty()) return error(r, "400 Bad Request", "path");
    // entry by entry as the card gives them, in no order: the page sorts them. A folder with thousands of files
    // did not fit in memory as a list
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    SdDir folder;
    if (!folder.open(dir)) return error(r, "404 Not Found", "missing");
    Pieces s(r);
    s.add("[");
    SdEntry e;
    for (bool first = true; folder.next(e); first = false)
      s.add(std::string(first ? "" : ",") + "{\"name\":" + jsonString(e.name) + (e.dir ? ",\"dir\":true" : "") +
            ",\"size\":" + decimal(e.size) + ",\"time\":" + decimal(e.time) + "}");
    s.add("]");
    return s.end();
  }
  std::string rel = query(r, "path"), path = sdPath(rel, post);
  if (path.empty())
    return error(r, "400 Bad Request", post && strncasecmp(rel.c_str(), ".loader", 7) == 0 ? "readonly" : "path");
  if (!post && op == "get") {
    Piece piece;
    if (!piece.data) return noMemory(r);
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    CardFile f(path);
    if (!f.isOpen()) return error(r, "404 Not Found", "missing");
    std::string name = baseName(rel), disposition = "attachment; filename=\"";
    for (char c : name) disposition += c == '"' ? '_' : c;
    disposition += "\"";
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Content-Disposition", disposition.c_str());
    uint32_t size = f.size(), from, end;
    partOf(r, size, from, end);
    if (sendPieces(r, f, piece.data, from, end) != ESP_OK) return ESP_FAIL;
    f.close();
    if (end == size) event(N_SENT, name);
    return httpd_resp_send_chunk(r, nullptr, 0);
  }
  if (!post) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string name = baseName(rel);
  if (op == "upload") {
    if (exists(path) && query(r, "replace") != "1") return error(r, "409 Conflict", "exists");
    if (!sdMakeParents(path)) return error(r, "500 Internal Server Error", "write");
    std::string part = path + UPLOAD_SUFFIX;
    noteUpload(part);
    esp_err_t e = receive(r, part, name);
    if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
    working(N_COUNT, "", 0, 0);
    long mtime = atol(query(r, "mtime").c_str());
    if (mtime > 0) {
      struct utimbuf t = { mtime, mtime };
      utime(part.c_str(), &t);
    }
    if (!replaceFile(part, path)) return error(r, "500 Internal Server Error", "write");
    event(N_RECEIVED, name, false);
    webCardChanged(path);
    LOG("web: card %s received", rel.c_str());
    return json(r, "{}");
  }
  if (op == "mkdir") {
    if (exists(path)) return error(r, "409 Conflict", "exists");
    if (!sdMakeParents(path) || mkdir(path.c_str(), 0777) != 0) return error(r, "500 Internal Server Error", "write");
    LOG("web: card folder %s made", rel.c_str());
    return json(r, "{}");
  }
  if (op == "delete") {
    if (!exists(path)) return error(r, "404 Not Found", "missing");
    bool ok = sdRemove(path);
    LOG("web: card %s deleted%s", rel.c_str(), ok ? "" : " in part");
    if (!ok) return error(r, "500 Internal Server Error", "write");
    event(N_DELETED, name, false);
    webCardChanged(path);
    return json(r, "{}");
  }
  if (op == "rename") {
    if (r->content_len > MAX_TO) return error(r, "400 Bad Request", "path");
    Body name;
    esp_err_t e;
    if (!readBody(r, name, e)) return e;
    std::string toRel = name.text();
    std::string to = sdPath(toRel, true);
    if (to.empty())
      return error(r, "400 Bad Request", strncasecmp(toRel.c_str(), ".loader", 7) == 0 ? "readonly" : "path");
    if (!exists(path)) return error(r, "404 Not Found", "missing");
    if (exists(to)) return error(r, "409 Conflict", "exists");
    if (sdInside(to, path)) return error(r, "400 Bad Request", "path");  // into itself
    if (!sdMakeParents(to) || rename(path.c_str(), to.c_str()) != 0)
      return error(r, "500 Internal Server Error", "write");
    LOG("web: card %s renamed to %s", rel.c_str(), toRel.c_str());
    event(N_RENAMED, baseName(toRel), false);
    webCardChanged(path);
    webCardChanged(to);
    return json(r, "{}");
  }
  return error(r, "400 Bad Request", "path");
}

// A version of the card to flash: the menu does it at its next start (BOOT_REQUEST), then starts it
// (then=boot) or comes back to the WiFi mode (then=flash), in the slot chosen (slot=<n>), if any. Answers with its id and version, and the
// board restarts.
static esp_err_t bootRequest(httpd_req_t * r) {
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
static esp_err_t slotsApi(httpd_req_t * r) {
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
static esp_err_t database(httpd_req_t * r) {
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
static esp_err_t knownImages(httpd_req_t * r) {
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

// The last fault of the loader (faultlog.h): GET says it, or null; POST op=clear deletes it
static esp_err_t lastFault(httpd_req_t * r) {
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_POST && query(r, "op") == "clear") {
    remove(FAULT_FILE);
    LOG("web: the last fault deleted");
  }
  FaultInfo f;
  if (!faultLoad(f)) return json(r, "{\"fault\":null}");
  return json(r, "{\"fault\":{\"version\":" + jsonString(f.version) + ",\"elf\":" + jsonString(f.elf) +
                     ",\"where\":" + jsonString(f.where) + ",\"reason\":" + decimal(f.reason) +
                     ",\"trace\":" + jsonString(f.trace) + ",\"count\":" + decimal(f.count) + "}}");
}

// Screenshots (Print Screen): the list, one of them, or deleting one
#define SHOTS LOADER_DIR "/screenshots"
static bool shotName(std::string const & n) {
  return !n.empty() && n.size() < 40 && n[0] != '.' && n.find('/') == std::string::npos &&
         n.find('\\') == std::string::npos;
}

static esp_err_t shots(httpd_req_t * r) {
  std::string name = query(r, "name");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (name.empty()) {
    std::vector<std::string> names;
    if (DIR * d = opendir(SHOTS)) {
      while (dirent * e = readdir(d))
        if (e->d_name[0] != '.') names.push_back(e->d_name);
      closedir(d);
    }
    std::sort(names.begin(), names.end());
    Pieces s(r);
    s.add("[");
    for (size_t i = 0; i < names.size(); ++i) {
      struct stat st = {};
      if (stat((std::string(SHOTS "/") + names[i]).c_str(), &st) != 0) st = {};  // deleted since it was listed
      s.add(std::string(i ? "," : "") + "{\"name\":" + jsonString(names[i]) + ",\"size\":" + decimal(st.st_size) +
            ",\"time\":" + decimal(st.st_mtime) + "}");
    }
    s.add("]");
    return s.end();
  }
  if (!shotName(name)) return error(r, "400 Bad Request", "path");
  std::string path = std::string(SHOTS "/") + name;
  if (r->method == HTTP_POST) {
    if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
    return json(r, "{}");
  }
  Piece piece;
  if (!piece.data) return noMemory(r);
  CardFile f(path);
  if (!f.isOpen()) return error(r, "404 Not Found", "missing");
  httpd_resp_set_type(r, "image/bmp");
  if (sendPieces(r, f, piece.data) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The settings of the emulators (nvsread.h). Without `from`: where they can be read, as
// [{"id":"flash","loaded":<id>}, {"id":<id>,"prev":<a previous copy too>}...]: the NVS partition in the
// flash (the settings of the version loaded) and the copy saved for each version. With
// from=flash|<id> (and prev=1 for the previous copy of a version): {"settings":[{"s","k","t","v"}...]}.
static std::vector<std::pair<std::string, bool>> savedSettings(bool & noRoom) {
  std::vector<std::pair<std::string, bool>> found;  // version id, has a previous copy
  noRoom = false;
  DIR * emulators = opendir(SETTINGS_DIR);
  if (!emulators) return found;
  while (dirent * e = readdir(emulators)) {
    if (e->d_name[0] == '.' || e->d_type != DT_DIR) continue;
    std::string folder = std::string(SETTINGS_DIR "/") + e->d_name;
    DIR * versions = opendir(folder.c_str());
    if (!versions) continue;
    while (dirent * v = noRoom ? nullptr : readdir(versions)) {
      struct stat st;
      std::string copy = folder + "/" + v->d_name + "/nvs.bin";
      if (v->d_name[0] == '.' || v->d_type != DT_DIR || stat(copy.c_str(), &st) != 0) continue;
      std::pair<std::string, bool> one(std::string(e->d_name) + "/" + v->d_name,
                                       stat((copy + ".prev").c_str(), &st) == 0);
      size_t text = one.first.size();
      noRoom = !addWithRoom(found, std::move(one), ROOM_SERVERS, text);
    }
    closedir(versions);
  }
  closedir(emulators);
  std::sort(found.begin(), found.end());
  return found;
}

static esp_err_t nvsApi(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string from = query(r, "from");
  bool noRoom;
  std::vector<std::pair<std::string, bool>> saved = savedSettings(noRoom);
  if (noRoom) return noMemory(r);
  if (from.empty()) {
    Pieces s(r);
    s.add("[{\"id\":\"flash\",\"loaded\":" + jsonString(loadedId()) +
          ",\"undo\":" + (nvsUndoAvailable() ? "true" : "false") + "}");
    for (auto const & v : saved)
      s.add(",{\"id\":" + jsonString(v.first) + ",\"prev\":" + (v.second ? "true" : "false") + "}");
    s.add("]");
    return s.end();
  }
  std::vector<NvsSetting> settings;
  bool read = false;
  if (from == "flash") {
    const esp_partition_t * p =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    if (!p) return error(r, "404 Not Found", "missing");
    read = nvsSettings([p](uint32_t o, uint8_t * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; },
                       p->size, settings, &noRoom);
  } else {
    // only the copies listed above: the id never becomes a path by itself
    auto known = std::find_if(saved.begin(), saved.end(),
                              [&](std::pair<std::string, bool> const & v) { return v.first == from; });
    if (known == saved.end()) return error(r, "404 Not Found", "missing");
    std::string path =
        std::string(SETTINGS_DIR "/") + known->first + "/nvs.bin" + (query(r, "prev") == "1" ? ".prev" : "");
    FILE * f = fopen(path.c_str(), "rb");
    struct stat st;
    if (!f || stat(path.c_str(), &st) != 0) {
      if (f) fclose(f);
      return error(r, "404 Not Found", "missing");
    }
    read = nvsSettings(
        [f](uint32_t o, uint8_t * d, uint32_t n) { return fseek(f, o, SEEK_SET) == 0 && fread(d, 1, n, f) == n; },
        st.st_size, settings, &noRoom);
    fclose(f);
  }
  if (!read) return noRoom ? noMemory(r) : error(r, "500 Internal Server Error", "read");
  // a saved copy with the changes still pending from the editor, marked
  std::vector<bool> pending(settings.size(), false);
  if (from != "flash" && query(r, "prev") != "1") {
    std::vector<NvsEdit> edits = nvsEditsRead(nvsEditsPath(from), &noRoom);
    if (noRoom || !roomFor(edits.size() * sizeof(NvsSetting), ROOM_SERVERS)) return noMemory(r);
    nvsEditsOverlay(settings, edits, pending);
  }
  // a piece at a time: the whole answer in one text did not always fit without PSRAM
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  bool ok = true;
  auto send = [&](std::string const & s) { ok = ok && httpd_resp_send_chunk(r, s.data(), s.size()) == ESP_OK; };
  send("{\"undo\":" + std::string(from == "flash" && nvsUndoAvailable() ? "true" : "false") + ",\"settings\":[");
  for (size_t i = 0; i < settings.size() && ok; ++i) {
    NvsSetting const & n = settings[i];
    send(std::string(i ? "," : "") + "{\"s\":" + jsonString(n.space) + ",\"k\":" + jsonString(n.key) + ",\"t\":\"" +
         n.type + "\",\"v\":" + jsonString(n.value) + (pending[i] ? ",\"p\":1" : "") + "}");
  }
  send("]}");
  if (!ok) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The figures of the diagnosis panel (stats.h): memory, load of the cores, stacks
static esp_err_t statsApi(httpd_req_t * r) {
  if (query(r, "log") == "1") logMemory("asked from the page");  // with the stack left of every task
  if (query(r, "again") == "1") {
    std::lock_guard<std::mutex> g(activityLock);
    activity.again = true;
  }
  if (query(r, "leave") == "1") {
    std::lock_guard<std::mutex> g(activityLock);
    activity.leave = true;
  }
  return json(r, sysStatsJson(sysStats()));
}

// NVS editor. op=save writes the changes in the body (nvsedit.h, one per line): from=flash into the
// settings of the emulator loaded, now (op=undo puts back the partition as it was before the last
// save); from=<a saved copy> as pending until that version is loaded (op=forget drops one, s and k,
// or all of them)
static esp_err_t nvsEditApi(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string from = query(r, "from"), op = query(r, "op");
  bool flash = from == "flash";
  if (!flash) {
    bool noRoom;
    std::vector<std::pair<std::string, bool>> saved = savedSettings(noRoom);
    if (noRoom) return noMemory(r);
    if (std::none_of(saved.begin(), saved.end(),
                     [&](std::pair<std::string, bool> const & v) { return v.first == from; }))
      return error(r, "404 Not Found", "missing");
  }
  if (op == "undo" && flash) return nvsUndo() ? json(r, "{}") : error(r, "409 Conflict", "nvsundo");
  if (op == "forget" && !flash)
    return nvsEditsForget(nvsEditsPath(from), query(r, "s"), query(r, "k"))
               ? json(r, "{}")
               : error(r, "500 Internal Server Error", "write");
  if (op != "save") return error(r, "400 Bad Request", "op");
  if (r->content_len == 0 || r->content_len > 16384) return error(r, "400 Bad Request", "nvsline");
  std::vector<NvsEdit> edits;
  {
    Body body;
    esp_err_t e;
    if (!readBody(r, body, e)) return e;
    std::string bad;
    if (!nvsEditsParse(body.data, body.size, edits, bad))
      return bad == "memory" ? noMemory(r) : error(r, "400 Bad Request", ("nvs" + bad).c_str());
  }
  bool ok = flash ? nvsWriteEdits(edits) == ESP_OK : nvsEditsAdd(nvsEditsPath(from), edits);
  return ok ? json(r, "{}") : error(r, "500 Internal Server Error", "write");
}

// Whether a file has what a request brought: read again from the card, a piece at a time
static bool sameContent(std::string const & path, Body const & body) {
  FILE * f = fopen(path.c_str(), "rb");
  char piece[256];
  size_t n, at = 0;
  bool same = f != nullptr;
  while (same && (n = fread(piece, 1, sizeof(piece), f)) > 0) {
    same = n <= body.size - at && memcmp(piece, body.data + at, n) == 0;
    at += n;
  }
  if (f) fclose(f);
  return same && at == body.size;
}

// The logo of an emulator (logos.h). GET: the one on the card, or the one built in (header X-Logo:
// card or built-in). POST: the body is a new one for the card; with op=delete, the one on the card is
// deleted and the one built in, if any, is used again. The menu shows it the next time it starts.
static esp_err_t logo(httpd_req_t * r) {
  std::string key = query(r, "emu"), path = logoPath(key);
  struct stat st;
  if (path.empty() || (!findEmulator(key) && stat((std::string(FIRMWARES_DIR "/") + key).c_str(), &st) != 0))
    return error(r, "400 Bad Request", "path");
  std::unique_ptr<TlsMemory> alone;  // the ones of a page are asked for all together, and are read without waiting
  if (r->method != HTTP_GET) {
    alone.reset(new TlsMemory(TURN_MS));
    if (!memoryTurn(*alone)) return noMemory(r);
  }
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_GET) {
    bool noRoom;
    std::string data = readLogo(key, &noRoom);
    if (noRoom) return noMemory(r);
    const char * source = "card";
    Image img;
    if (data.empty()) {
      img = loadImage(key);
      if (!img.data) return error(r, "404 Not Found", "missing");
      source = "built-in";
    } else {
      img.data = (const uint8_t *)data.data();
      img.size = data.size();
    }
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Logo", source);
    return httpd_resp_send(r, (const char *)img.data, img.size);
  }
  if (query(r, "op") == "delete") {
    if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
    LOG("web: logo of %s deleted", key.c_str());
    imagesChanged();
    return json(r, "{}");
  }
  if (r->content_len < 10 || r->content_len > LOGO_MAX_SIZE) return error(r, "400 Bad Request", "logo");
  Body data;
  esp_err_t e;
  if (!readBody(r, data, e)) return e;
  int w, h;
  if (!checkLogo((const uint8_t *)data.data, data.size, w, h)) return error(r, "400 Bad Request", "logo");
  mkdir(LOGOS_DIR, 0777);
  std::string tmp = path + ".tmp";
  FILE * f = fopen(tmp.c_str(), "wb");
  bool ok = f && fwrite(data.data, 1, data.size, f) == data.size;
  if (f) ok = fclose(f) == 0 && ok;
  if (!ok || !replaceFile(tmp, path) || !sameContent(path, data)) {
    remove(tmp.c_str());
    return error(r, "500 Internal Server Error", "write");
  }
  LOG("web: logo of %s saved, %dx%d", key.c_str(), w, h);
  imagesChanged();
  return json(r, "{}");
}

// The custom ROMs of ESPectrum (customrom.h). GET: what each place has. POST, with slot=: op=upload, the
// body is the ROM and path= its name; op=choose, path= is a file of the card; op=delete. ESPectrum gets
// them the next time it starts from the menu.
static esp_err_t roms(httpd_req_t * r) {
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_GET) {
    std::string s = "[";
    for (int i = 0; i < ROM_SLOTS; ++i) {
      CustomRom rom = romChosen((RomSlot)i);
      s += std::string(i ? "," : "") + "{\"slot\":\"" + ROM_SLOT[i].key + "\",\"title\":\"" + ROM_SLOT[i].title +
           "\",\"max\":" + decimal(ROM_SLOT[i].size) + ",\"whole\":" + (ROM_SLOT[i].whole ? "true" : "false") +
           ",\"name\":" + jsonString(rom.name) + ",\"size\":" + decimal(rom.size) +
           ",\"joined\":" + (rom.joined ? "true" : "false") + "}";
    }
    return json(r, s + "]");
  }
  int at = romSlotByKey(query(r, "slot"));
  if (at < 0) return error(r, "400 Bad Request", "path");
  RomSlot slot = (RomSlot)at;
  std::string op = query(r, "op"), rel = query(r, "path"), name = baseName(rel);
  if (op == "delete") {
    if (!romRemove(slot)) return error(r, "500 Internal Server Error", "write");
    LOG("web: custom ROM %s removed", ROM_SLOT[at].title);
    return json(r, "{}");
  }
  auto failed = [r](RomResult result) {
    if (result == ROM_NO_BASIC) return error(r, "422 Unprocessable Entity", "rombasic");
    return error(r, "500 Internal Server Error", "write");
  };
  RomResult result;
  std::string path = sdPath(rel, false);
  if (path.empty() || rel.empty() || name[0] == '.' || (op != "upload" && op != "choose"))
    return error(r, "400 Bad Request", "path");
  if (op == "upload") {
    if (!romSizeFits(slot, fileSize(r))) return error(r, "422 Unprocessable Entity", "romsize");
    esp_err_t e = receive(r, romIncoming(slot), name);
    if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
    working(N_COUNT, "", 0, 0);
    result = romPlace(slot, name);
    if (result != ROM_OK) return failed(result);
    event(N_RECEIVED, name, false);
  } else {
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || S_ISDIR(st.st_mode)) return error(r, "404 Not Found", "missing");
    if (!romSizeFits(slot, st.st_size)) return error(r, "422 Unprocessable Entity", "romsize");
    result = romChoose(slot, path);
    if (result != ROM_OK) return failed(result);
  }
  LOG("web: custom ROM %s: %s", ROM_SLOT[at].title, rel.c_str());
  return json(r, "{}");
}

// The GPIOs the audio input can have here: the one of the board, or those to choose from
static std::string audioPins(Config const & c) {
  std::string s;
  int fixed = audioInputPin(hostBoard.board);
  if (fixed) return decimal(fixed);
  for (int pin : AUDIO_PINS)
    if (pin < 26 || pin > 27 || pin == c.audioIn || !inputPort1Used()) s += (s.empty() ? "" : ",") + decimal(pin);
  return s;
}

// The settings of loader.ini that make sense from the page (not the network: it is in use)
static std::string settingsJson(Config const & c) {
  return std::string("{\"language\":\"") + LANG_CODE[c.lang] + "\",\"theme\":\"" + THEME_KEYS[c.theme] +
         "\",\"menu\":\"" + MENU_KEYS[c.menu] + "\",\"autoboot\":" + decimal(c.autoboot) +
         ",\"screensaver\":" + decimal(c.screensaver) + ",\"verify\":" + (c.verify ? "1" : "0") +
         ",\"video_sync\":" + (c.videoSync ? "1" : "0") + ",\"joystick_sync\":" + (c.joystickSync ? "1" : "0") +
         ",\"reset_button_off\":" + (c.resetButtonOff ? "1" : "0") + ",\"easter_eggs\":" + (c.easterEggs ? "1" : "0") +
         ",\"board_sync\":" + (c.boardSync ? "1" : "0") + ",\"start_msg_off\":" + (c.startMsgOff ? "1" : "0") +
         ",\"audio_in\":" + decimal(audioInputPin(hostBoard.board) ? audioInputPin(hostBoard.board) : c.audioIn) +
         ",\"audio_on\":" + (c.audioOn ? "1" : "0") + ",\"audio_pins\":[" + audioPins(c) + "]" +
         ",\"loader_offer\":" + (c.loaderOffer ? "1" : "0") + ",\"crt\":" + (videoIsCrt() ? "1" : "0") +
         ",\"csync\":" + (c.compositeSync && videoIsCrt() ? "1" : "0") +
         ",\"wifi_start\":" + (c.wifiStart ? "1" : "0") + ",\"wifi_menu\":" + (bigStacksInPsram() ? "1" : "0") +
         ",\"bluetooth\":" + (c.bluetooth ? "1" : "0") + ",\"bluetooth_share\":" + (c.bluetoothShare ? "1" : "0") +
         ",\"log\":" + (c.log ? "1" : "0") + ",\"prereleases\":" + (c.updatePrereleases ? "1" : "0") +
         ",\"update_check\":" + (c.updateCheck ? "1" : "0") + ",\"db_update\":" + (c.dbUpdate ? "1" : "0") +
         ",\"scan_seconds\":" + decimal(c.scanSeconds) + ",\"ftp\":" + (c.ftp ? "1" : "0") +
         ",\"ftp_user\":" + jsonString(c.ftpUser) + ",\"ftp_password\":" + (c.ftpPassword.empty() ? "0" : "1") + "}";
}

// A name or password that can be kept in loader.ini: a parameter that is there, even empty
static bool given(httpd_req_t * r, const char * key, std::string & value) {
  size_t n = httpd_req_get_url_query_len(r);
  std::string q(n + 1, 0);
  char one[4];
  if (!n || httpd_req_get_url_query_str(r, &q[0], n + 1) != ESP_OK) return false;
  esp_err_t e = httpd_query_key_value(q.c_str(), key, one, sizeof(one));
  if (e != ESP_OK && e != ESP_ERR_HTTPD_RESULT_TRUNC) return false;
  value = query(r, key);
  return ftpTextOk(value);
}

static esp_err_t settingsApi(httpd_req_t * r) {
  if (!settings) return error(r, "500 Internal Server Error", "memory");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_POST) {
    Config & c = *settings;
    auto number = [&](const char * key, int & to, int low, int high) {
      std::string v = query(r, key);
      if (!v.empty()) to = std::max(low, std::min(high, atoi(v.c_str())));
    };
    auto flag = [&](const char * key, bool & to) {
      std::string v = query(r, key);
      if (!v.empty()) to = v == "1";
    };
    std::string lang = query(r, "language");
    for (int l = 0; l < LANG_COUNT; ++l)
      if (lang == LANG_CODE[l]) {
        c.lang = (Lang)l;
        language = (Lang)l;
      }
    int t = themeIndex(query(r, "theme"));
    if (t >= 0) c.theme = t;
    int m = menuIndex(query(r, "menu"));
    if (m >= 0) c.menu = m;
    number("autoboot", c.autoboot, 0, 30);
    number("screensaver", c.screensaver, 0, 60);
    number("scan_seconds", c.scanSeconds, 2, 10);
    flag("verify", c.verify);
    flag("video_sync", c.videoSync);
    flag("joystick_sync", c.joystickSync);
    flag("reset_button_off", c.resetButtonOff);
    flag("easter_eggs", c.easterEggs);
    flag("board_sync", c.boardSync);
    flag("start_msg_off", c.startMsgOff);
    if (!c.boardSync) c.startMsgOff = false;  // only with the board told (config.h)
    std::string pin = query(r, "audio_in");
    for (int p : AUDIO_PINS)
      if (!pin.empty() && atoi(pin.c_str()) == p) c.audioIn = p;
    flag("audio_on", c.audioOn);
    flag("loader_offer", c.loaderOffer);
    flag("update_check", c.updateCheck);
    flag("db_update", c.dbUpdate);
    if (videoIsCrt()) flag("csync", c.compositeSync);  // the other modes do not have it: what loader.ini has is kept
    if (bigStacksInPsram()) flag("wifi_start", c.wifiStart);  // the other boards cannot
    flag("bluetooth", c.bluetooth);
    flag("bluetooth_share", c.bluetoothShare);
    flag("log", c.log);
    flag("prereleases", c.updatePrereleases);
    flag("ftp", c.ftp);
    // these two can be left empty: the parameter counts when it is there
    std::string user, password;
    if (given(r, "ftp_user", user)) c.ftpUser = user;
    if (given(r, "ftp_password", password)) {
      c.ftpPassword = password;
      c.keepFtpPassword();
    }
    if (!c.save()) return error(r, "500 Internal Server Error", "write");
    ftpConfigure(FtpSettings(c.ftp, c.ftpUser, c.ftpPassword));
    logToCard(c.log);
    LOG("web: settings saved");
    std::lock_guard<std::mutex> a(activityLock);
    ++activity.settings;
  }
  return json(r, settingsJson(*settings));
}

// What the server sends leaves in whole packets. ESP-IDF sends each header and the ends of each chunk on their own, and
// each of those pieces, of 2 bytes some, takes 1.5 KB until the browser says that it has it: 13 KB for an answer of 1.
// Without PSRAM that left nothing for TLS, nor for the WiFi to hear the browser. The requests go one at a time, so a
// single buffer does, only while one is answered (guarded)
static constexpr size_t SEND_PACKET = 1436;  // of the 1440 of a packet
static char * sendBuffer = nullptr;
static size_t sendsHeld = 0;
static bool gathering = false;

static int sendNow(int fd, const char * data, size_t size) {
  int n = send(fd, data, size, 0);
  return n < 0 ? (errno == EAGAIN || errno == EINTR ? HTTPD_SOCK_ERR_TIMEOUT : HTTPD_SOCK_ERR_FAIL) : n;
}

static bool sendHeld(int fd) {
  size_t done = 0;
  while (done < sendsHeld) {
    int n = sendNow(fd, sendBuffer + done, sendsHeld - done);
    if (n <= 0) break;
    done += n;
  }
  bool all = done == sendsHeld;
  sendsHeld = 0;
  return all;
}

static int sendGathered(httpd_handle_t, int fd, const char * data, size_t size, int) {
  if (!data) return HTTPD_SOCK_ERR_INVALID;
  // at the first piece: a download from GitHub, before its answer, needs all there is
  if (gathering && !sendBuffer) sendBuffer = (char *)heap_caps_malloc(SEND_PACKET, MALLOC_CAP_8BIT);
  if (!gathering || !sendBuffer) return sendNow(fd, data, size);
  if (sendsHeld + size > SEND_PACKET && !sendHeld(fd)) return HTTPD_SOCK_ERR_FAIL;
  if (size >= SEND_PACKET) return sendNow(fd, data, size);
  memcpy(sendBuffer + sendsHeld, data, size);
  sendsHeld += size;
  return size;
}

// Each piece of an answer goes at once, not after the browser acknowledges the one before
static esp_err_t connected(httpd_handle_t hd, int fd) {
  int yes = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
  httpd_sess_set_send_override(hd, fd, sendGathered);
  return ESP_OK;
}

// A change asked for by a page of another site, open in a browser of the same network: browsers say where a POST
// comes from (Origin), and it must be this board. Programs that are not browsers send no Origin.
static bool fromOurPage(httpd_req_t * r) {
  char origin[160], host[128];
  if (httpd_req_get_hdr_value_len(r, "Origin") == 0) return true;
  if (httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof(origin)) != ESP_OK ||
      httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) != ESP_OK)
    return false;
  const char * from = strstr(origin, "://");
  return from && strcasecmp(from + 3, host) == 0;
}

static esp_err_t guarded(httpd_req_t * r) {
  if (r->method != HTTP_GET && !fromOurPage(r)) {
    LOG("web: a request from another site refused");
    httpd_resp_set_status(r, "403 Forbidden");
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_send(r, "{\"error\":\"origin\"}", HTTPD_RESP_USE_STRLEN);
  }
  for (int ms = TURN_MS; tlsOpening() && ms > 0; ms -= portTICK_PERIOD_MS) vTaskDelay(1);
  if (!waitForMemory()) {
    httpd_resp_set_status(r, "503 Service Unavailable");
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_send(r, "{\"error\":\"memory\"}", HTTPD_RESP_USE_STRLEN);
  }
  sendsHeld = 0;
  gathering = true;
  esp_err_t e = ((esp_err_t (*)(httpd_req_t *))r->user_ctx)(r);
  gathering = false;
  if (!sendHeld(httpd_req_to_sockfd(r))) e = ESP_FAIL;
  heap_caps_free(sendBuffer);
  sendBuffer = nullptr;
  return e;
}

void webShareCard() { logCardLock(cardTryLock, cardUnlock); }

bool webStart(Lang lang, int kHz) {
  language = lang;
  cardKHz = kHz;
  {
    std::lock_guard<std::mutex> g(activityLock);
    uint32_t serial = activity.serial;
    activity = Activity();  // of a WiFi mode closed before
    unread.clear();
    activity.serial = serial + 1;
  }
  webShareCard();
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.stack_size = 6144;
  c.core_id = 0;            // with WiFi: core 1 generates the picture (see github.cpp)
  c.max_uri_handlers = 36;  // the routes of uris[] below, and room for two more
  c.lru_purge_enable = true;
  c.open_fn = connected;
  c.recv_wait_timeout = 10;
  c.send_wait_timeout = 10;
  if (httpd_start(&server, &c) != ESP_OK) return false;
  const httpd_uri_t uris[] = {
    { "/", HTTP_GET, page, nullptr },
    { "/api/info", HTTP_GET, info, nullptr },
    { "/api/list", HTTP_GET, list, nullptr },
    { "/api/upload", HTTP_POST, upload, nullptr },
    { "/api/delete", HTTP_POST, erase, nullptr },
    { "/api/rename", HTTP_POST, move, nullptr },
    { "/api/download", HTTP_GET, download, nullptr },
    { "/api/system", HTTP_POST, updateApp, nullptr },
    { "/api/log", HTTP_GET, sendLog, nullptr },
    { "/api/github/test", HTTP_GET, githubTest, nullptr },
    { "/api/github/scan", HTTP_GET, versionsScan, nullptr },
    { "/api/github/get", HTTP_POST, versionsGet, nullptr },
    { "/api/db", HTTP_GET, database, nullptr },
    { "/api/known", HTTP_GET, knownImages, nullptr },
    { "/api/known", HTTP_POST, knownImages, nullptr },
    { "/api/fault", HTTP_GET, lastFault, nullptr },
    { "/api/fault", HTTP_POST, lastFault, nullptr },
    { "/api/boot", HTTP_POST, bootRequest, nullptr },
    { "/api/slots", HTTP_GET, slotsApi, nullptr },
    { "/api/slots", HTTP_POST, slotsApi, nullptr },
    { "/api/sd", HTTP_GET, sdFiles, nullptr },
    { "/api/sd", HTTP_POST, sdFiles, nullptr },
    { "/api/log", HTTP_POST, clearLog, nullptr },
    { "/api/shots", HTTP_GET, shots, nullptr },
    { "/api/shots", HTTP_POST, shots, nullptr },
    { "/api/settings", HTTP_GET, settingsApi, nullptr },
    { "/api/settings", HTTP_POST, settingsApi, nullptr },
    { "/api/logo", HTTP_GET, logo, nullptr },
    { "/api/logo", HTTP_POST, logo, nullptr },
    { "/api/roms", HTTP_GET, roms, nullptr },
    { "/api/roms", HTTP_POST, roms, nullptr },
    { "/api/nvs", HTTP_GET, nvsApi, nullptr },
    { "/api/nvs", HTTP_POST, nvsEditApi, nullptr },
    { "/api/stats", HTTP_GET, statsApi, nullptr },
  };
  for (httpd_uri_t u : uris) {
    u.user_ctx = (void *)u.handler;
    u.handler = guarded;
    httpd_register_uri_handler(server, &u);
  }
#ifdef LOADER_TEST_MEMORY
  const httpd_uri_t memtest = { "/api/memtest", HTTP_GET, testMemoryApi, nullptr };
  httpd_register_uri_handler(server, &memtest);
#endif
  return true;
}

void webStop() {
  if (server) httpd_stop(server);
  server = nullptr;
  std::lock_guard<std::recursive_mutex> g(card);
  worker.reset();  // the menu reads it
  reading.clear();
  dropPartials(0);  // nobody will send the rest
}
