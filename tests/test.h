// What the PC tests share: the checks, the files of the card (a folder) and a flash in memory. Each test_*.cpp has the
// tests of a part of the loader; test.cpp runs them.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "catalog.h"
#include "flashsync.h"
#include "store.h"

extern int failures;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x);                                                              \
      ++failures;                                                                                                      \
    }                                                                                                                  \
  } while (0)

void write(std::string const & path, std::string const & data);
std::string read(std::string const & path);
bool exists(std::string const & path);
SaveResult save(std::string const & path, std::string const & data, bool keep = true);
// Versions of an emulator folder, in menu order, separated by '|'
std::string order(std::vector<Emulator> const & list, const char * key);

// Simulated NOR flash: erase sets 0xFF, write can only clear bits
struct FakeFlash {
  std::string data;
  int erases = 0, blockErases = 0, writes = 0;
  bool bad = false;
  explicit FakeFlash(size_t size) : data(size, (char)0xFF) {}
  FlashIo io() {
    return {
      (uint32_t)data.size(),
      [this](uint32_t o, void * d, uint32_t n) {
        memcpy(d, data.data() + o, n);
        return true;
      },
      [this](uint32_t o, uint32_t n) {
        if (o % 4096 || n % 4096) bad = true;
        memset(&data[o], 0xFF, n);
        ++erases;
        if (n == 65536) ++blockErases;
        return true;
      },
      [this](uint32_t o, const void * d, uint32_t n) {
        for (uint32_t i = 0; i < n; ++i) data[o + i] &= ((const char *)d)[i];
        ++writes;
        return true;
      },
    };
  }
};
SyncResult sync(FakeFlash & f, std::string const & src, SyncStats & st);

// The heap taken (test.cpp): -1 when it is not measured
void heapStart();
long heapTaken(long start);
long heapHeld();

// test_config.cpp
void testPasswords();
void testConfigUnread();
void testConfigReplaced();
void testConfigReset();
void testConfigFormats();
void testConfig();
void testConfigByHand();
void testConfigReadOnly();

// test_catalog.cpp
void testManyImages();
void testCatalog();
void testMenu();
void testExtraEmulators();
void testLogos();
void testSortByDate();
void testFileFit();
void testVideoScan();

// test_images.cpp
void testCustomRoms();
void testFingerprint();
void testDbFile();
void testFindApp();

// test_flash.cpp
void testStore();
void testFlashSync();
void testSlots();
void testSlotChoice();
void testNvsRead();
void testSettingsRoundTrip();
void testNvsEdit();
void testPresets();
void testSerial();
void testStarts();
void testFault();

// test_files.cpp
void testCardFile();
void testZip();
void testSdExplorer();
void testFiles();
void testFatFree();
void testFatSweep();

// test_versions.cpp
void testReleases();
void testRateLimit();
void testResume();
void testOffers();

// test_texts.cpp
void testPackedTexts();

// test_screen.cpp
void testSpaceMark();
void testHid();
void testBtShare();
void testPads();
void testCharset();
void testTextWidths();
void testOsk();
void testWrapText();
