// Lists of what is on the card stop growing before the memory runs out: a `new` that fails restarts the board,
// at every start if the menu makes the list. On the PC the tests say what there is.
#pragma once
#include <stddef.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
// Memory for a piece of `bytes`, with `left` more that stay free for the rest
inline bool roomFor(size_t bytes, size_t left) {
  return heap_caps_get_free_size(MALLOC_CAP_8BIT) >= bytes + left &&
         heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= bytes + 1024;
}
inline bool roomIsShort() { return !heap_caps_get_total_size(MALLOC_CAP_SPIRAM); }  // a board without PSRAM
#else
typedef bool (*RoomTest)(size_t bytes, size_t left);
inline RoomTest & roomTest() {  // nullptr: a board with PSRAM, where everything fits
  static RoomTest test = nullptr;
  return test;
}
inline bool roomFor(size_t bytes, size_t left) { return !roomTest() || roomTest()(bytes, left); }
inline bool roomIsShort() { return roomTest() != nullptr; }
#endif

// What a list leaves free: next to the servers of the WiFi mode, and in the menu. Bluetooth, which starts after the
// card is read, looks at what there is by itself (bt.cpp): a card full of images goes before it, as always
constexpr size_t ROOM_SERVERS = 14 * 1024, ROOM_MENU = 24 * 1024;

// Adds to a vector that grows a few places at a time, not to twice its size. False if there is no room for it
template <class List, class Item>
bool addWithRoom(List & list, Item && item, size_t left, size_t itsText = 0) {
  size_t grow = 0;
  if (list.size() == list.capacity()) grow = list.size() + (list.size() < 16 ? 8 : list.size() / 4);
  if (!roomFor(grow * sizeof(list[0]) + itsText, left)) return false;
  if (grow) list.reserve(grow);
  list.push_back(static_cast<Item &&>(item));
  return true;
}
