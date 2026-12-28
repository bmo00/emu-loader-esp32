// Counts the starts of the loader that do not get to the menu nor to the WiFi mode. A fault while the card is read
// restarted it for ever, without a word: after STARTS_FAILED of them in a row it stops and says so (main.cpp), with
// what is needed for a picture, as the settings are on the card. Kept in RTC memory, which a restart does not clear.
// Plain C++, tested on the PC (tests/).
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "store.h"

static constexpr int STARTS_FAILED = 3;
static constexpr int STARTED_MS = 3000;  // the menu or the WiFi mode this long on the screen: it started well

struct Starts {
  // At each start. fresh: nothing of what is kept is worth (a power on). Returns how many before this one, in a
  // row, did not end well
  int begin(bool fresh) {
    if (fresh || magic != MAGIC || crc != sum()) {
      count = 0;
      video = -1;
      centerX = centerY = 0;
      sync = lang = 0;
      magic = MAGIC;
    }
    int failed = count;
    if (count < 100) ++count;
    crc = sum();
    return failed;
  }
  // It started well, or restarts because it wants to: to boot an emulator, to change the mode...
  void well() { set(0); }
  // The user wants to try again: one more that fails is enough to stop
  void again() { set(STARTS_FAILED - 1); }
  // The picture and the language of loader.ini, once read: for the starts after this one that cannot read it
  void picture(int mode, int x, int y, bool compositeSync, int language) {
    video = mode;
    centerX = x;
    centerY = y;
    sync = compositeSync;
    lang = language;
    crc = sum();
  }

  uint32_t magic;
  int32_t count;
  int32_t video, centerX, centerY;  // video: -1 when it is not known
  int32_t sync, lang;
  uint32_t crc;

private:
  static constexpr uint32_t MAGIC = 0x53545231;
  uint32_t sum() const { return crc32Update(0, this, offsetof(Starts, crc)); }
  void set(int n) {
    count = n;
    crc = sum();
  }
};

extern Starts starts;  // main.cpp
