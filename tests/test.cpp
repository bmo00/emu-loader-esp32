// PC tests of the parts that do not depend on the ESP32: runs them all, and what they share.
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

int failures = 0;

void write(std::string const & path, std::string const & data) {
  FILE * f = fopen(path.c_str(), "wb");
  if (!f) {
    printf("cannot write %s\n", path.c_str());
    exit(2);
  }
  fwrite(data.data(), 1, data.size(), f);
  fclose(f);
}

std::string read(std::string const & path) {
  std::string s;
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return s;
  int c;
  while ((c = fgetc(f)) != EOF) s += (char)c;
  fclose(f);
  return s;
}

bool exists(std::string const & path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0;
}

// Versions of an emulator folder, in menu order, separated by '|'
std::string order(std::vector<Emulator> const & list, const char * key) {
  std::string s;
  for (auto const & e : list)
    if (e.key == key)
      for (auto const & v : e.versions) s += (s.empty() ? "" : "|") + v.version;
  return s;
}

SaveResult save(std::string const & path, std::string const & data, bool keep) {
  return storeSave(
      path, data.size(),
      [&](uint32_t o, uint8_t * d, uint32_t n) {
        memcpy(d, data.data() + o, n);
        return true;
      },
      keep, [](int) {});
}

SyncResult sync(FakeFlash & f, std::string const & src, SyncStats & st) {
  st = SyncStats();
  return flashSync(
      f.io(), src.size(),
      [&](uint32_t o, uint8_t * d, uint32_t n) {
        memcpy(d, src.data() + o, n);
        return true;
      },
      [](int) {}, st);
}

void logf_(const char *, ...) {}

// The heap the code under test takes: tests/run.sh links with -Wl,--wrap for malloc and its family
// (TEST_MEMORY), and new and delete go through them. Each test reports the most it held at once, on
// a PC of 64 bits: more than on the ESP32, but it shows which change made a test take more.
#ifdef TEST_MEMORY
#include <malloc.h>
#include <new>
extern "C" {
void * __real_malloc(size_t);
void * __real_calloc(size_t, size_t);
void * __real_realloc(void *, size_t);
void __real_free(void *);
static long heapNow = 0, heapPeak = 0;
static void * taken(void * p) {
  if (p) heapNow += (long)malloc_usable_size(p);
  if (heapNow > heapPeak) heapPeak = heapNow;
  return p;
}
static void given(void * p) {
  if (p) heapNow -= (long)malloc_usable_size(p);
}
void * __wrap_malloc(size_t n) { return taken(__real_malloc(n)); }
void * __wrap_calloc(size_t n, size_t size) { return taken(__real_calloc(n, size)); }
void * __wrap_realloc(void * p, size_t n) {
  long before = p ? (long)malloc_usable_size(p) : 0;
  void * q = __real_realloc(p, n);
  if (q || !n) heapNow -= before;
  return taken(q);
}
void __wrap_free(void * p) {
  given(p);
  __real_free(p);
}
}
void * operator new(size_t n) {
  void * p = malloc(n ? n : 1);
  if (!p) abort();
  return p;
}
void * operator new[](size_t n) { return operator new(n); }
void operator delete(void * p) noexcept { free(p); }
void operator delete[](void * p) noexcept { free(p); }
void operator delete(void * p, size_t) noexcept { free(p); }
void operator delete[](void * p, size_t) noexcept { free(p); }
void heapStart() { heapPeak = heapNow; }
long heapTaken(long start) { return heapPeak - start; }
long heapHeld() { return heapNow; }
#else
void heapStart() {}
long heapTaken(long) { return -1; }
long heapHeld() { return 0; }
#endif

struct Test {
  const char * name;
  void (*run)();
};

// Runs every test and prints its time, its checks failed and the heap it took; the same table goes, as
// Markdown, to the file named by TEST_REPORT (the job summary in CI).
int main() {
  static const Test tests[] = {
    { "videoScan", testVideoScan },
    { "config read-only", testConfigReadOnly },
    { "config by hand", testConfigByHand },
    { "catalog", testCatalog },
    { "config", testConfig },
    { "wrapText", testWrapText },
    { "many images", testManyImages },
    { "config unread", testConfigUnread },
    { "config formats", testConfigFormats },
    { "config replaced", testConfigReplaced },
    { "config reset", testConfigReset },
    { "menu", testMenu },
    { "store", testStore },
    { "flashSync", testFlashSync },
    { "settingsRoundTrip", testSettingsRoundTrip },
    { "fatFree", testFatFree },
    { "fatSweep", testFatSweep },
    { "slots", testSlots },
    { "slotChoice", testSlotChoice },
    { "customRoms", testCustomRoms },
    { "card file", testCardFile },
    { "fingerprint", testFingerprint },
    { "zip", testZip },
    { "findApp", testFindApp },
    { "files", testFiles },
    { "releases", testReleases },
    { "rateLimit", testRateLimit },
    { "resume", testResume },
    { "offers", testOffers },
    { "extraEmulators", testExtraEmulators },
    { "logos", testLogos },
    { "nvsRead", testNvsRead },
    { "nvsEdit", testNvsEdit },
    { "presets", testPresets },
    { "serial", testSerial },
    { "sortByDate", testSortByDate },
    { "pads", testPads },
    { "btShare", testBtShare },
    { "sdExplorer", testSdExplorer },
    { "hid", testHid },
    { "charset", testCharset },
    { "starts", testStarts },
    { "textWidths", testTextWidths },
    { "packedTexts", testPackedTexts },
    { "fileFit", testFileFit },
    { "spaceMark", testSpaceMark },
    { "osk", testOsk },
    { "fault", testFault },
    { "dbFile", testDbFile },
  };
  FILE * report = getenv("TEST_REPORT") ? fopen(getenv("TEST_REPORT"), "a") : nullptr;
  if (report) fprintf(report, "### PC tests\n\n| test | result | ms | heap taken (KB) |\n|---|---|--:|--:|\n");
  double total = 0;
  for (auto const & t : tests) {
    struct timespec a, b;
    int before = failures;
    long held = heapHeld();
    heapStart();
    clock_gettime(CLOCK_MONOTONIC, &a);
    t.run();
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    long heap = heapTaken(held);
    total += ms;
    char kb[24] = "-";
    if (heap >= 0) snprintf(kb, sizeof kb, "%.1f", heap / 1024.0);
    printf("%-20s %7.1f ms  %8s KB  %s\n", t.name, ms, kb, failures == before ? "ok" : "FAILED");
    if (report) fprintf(report, "| %s | %s | %.1f | %s |\n", t.name, failures == before ? "ok" : "**failed**", ms, kb);
  }
  int count = (int)(sizeof tests / sizeof tests[0]);
  if (report) {
    fprintf(report, "\n%d tests in %.0f ms: %s\n", count, total,
            failures ? "**checks failed**, see the log" : "all passed");
    fclose(report);
  }
  printf(failures ? "%d checks failed\n" : "all tests passed\n", failures);
  return failures != 0;
}
