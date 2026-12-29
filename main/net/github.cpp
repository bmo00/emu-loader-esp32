#include "github.h"

#include <atomic>
#include <string.h>
#include <time.h>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "mbedtls/platform.h"

#include "bigstack.h"
#include "cardfile.h"
#include "logger.h"
#include "ratelimit.h"
#include "resume.h"
#include "stats.h"

#define USER_AGENT "emu-loader-esp32"

// Memory of mbedTLS (CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC, set by githubReserve): PSRAM first, internal RAM only without it. In the
// WiFi mode the internal RAM left (video, WiFi, the web server) is fragmented after a few connections,
// and a TLS handshake that cannot get its buffers fails to connect.
//
// Without PSRAM the input buffer of TLS (16.7 KB in one piece) is kept from the start of the WiFi mode
// (githubReserve): after the first connections there were 60 KB free and no block that long, and a
// connection failed now and then. One connection at a time uses it; another one gets its own.
static void * inputBuffer = nullptr;
static std::atomic<bool> inputBufferUsed(false);
// For the log: what mbedTLS asked for and did not get since the connection started
static std::atomic<uint32_t> tlsFailures(0), tlsFailedBytes(0);
// what mbedTLS asks for: the 16384 bytes of a record and its header, MAC and padding
static constexpr size_t INPUT_LEAST = 16384, INPUT_MOST = 17 * 1024;

static void * tlsCalloc(size_t n, size_t size) {
  size_t bytes = n * size;
  if (inputBuffer && bytes >= INPUT_LEAST && bytes <= INPUT_MOST && !inputBufferUsed.exchange(true)) {
    memset(inputBuffer, 0, bytes);
    return inputBuffer;
  }

  void * p =
      heap_caps_calloc_prefer(n, size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!p && bytes) {
    ++tlsFailures;
    if (bytes > tlsFailedBytes) tlsFailedBytes = bytes;
  }
  return p;
}

static void tlsFree(void * ptr) {
  if (ptr && ptr == inputBuffer)
    inputBufferUsed = false;
  else
    heap_caps_free(ptr);
}

void githubReserve() {
  // CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC: mbedTLS uses these once they are set (it used calloc and free)
  mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree);
  if (!inputBuffer && !heap_caps_get_total_size(MALLOC_CAP_SPIRAM))
    inputBuffer = heap_caps_malloc(INPUT_MOST, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

static bool clockSet() { return time(nullptr) > 1700000000; }  // after November 2023

bool githubClock(int timeoutMs) {
  if (clockSet()) return true;
  static bool started = false;
  if (!started) {
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    sntp_init();
    started = true;
  }
  for (int waited = 0; waited < timeoutMs && !clockSet(); waited += 100) vTaskDelay(pdMS_TO_TICKS(100));
  return clockSet();
}

static void sample(HttpsStats & s) {
  uint32_t f = esp_get_free_heap_size(), i = heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           b = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!s.lowestFree || f < s.lowestFree) s.lowestFree = f;
  if (!s.lowestInternal || i < s.lowestInternal) s.lowestInternal = i;
  if (!s.lowestBlock || b < s.lowestBlock) s.lowestBlock = b;
}

static std::string hexError(const char * what, esp_err_t e) {
  char t[64];
  snprintf(t, sizeof(t), "%s 0x%x", what, (unsigned)e);
  return t;
}

// See TlsMemory (github.h)
static SemaphoreHandle_t tlsMemory() {
  static SemaphoreHandle_t s = [] {
    SemaphoreHandle_t made = xSemaphoreCreateBinary();
    if (made) xSemaphoreGive(made);
    return made;
  }();
  return s;
}

TlsMemory::TlsMemory(int timeoutMs) {
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) || !tlsMemory()) {
    ok = true;
    return;
  }
  taken = ok = xSemaphoreTake(tlsMemory(), timeoutMs < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

TlsMemory::~TlsMemory() {
  if (taken) xSemaphoreGive(tlsMemory());
}

static std::atomic<bool> opening(false);
bool tlsOpening() { return opening; }

// A connection of httpsGet, and what goes with it
struct Client {
  esp_http_client_handle_t h = nullptr;
  std::string location;  // the address of a redirection
  std::string range;     // Content-Range: the part of the file that comes
  std::string host;      // "https://host"
  RateLimit limit;       // of api.github.com
  void close() {
    if (h) {
      esp_http_client_close(h);
      esp_http_client_cleanup(h);
    }
    h = nullptr;
    host.clear();
    location.clear();
    range.clear();
  }
};
// The one left open for the next request of the same task to the same host (HttpsKeep)
static Client kept;
static TaskHandle_t keeper = nullptr;

HttpsKeep::HttpsKeep() { keeper = xTaskGetCurrentTaskHandle(); }

HttpsKeep::~HttpsKeep() {
  TlsMemory alone(-1);
  keeper = nullptr;
  kept.close();
}

void httpsDrop() { kept.close(); }

static std::string hostOf(std::string const & url) {
  size_t at = url.find("://");
  return url.substr(0, url.find('/', at == std::string::npos ? 0 : at + 3));
}

// When api.github.com can be asked again (time()), 0: now
static std::atomic<uint32_t> limitedUntil(0);
static const char API[] = "https://api.github.com";
int githubWait() { return RateLimit::minutes(limitedUntil, (uint32_t)time(nullptr)); }

// The headers of an answer, which the client of ESP-IDF joins piece by piece as they come. Its own code (http_utils.c)
// keeps each one whole, and stops the board when there is no memory for one: github.com sends one of more than 4 KB.
// Here a long one is not kept, and one without memory only loses the answer
static constexpr size_t HEADER_MOST = 2048;
static constexpr char HEADER_LEFT_OUT = '\x01';  // in place of the text of a long one
static std::atomic<bool> headerLost(false);      // there was no memory for one of this answer

extern "C" char * __wrap_http_utils_append_string(char ** str, const char * more, int len) {
  if (!more) return *str;
  size_t had = *str ? strlen(*str) : 0, n = len < 0 ? strlen(more) : (size_t)len;
  if (had && **str == HEADER_LEFT_OUT) return *str;
  if (had && had + n > HEADER_MOST) {
    (*str)[0] = HEADER_LEFT_OUT;
    (*str)[1] = 0;
    return *str;
  }
  char * all = (char *)realloc(*str, had + n + 1);
  if (!all) {
    headerLost = true;
    return *str;
  }
  memcpy(all + had, more, n);
  all[had + n] = 0;
  return *str = all;
}

static esp_err_t keepHeaders(esp_http_client_event_t * e) {
  if (e->event_id != HTTP_EVENT_ON_HEADER || e->header_value[0] == HEADER_LEFT_OUT) return ESP_OK;
  Client * c = (Client *)e->user_data;
  if (strcasecmp(e->header_key, "Location") == 0)
    c->location = e->header_value;
  else if (strcasecmp(e->header_key, "Content-Range") == 0)
    c->range = e->header_value;
  else
    c->limit.header(e->header_key, e->header_value);
  return ESP_OK;
}

// Less than this free and a connection has no chance (TLS takes more than 20 KB)
static constexpr size_t CLIENT_LEAST = 12 * 1024;

bool httpsGet(std::string const & url, const char * accept, std::function<bool(const uint8_t *, size_t)> const & sink,
              HttpsStats & stats, std::string & error, bool resume) {
  const uint32_t from = resume ? stats.bytes : 0;
  const bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  TlsMemory alone(-1);
  int64_t start = esp_timer_get_time();
  sample(stats);
  tlsFailures = 0;
  tlsFailedBytes = 0;
  bool ok = false, keeps = keeper == xTaskGetCurrentTaskHandle();
  Client own;
  Client & client = keeps ? kept : own;
  esp_http_client_handle_t & h = client.h;
  std::string & location = client.location;
  const size_t PIECE = noPsram ? 2048 : 4096;
  uint8_t * piece = nullptr;
  std::string address = url;
  char range[24];
  snprintf(range, sizeof(range), "bytes=%u-", (unsigned)from);
  for (int hops = 0; hops < 5; ++hops) {
    // Another host gets a client of its own, the one before closed whole, and the buffer of the answer comes only once
    // connected: without PSRAM, the certificates of the host of the downloads (RSA of 4096 bits) need what is left
    std::string host = hostOf(address);
    std::string().swap(location);  // and its memory: the address of a download has about 1 KB
    headerLost = false;
    client.range.clear();
    client.limit = RateLimit();
    bool reused = h && client.host == host && esp_http_client_set_url(h, address.c_str()) == ESP_OK;
    if (reused) {
      esp_http_client_delete_header(h, "Accept");
      if (accept) esp_http_client_set_header(h, "Accept", accept);
      esp_http_client_delete_header(h, "Range");
      if (from) esp_http_client_set_header(h, "Range", range);
      // the host may have closed it meanwhile: then, a new one
      reused = esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0 &&
               esp_http_client_get_status_code(h) > 0;
    }
    esp_err_t e = ESP_OK;
    if (!reused) {
      client.close();
      // the client of ESP-IDF stops the board when there is no memory for an address
      if (noPsram && esp_get_free_heap_size() < CLIENT_LEAST) {
        error = "no memory for the client";
        break;
      }
      esp_http_client_config_t c = {};
      c.url = address.c_str();
      c.crt_bundle_attach = esp_crt_bundle_attach;
      c.user_agent = USER_AGENT;
      c.timeout_ms = 15000;
      c.buffer_size = noPsram ? 1024 : 2048;
      c.buffer_size_tx = 1024;
      c.event_handler = keepHeaders;
      c.user_data = &client;
      h = esp_http_client_init(&c);
      if (!h) {
        error = "no memory for the client";
        break;
      }
      client.host = host;
      if (accept) esp_http_client_set_header(h, "Accept", accept);
      if (from) esp_http_client_set_header(h, "Range", range);
      opening = noPsram;
      e = esp_http_client_open(h, 0);
    }
    sample(stats);
    logMemoryPeak("TLS connection");
    if (e != ESP_OK) {
      opening = false;
      error = hexError("connect", e);
      // what failed: the memory of TLS (and whether the reserved buffer was free), or the network
      // which host: github.com or the one of the redirection (release-assets.githubusercontent.com)
      char where[160] = "";
      esp_http_client_get_url(h, where, sizeof(where));
      const char * host = strstr(where, "://");
      host = host ? host + 3 : where;
      const char * end = strchr(host, '/');
      char why[96 + sizeof(where)];
      snprintf(why, sizeof(why), " (hop %d %.*s, errno %d, TLS memory not given %u times, up to %u bytes, reserve %s)",
               hops, (int)(end ? end - host : strlen(host)), host, esp_http_client_get_errno(h), (unsigned)tlsFailures,
               (unsigned)tlsFailedBytes,
               !inputBuffer      ? "none"
               : inputBufferUsed ? "in use"
                                 : "free");
      error += why;
      break;
    }
    // The headers of a connection used again are read already. The buffer after them: one header of github.com has 4 KB,
    // which the client keeps whole for a moment, twice, and it stops the board when there is no room
    int64_t length = reused ? esp_http_client_get_content_length(h) : esp_http_client_fetch_headers(h);
    // only while it runs, and not in PSRAM: a download goes from here to the card, sector by sector from there
    piece = cardBuffer(PIECE);
    if (!piece) piece = (uint8_t *)heap_caps_malloc(PIECE, MALLOC_CAP_8BIT);
    opening = false;  // the requests of the page that waited come now, all together
    if (!piece || headerLost) {
      error = headerLost ? "no memory for the headers" : "no memory for the buffer";
      break;
    }
    stats.status = esp_http_client_get_status_code(h);
    if (host == API) limitedUntil = client.limit.until(stats.status, (uint32_t)time(nullptr));
    if (stats.status == 301 || stats.status == 302 || stats.status == 303 || stats.status == 307 ||
        stats.status == 308) {
      // whole, with its parameters: esp_http_client_get_url leaves them out
      if (location.empty()) {
        error = "redirected nowhere";
        break;
      }
      if (location[0] == '/') {
        size_t host = address.find("://");
        location.insert(0, address, 0, address.find('/', host == std::string::npos ? 0 : host + 3));
      }
      address.swap(location);
      std::string().swap(location);
      // an address asked for with TLS is never followed to one without it
      if (strncasecmp(url.c_str(), "https:", 6) == 0 && strncasecmp(address.c_str(), "https:", 6) != 0) {
        error = "redirected out of HTTPS";
        break;
      }
      // the text that comes with it, read to its end for the next request (esp_http_client_flush_response leaves it in
      // front of the next answer)
      int n = 1;
      while (hostOf(address) == host && n > 0) n = esp_http_client_read(h, (char *)piece, PIECE);
      if (n || !esp_http_client_is_complete_data_received(h)) client.close();
      heap_caps_free(piece);
      piece = nullptr;
      continue;
    }
    uint32_t first = 0, total = 0;
    if (from && (stats.status == 200 || stats.status == 416 ||
                 (stats.status == 206 && (!parseContentRange(client.range, first, total) || first != from ||
                                          (stats.length && total != stats.length))))) {
      // the whole file again, or the rest of another one
      error = "not resumed at " + std::to_string(from) + ", HTTP " + std::to_string(stats.status);
      stats.bytes = stats.length = 0;
      break;
    }
    if (stats.status != (from ? 206 : 200)) {
      error = "HTTP " + std::to_string(stats.status);
      break;
    }
    stats.length = from ? total : length > 0 ? (uint32_t)length : 0;
    ok = true;
    for (;;) {
      int n = esp_http_client_read(h, (char *)piece, PIECE);
      if (n < 0) {
        error = "read";
        ok = false;
        break;
      }
      if (n == 0) break;
      stats.bytes += n;
      sample(stats);
      if (!sink(piece, n)) {
        error = "stopped";
        ok = false;
        break;
      }
    }
    if (ok) {
      // 0 is also what a connection gone quiet gives
      error = cutAt(stats.bytes, stats.length, esp_http_client_is_complete_data_received(h));
      ok = error.empty();
    }
    break;
  }
  logMemoryPeak("TLS answer");
  // read to its end, it takes another request
  if (!keeps || !ok || !esp_http_client_is_complete_data_received(h)) client.close();
  heap_caps_free(piece);
  stats.ms = (esp_timer_get_time() - start) / 1000;
  return ok;
}

bool githubReleases(std::string const & repo, int count, AssetFilter const & keep, std::vector<Release> & out,
                    HttpsStats & stats, std::string & error) {
  if (githubWait()) {  // its answer is known, and asking all the same makes the wait longer
    error = ERROR_LIMIT;
    return false;
  }
  ReleaseParser p(keep);
  std::string url = std::string(API) + "/repos/" + repo + "/releases?per_page=" + std::to_string(count);
  bool ok = httpsGet(
      url, "application/vnd.github+json",
      [&](const uint8_t * d, size_t n) {
        p.feed((const char *)d, n);
        return true;
      },
      stats, error);
  if (!ok && (stats.status == 403 || stats.status == 429) && githubWait()) error = ERROR_LIMIT;
  if (ok && !p.ok()) {
    ok = false;
    error = "unexpected answer";
  }
  if (ok) out = std::move(p.releases);  // not a copy: without PSRAM there is no room for two
  return ok;
}

struct Job {
  std::function<void()> const * work;
  SemaphoreHandle_t done;
};

static void jobTask(void * arg) {
  Job * j = (Job *)arg;
  (*j->work)();
  xSemaphoreGive(j->done);
  bigStackEnd();
}

static constexpr int WAITING_MS = 100;

void runWithTlsStack(std::function<void()> const & job, void (*waiting)()) {
  Job j = { &job, xSemaphoreCreateBinary() };
  if (!j.done) return;
  // on core 0, with WiFi: core 1 generates the picture in an interrupt (FabGL), which TLS
  // work there could delay (flicker)
  if (bigStackTask(jobTask, "github", TLS_STACK, &j, 5)) {
    while (xSemaphoreTake(j.done, waiting ? pdMS_TO_TICKS(WAITING_MS) : portMAX_DELAY) != pdTRUE) waiting();
  } else
    LOG("github: no memory for the task, internal RAM %u free, largest block %u",
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  vSemaphoreDelete(j.done);
}
