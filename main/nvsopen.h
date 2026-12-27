// The NVS partition of the emulators, opened and closed by whoever reads or writes it. Opening it reads its
// 53 sectors, some 140 ms: who has several things to do there opens it first (NvsOpen), and what it calls
// finds it open. Between a last nvsEnd and the next nvsBegin the partition may be written as a whole.
#pragma once
#include <mutex>

#include "nvs_flash.h"

struct NvsUse {
  std::recursive_mutex lock;  // the menu and the server of the WiFi mode
  int depth = 0;
};
inline NvsUse & nvsUse() {
  static NvsUse use;
  return use;
}
// Every nvsBegin that returns ESP_OK has its nvsEnd, in the same task
inline esp_err_t nvsBegin() {
  NvsUse & u = nvsUse();
  u.lock.lock();
  esp_err_t e = u.depth ? ESP_OK : nvs_flash_init_partition("nvs");
  if (e == ESP_OK)
    ++u.depth;
  else
    u.lock.unlock();
  return e;
}
inline void nvsEnd() {
  NvsUse & u = nvsUse();
  if (--u.depth == 0) nvs_flash_deinit_partition("nvs");
  u.lock.unlock();
}

struct NvsOpen {
  const bool ok = nvsBegin() == ESP_OK;
  ~NvsOpen() {
    if (ok) nvsEnd();
  }
};
