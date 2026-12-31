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
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "cardfile.h"
#include "catalog.h"
#include "config.h"
#include "emulators.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "ftpserver.h"
#include "github.h"
#include "logger.h"
#include "logos.h"
#include "room.h"
#include "screen.h"
#include "sdcard.h"
#include "sendroom.h"
#ifdef LOADER_TEST_MEMORY
#include "../../tools/test_memory.h"
#endif
#include "store.h"
#include "swap.h"
#include "updates.h"
#include "webparts.h"

using namespace web;

// page.html, compressed when built (main/CMakeLists.txt)
extern const char PAGE_START[] asm("_binary_page_html_gz_start");
extern const char PAGE_END[] asm("_binary_page_html_gz_end");

static httpd_handle_t server = nullptr;
Lang web::language = LANG_EN;
std::string web::runningOn;

void webSetBoard(std::string const & name) { runningOn = name; }
int web::psramKB = -1;
void webSetPsram(int kb) { psramKB = kb; }
Config * web::settings = nullptr;
void webSetConfig(Config * c) { settings = c; }

std::mutex web::activityLock;
Activity web::activity;
std::recursive_mutex web::card;

void cardLock() { card.lock(); }
void cardUnlock() { card.unlock(); }
static bool cardTryLock() { return card.try_lock(); }

static int cardKHz = 19000;
static int remounts = 0;
static bool (*holdMenu)(bool) = nullptr;
void webHoldMenu(bool (*hold)(bool)) { holdMenu = hold; }

// The card can stop answering while WiFi sends (seen on a TTGO VGA32 during downloads): it is
// mounted again. Called with the card locked.
bool web::remount(const char * why) {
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
void web::cardCheck() {
  struct stat st;
  if (stat(LOADER_DIR, &st) != 0) remount("not answering");
}

// images: what the menu shows may have changed
void web::event(NStr what, std::string const & name, bool images) {
  std::lock_guard<std::mutex> g(activityLock);
  if (images && what != N_SENT && what != N_REJECTED) ++activity.images;
  activity.events.push_back({ what, name });
  if (activity.events.size() > 3) activity.events.erase(activity.events.begin());
  ++activity.serial;
}

void web::imagesChanged() {
  std::lock_guard<std::mutex> g(activityLock);
  ++activity.images;
}

void web::working(NStr doing, std::string const & name, uint32_t done, uint32_t total) {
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

std::string web::query(httpd_req_t * r, const char * key) {
  size_t n = httpd_req_get_url_query_len(r);
  if (!n) return "";
  std::string q(n + 1, 0), v(n + 1, 0);
  if (httpd_req_get_url_query_str(r, &q[0], n + 1) != ESP_OK) return "";
  if (httpd_query_key_value(q.c_str(), key, &v[0], n + 1) != ESP_OK) return "";
  return urlDecode(v.c_str());
}

esp_err_t web::json(httpd_req_t * r, std::string const & body, const char * status) {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, body.data(), body.size());
}

void web::Pieces::member(const char * key, std::string const & value) {
  text += opened ? ",\"" : "{\"";
  opened = true;
  text += key;
  text += "\":";
  add(value);
}

void web::Pieces::member(const char * key, int64_t value) { member(key, decimal(value)); }

esp_err_t web::error(httpd_req_t * r, const char * status, const char * code) {
  return json(r, std::string("{\"error\":\"") + code + "\"}", status);
}

// Without PSRAM a `new` that fails restarts the board (there are no C++ exceptions): a request waits here for memory
// for a moment (a TLS connection takes nearly all of it), and is refused if there is none
bool web::waitForMemory() {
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

esp_err_t web::noMemory(httpd_req_t * r) { return error(r, "503 Service Unavailable", "memory"); }

// Reads it. False if it was not: `e` is what the handler returns then (the connection was lost, or there is no memory
// for it, already answered)
bool web::readBody(httpd_req_t * r, Body & body, esp_err_t & e) {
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

// Its turn of the memory (`alone`, taken before the card: a search waits for it with the card free) for a request that
// needs a good piece of it, or for a file: next to a connection of the search, what is sent and what TLS receives wait
// for each other in memory, and both end cut. False if there is none: 503
bool web::memoryTurn(TlsMemory const & alone) {
  if (!alone.ok) return false;
  if (roomIsShort()) httpsDrop();
  return waitForMemory();
}

// What came to a connection and nobody will read, and its end
static void hangUp(int fd) {
  char rest[128];
  while (recv(fd, rest, sizeof(rest), MSG_DONTWAIT) > 0) {}
  shutdown(fd, SHUT_RDWR);
}

void web::takeServer(httpd_req_t * r) {
  if (!roomIsShort()) return;
  int fds[16];
  size_t n = sizeof(fds) / sizeof(fds[0]);
  if (httpd_get_client_list(server, &n, fds) != ESP_OK) return;
  for (size_t i = 0; i < n; ++i)
    if (fds[i] != httpd_req_to_sockfd(r)) hangUp(fds[i]);  // the server sees its end, and closes it, afterwards
}

// The socket the server listens on: ESP-IDF does not say which one it is
static int listening() {
  for (int fd = LWIP_SOCKET_OFFSET; fd < LWIP_SOCKET_OFFSET + CONFIG_LWIP_MAX_SOCKETS; ++fd) {
    int yes = 0;
    socklen_t size = sizeof(yes);
    if (getsockopt(fd, SOL_SOCKET, SO_ACCEPTCONN, &yes, &size) != 0 || !yes) continue;
    struct sockaddr_in at = {};
    size = sizeof(at);
    if (getsockname(fd, (struct sockaddr *)&at, &size) == 0 && ntohs(at.sin_port) == 80) return fd;
  }
  return -1;
}

void web::turnAway() {
  static const char BUSY[] = "HTTP/1.1 503 Service Unavailable\r\nContent-Type: application/json\r\n"
                             "Content-Length: 18\r\nConnection: close\r\n\r\n{\"error\":\"memory\"}";
  if (!roomIsShort()) return;
  int from = listening();
  for (int i = 0; from >= 0 && i < 4; ++i) {
    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(from, &ready);
    struct timeval now = {};
    if (select(from + 1, &ready, nullptr, nullptr, &now) <= 0) return;
    int fd = accept(from, nullptr, nullptr);
    if (fd < 0) return;
    send(fd, BUSY, sizeof(BUSY) - 1, MSG_DONTWAIT);
    hangUp(fd);
    close(fd);
  }
}

std::string web::baseName(std::string const & p) { return p.substr(p.rfind('/') + 1); }

bool web::exists(std::string const & p) {
  struct stat st;
  return stat(p.c_str(), &st) == 0;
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
esp_err_t web::sendPieces(httpd_req_t * r, CardFile & f, char * buffer, uint32_t at, uint32_t end) {
  long n = 0;
  for (; at < end && (n = f.readSome(at, buffer, std::min<uint32_t>(CHUNK, end - at))) > 0; at += n)
    if (httpd_resp_send_chunk(r, buffer, n) != ESP_OK) return ESP_FAIL;
  return n >= 0 ? ESP_OK : ESP_FAIL;
}

// The part of a file a request asks for: at= and len=, or the whole of it
void web::partOf(httpd_req_t * r, uint32_t size, uint32_t & from, uint32_t & end) {
  std::string len = query(r, "len");
  from = std::min<uint32_t>(size, strtoul(query(r, "at").c_str(), nullptr, 10));
  end = len.empty() ? size : from + std::min<uint32_t>(size - from, strtoul(len.c_str(), nullptr, 10));
}

esp_err_t web::page(httpd_req_t * r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  return httpd_resp_send(r, PAGE_START, PAGE_END - PAGE_START);
}

esp_err_t web::info(httpd_req_t * r) {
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
  Pieces p(r);
  p.member("version", jsonString(esp_ota_get_app_description()->version));
  p.member("board", jsonString(runningOn));
  p.member("psram", psramKB);
  if (hostBoard.zxBoard) p.member("zx", "true");
  p.member("network", network.empty() ? "null" : network);
  p.member("loaded", jsonString(loaded));
  p.member("shots", shots);
  p.member("lang", jsonString(LANG_CODE[language]));
  p.member("free", space.free);
  p.member("total", space.total);
  p.member("emulators", "[");
  for (size_t i = 0; i < emulators().size(); ++i)
    p.add(std::string(i ? "," : "") + "{\"key\":" + jsonString(emulators()[i].key) +
          ",\"title\":" + jsonString(emulators()[i].title) + (emulators()[i].extra ? ",\"extra\":true}" : "}"));
  p.add("]");
  return p.close();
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
  int n = send(fd, data, roomToSend(fd, size), 0);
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

// The name asked for, of reads too: the card has passwords. A program can send none
static bool toUs(httpd_req_t * r) {
  char host[128];
  if (httpd_req_get_hdr_value_len(r, "Host") == 0) return true;
  return httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) == ESP_OK && localHost(host);
}

static esp_err_t guarded(httpd_req_t * r) {
  if (!toUs(r) || (r->method != HTTP_GET && !fromOurPage(r))) {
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
  c.max_uri_handlers = 42;  // the routes of uris[] below, and room for two more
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
    { "/api/hide", HTTP_POST, hide, nullptr },
    { "/api/rename", HTTP_POST, move, nullptr },
    { "/api/download", HTTP_GET, download, nullptr },
    { "/api/system", HTTP_POST, updateApp, nullptr },
    { "/api/log", HTTP_GET, sendLog, nullptr },
    { "/api/github/scan", HTTP_GET, versionsScan, nullptr },
    { "/api/github/scan", HTTP_POST, versionsScan, nullptr },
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
    { "/api/presets", HTTP_GET, presetsApi, nullptr },
    { "/api/presets", HTTP_POST, presetsApi, nullptr },
    { "/api/stats", HTTP_GET, statsApi, nullptr },
    { "/api/stats", HTTP_POST, statsApi, nullptr },
  };
  for (httpd_uri_t u : uris) {
    u.user_ctx = (void *)u.handler;
    u.handler = guarded;
    httpd_register_uri_handler(server, &u);
  }
#ifdef LOADER_TEST_MEMORY
  const httpd_uri_t memtest = { "/api/memtest", HTTP_GET, testMemoryApi, nullptr };
  httpd_register_uri_handler(server, &memtest);
  const httpd_uri_t https = { "/api/memtest/https", HTTP_POST, guarded, (void *)testHttpsApi };
  httpd_register_uri_handler(server, &https);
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
