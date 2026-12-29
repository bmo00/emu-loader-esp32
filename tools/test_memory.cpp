// Test build only (LOADER_TEST_MEMORY, tools/build_edges.sh): short memory on purpose, on a real board, to
// see that what does not fit is refused instead of restarting it. tools/board_test.py edges uses it.
//   GET /api/memtest                 the memory now, and `boot`: another number after every restart
//   GET /api/memtest?free=KB         internal RAM taken until that much is left
//   GET /api/memtest?largest=KB      free memory in pieces: none longer than that
//   GET /api/memtest?psram=KB        PSRAM taken until that much is left
//   GET /api/memtest?clear=1         everything given back
//   ...&seconds=N                    given back on its own after N s (90), if the board cannot be asked
//   GET /api/memtest?next=KB         `free` from the beginning of the next start, once
//   POST /api/memtest/https          the last release of the loader asked to GitHub: the longest piece of memory
// What is asked is done a moment after the answer: the answer itself needs memory.
#include "test_memory.h"

#include <stdio.h>
#include <stdlib.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "github.h"
#include "wifi.h"

static constexpr uint32_t INTERNAL = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
static constexpr uint32_t NEXT_MAGIC = 0x4D454D54;
static constexpr int MOST = 400;
static void * taken[MOST];
static int count = 0;
static esp_timer_handle_t applyTimer = nullptr, clearTimer = nullptr;
static int wantFree = 0, wantLargest = 0, wantPsram = 0;  // KB, 0: not asked
static bool wantClear = false;
static uint32_t bootNumber = 0;
static RTC_NOINIT_ATTR uint32_t nextMagic, nextKB;

static void clearAll() {
  while (count) heap_caps_free(taken[--count]);
}

static bool take(size_t bytes, uint32_t caps) {
  if (count == MOST) return false;
  void * p = heap_caps_malloc(bytes, caps);
  if (p) taken[count++] = p;
  return p != nullptr;
}

static void leave(uint32_t bytes, uint32_t caps) {
  static const size_t PIECES[] = { 65536, 4096, 512 };
  for (size_t piece : PIECES)
    while (heap_caps_get_free_size(caps) > bytes + piece && take(piece, caps)) {}
}

// The memory taken in pieces that are then cut down to their first bytes: what is given back is free, but
// with something in the middle every so often
static void split(uint32_t bytes) {
  int first = count;
  while (heap_caps_get_largest_free_block(INTERNAL) > bytes && take(bytes, INTERNAL)) {}
  for (int i = first; i < count; ++i) {
    void * p = heap_caps_realloc(taken[i], 16, INTERNAL);
    if (p) taken[i] = p;
  }
}

static void apply(void *) {
  clearAll();
  if (wantClear) return;
  if (wantLargest) split(wantLargest * 1024);
  if (wantFree) leave(wantFree * 1024, INTERNAL);
  if (wantPsram) leave(wantPsram * 1024, MALLOC_CAP_SPIRAM);
}

static void giveBack(void *) { clearAll(); }

static int number(httpd_req_t * r, const char * key, int otherwise) {
  char all[96], value[12];
  if (httpd_req_get_url_query_str(r, all, sizeof(all)) != ESP_OK ||
      httpd_query_key_value(all, key, value, sizeof(value)) != ESP_OK)
    return otherwise;
  return atoi(value);
}

void testMemoryStart() {
  while (!bootNumber) bootNumber = esp_random();
  if (nextMagic == NEXT_MAGIC && esp_reset_reason() != ESP_RST_POWERON) leave(nextKB * 1024, INTERNAL);
  nextMagic = 0;
}

esp_err_t testMemoryApi(httpd_req_t * r) {
  if (!applyTimer) {
    esp_timer_create_args_t a = {};
    a.callback = apply;
    a.name = "memtest";
    esp_timer_create(&a, &applyTimer);
    a.callback = giveBack;
    esp_timer_create(&a, &clearTimer);
  }
  int next = number(r, "next", 0);
  if (next > 0) {
    nextKB = next;
    nextMagic = NEXT_MAGIC;
  }
  wantFree = number(r, "free", 0);
  wantLargest = number(r, "largest", 0);
  wantPsram = number(r, "psram", 0);
  wantClear = number(r, "clear", 0) == 1;
  bool change = wantFree > 0 || wantLargest > 0 || wantPsram > 0 || wantClear;
  char out[240];
  snprintf(out, sizeof(out),
           "{\"boot\":%u,\"ms\":%u,\"reset\":%d,\"free\":%u,\"largest\":%u,\"lowest\":%u,\"psram\":%u,\"held\":%d}",
           (unsigned)bootNumber, (unsigned)(esp_timer_get_time() / 1000), (int)esp_reset_reason(),
           (unsigned)heap_caps_get_free_size(INTERNAL), (unsigned)heap_caps_get_largest_free_block(INTERNAL),
           (unsigned)heap_caps_get_minimum_free_size(INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
           count);
  httpd_resp_set_type(r, "application/json");
  esp_err_t e = httpd_resp_sendstr(r, out);
  if (change) {
    esp_timer_stop(applyTimer);
    esp_timer_stop(clearTimer);
    esp_timer_start_once(applyTimer, 200000);
    if (!wantClear) esp_timer_start_once(clearTimer, 1000000LL * number(r, "seconds", 90));
  }
  return e;
}

esp_err_t testHttpsApi(httpd_req_t * r) {
  std::string error = "memory";  // if there is no task for TLS
  bool noPsram = !heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  if (noPsram) wifiPauseName(true);  // as a real download does
  runWithTlsStack([&error]() {
    error = "clock";
    if (!githubClock(15000)) return;
    std::vector<Release> releases;
    HttpsStats stats;
    error.clear();
    githubReleases("bmo00/emu-loader-esp32", 1, [](std::string const &) { return false; }, releases, stats, error);
  });
  if (noPsram) wifiPauseName(false);
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_sendstr(r, ("{\"error\":\"" + error + "\"}").c_str());
}
