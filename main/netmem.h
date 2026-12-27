// The menu never starts WiFi: the WiFi mode is the same app after a restart. So the static memory
// (.bss) of the WiFi code (lwIP, net80211, pp, mDNS, wpa_supplicant and the GitHub download buffer,
// grouped by main/linker.lf) goes to the heap at the start of the menu, as ESP-IDF does with the
// memory of Bluetooth. A piece is given only if it is still all zero (nothing used it); nothing of
// the WiFi code may run in the menu after this.
#pragma once
#include <stddef.h>

// Returns the bytes given to the heap
size_t netMemoryRelease();
// The same for the static memory of BTstack and Bluepad32, where Bluetooth does not start (bt.cpp)
size_t btHostMemoryRelease();

// With PSRAM, the small allocations (names, lists, the structures of the web server) go there as well:
// ESP-IDF keeps those of up to 4 KB in the internal memory, which WiFi and Bluetooth need. Called once
// the picture, the keyboard and the card run: what their interrupts read stays in the internal memory.
void smallToPsram();
// While one exists, small allocations are internal again: for drivers whose interrupts may run while
// the flash is written, with the PSRAM out of reach (the card, the Bluetooth controller)
struct SmallInternal {
  SmallInternal();
  ~SmallInternal();
};
