#include "bigstack.h"

#include <mutex>
#include <string.h>

#include "esp_attr.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_spi_flash.h"
#include "esp_system.h"
#include "freertos/semphr.h"
#include "soc/soc_memory_layout.h"

#include "logger.h"

// ---- The flash, for a task whose stack is in PSRAM

enum FlashOp : uint8_t {
  FLASH_READ,
  FLASH_WRITE,
  FLASH_ERASE,
  FLASH_ID,
  FLASH_MAP,
  FLASH_MAP_PAGES,
  FLASH_UNMAP,
  FLASH_WHERE,
  FLASH_FREE_PAGES
};
struct FlashCall {
  FlashOp op;
  esp_flash_t * chip;
  void * to;
  const void * from;
  uint32_t at, length;
  spi_flash_mmap_memory_t memory;
  const void ** pointer;
  spi_flash_mmap_handle_t * handle;
  esp_err_t result;
};

extern "C" {
esp_err_t __real_esp_flash_read(esp_flash_t *, void *, uint32_t, uint32_t);
esp_err_t __real_esp_flash_write(esp_flash_t *, const void *, uint32_t, uint32_t);
esp_err_t __real_esp_flash_erase_region(esp_flash_t *, uint32_t, uint32_t);
esp_err_t __real_esp_flash_read_id(esp_flash_t *, uint32_t *);
esp_err_t __real_spi_flash_read(size_t, void *, size_t);
esp_err_t __real_spi_flash_write(size_t, const void *, size_t);
esp_err_t __real_spi_flash_erase_range(size_t, size_t);
esp_err_t __real_spi_flash_mmap(size_t, size_t, spi_flash_mmap_memory_t, const void **, spi_flash_mmap_handle_t *);
esp_err_t __real_spi_flash_mmap_pages(const int *, size_t, spi_flash_mmap_memory_t, const void **,
                                      spi_flash_mmap_handle_t *);
void __real_spi_flash_munmap(spi_flash_mmap_handle_t);
size_t __real_spi_flash_cache2phys(const void *);
uint32_t __real_spi_flash_mmap_get_free_pages(spi_flash_mmap_memory_t);
BaseType_t __real_xTaskCreatePinnedToCore(TaskFunction_t, const char *, uint32_t, void *, UBaseType_t, TaskHandle_t *,
                                          BaseType_t);
}

static constexpr uint32_t FLASH_STACK = 2560;
static SemaphoreHandle_t callLock, callReady, callDone;
static FlashCall * volatile call;

static void flashTask(void *) {
  for (;;) {
    xSemaphoreTake(callReady, portMAX_DELAY);
    // its own copy: the one of the caller is in PSRAM, as what it points at
    FlashCall c = *call;
    uint32_t id = 0;
    const void * pointer = nullptr;
    spi_flash_mmap_handle_t handle = 0;
    switch (c.op) {
    case FLASH_READ: c.result = __real_esp_flash_read(c.chip, c.to, c.at, c.length); break;
    case FLASH_WRITE: c.result = __real_esp_flash_write(c.chip, c.from, c.at, c.length); break;
    case FLASH_ERASE: c.result = __real_esp_flash_erase_region(c.chip, c.at, c.length); break;
    case FLASH_ID:
      c.result = __real_esp_flash_read_id(c.chip, &id);
      *(uint32_t *)c.to = id;
      break;
    case FLASH_MAP:
      c.result = __real_spi_flash_mmap(c.at, c.length, c.memory, &pointer, &handle);
      *c.pointer = pointer;
      *c.handle = handle;
      break;
    case FLASH_MAP_PAGES: {
      // the list of pages is read with the PSRAM out of reach
      int * pages = (int *)heap_caps_malloc(c.length * sizeof(int), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      if (pages) memcpy(pages, c.from, c.length * sizeof(int));
      c.result = pages ? __real_spi_flash_mmap_pages(pages, c.length, c.memory, &pointer, &handle) : ESP_ERR_NO_MEM;
      heap_caps_free(pages);
      *c.pointer = pointer;
      *c.handle = handle;
      break;
    }
    case FLASH_WHERE: c.length = __real_spi_flash_cache2phys(c.from); break;
    case FLASH_FREE_PAGES: c.length = __real_spi_flash_mmap_get_free_pages(c.memory); break;
    case FLASH_UNMAP:
      __real_spi_flash_munmap((spi_flash_mmap_handle_t)c.at);
      c.result = ESP_OK;
      break;
    }
    call->result = c.result;
    call->length = c.length;
    xSemaphoreGive(callDone);
  }
}

static esp_err_t ask(FlashCall & c) {
  xSemaphoreTake(callLock, portMAX_DELAY);
  call = &c;
  xSemaphoreGive(callReady);
  xSemaphoreTake(callDone, portMAX_DELAY);
  xSemaphoreGive(callLock);
  return c.result;
}

// In IRAM as the functions they stand before
static inline bool IRAM_ATTR stackInPsram() {
  int here;
  return esp_ptr_external_ram(&here);
}

extern "C" {
esp_err_t IRAM_ATTR __wrap_esp_flash_read(esp_flash_t * chip, void * to, uint32_t at, uint32_t n) {
  if (!stackInPsram()) return __real_esp_flash_read(chip, to, at, n);
  FlashCall c = {};
  c.op = FLASH_READ, c.chip = chip, c.to = to, c.at = at, c.length = n;
  return ask(c);
}
esp_err_t IRAM_ATTR __wrap_esp_flash_write(esp_flash_t * chip, const void * from, uint32_t at, uint32_t n) {
  if (!stackInPsram()) return __real_esp_flash_write(chip, from, at, n);
  FlashCall c = {};
  c.op = FLASH_WRITE, c.chip = chip, c.from = from, c.at = at, c.length = n;
  return ask(c);
}
esp_err_t IRAM_ATTR __wrap_esp_flash_erase_region(esp_flash_t * chip, uint32_t at, uint32_t n) {
  if (!stackInPsram()) return __real_esp_flash_erase_region(chip, at, n);
  FlashCall c = {};
  c.op = FLASH_ERASE, c.chip = chip, c.at = at, c.length = n;
  return ask(c);
}
esp_err_t __wrap_esp_flash_read_id(esp_flash_t * chip, uint32_t * id) {
  if (!stackInPsram()) return __real_esp_flash_read_id(chip, id);
  FlashCall c = {};
  c.op = FLASH_ID, c.chip = chip, c.to = id;
  return ask(c);
}
// The older calls are the same ones on the main chip
esp_err_t IRAM_ATTR __wrap_spi_flash_read(size_t at, void * to, size_t n) {
  return stackInPsram() ? __wrap_esp_flash_read(nullptr, to, at, n) : __real_spi_flash_read(at, to, n);
}
esp_err_t IRAM_ATTR __wrap_spi_flash_write(size_t at, const void * from, size_t n) {
  return stackInPsram() ? __wrap_esp_flash_write(nullptr, from, at, n) : __real_spi_flash_write(at, from, n);
}
esp_err_t IRAM_ATTR __wrap_spi_flash_erase_range(size_t at, size_t n) {
  return stackInPsram() ? __wrap_esp_flash_erase_region(nullptr, at, n) : __real_spi_flash_erase_range(at, n);
}
esp_err_t IRAM_ATTR __wrap_spi_flash_mmap(size_t at, size_t n, spi_flash_mmap_memory_t memory, const void ** pointer,
                                          spi_flash_mmap_handle_t * handle) {
  if (!stackInPsram()) return __real_spi_flash_mmap(at, n, memory, pointer, handle);
  FlashCall c = {};
  c.op = FLASH_MAP, c.at = at, c.length = n, c.memory = memory, c.pointer = pointer, c.handle = handle;
  return ask(c);
}
esp_err_t IRAM_ATTR __wrap_spi_flash_mmap_pages(const int * pages, size_t n, spi_flash_mmap_memory_t memory,
                                                const void ** pointer, spi_flash_mmap_handle_t * handle) {
  if (!stackInPsram()) return __real_spi_flash_mmap_pages(pages, n, memory, pointer, handle);
  FlashCall c = {};
  c.op = FLASH_MAP_PAGES, c.from = pages, c.length = n, c.memory = memory, c.pointer = pointer, c.handle = handle;
  return ask(c);
}
void IRAM_ATTR __wrap_spi_flash_munmap(spi_flash_mmap_handle_t handle) {
  if (!stackInPsram()) return __real_spi_flash_munmap(handle);
  FlashCall c = {};
  c.op = FLASH_UNMAP, c.at = handle;
  ask(c);
}
// Where in the flash the code or data at an address is: which partition runs
size_t __wrap_spi_flash_cache2phys(const void * at) {
  if (!stackInPsram()) return __real_spi_flash_cache2phys(at);
  FlashCall c = {};
  c.op = FLASH_WHERE, c.from = at;
  ask(c);
  return c.length;
}
uint32_t IRAM_ATTR __wrap_spi_flash_mmap_get_free_pages(spi_flash_mmap_memory_t memory) {
  if (!stackInPsram()) return __real_spi_flash_mmap_get_free_pages(memory);
  FlashCall c = {};
  c.op = FLASH_FREE_PAGES, c.memory = memory;
  ask(c);
  return c.length;
}
}

// ---- The tasks

struct BigTask {
  BigTask * next;
  TaskHandle_t handle;
  StaticTask_t * tcb;
  StackType_t * stack;
  bool taken;  // it ends with vTaskDelete()
  volatile bool ended;
};
static std::mutex tasksLock;
static BigTask * tasks;

static bool flashTaskReady() {
  if (callDone) return true;
  callLock = xSemaphoreCreateMutex();
  callReady = xSemaphoreCreateBinary();
  SemaphoreHandle_t done = xSemaphoreCreateBinary();
  if (!callLock || !callReady || !done ||
      __real_xTaskCreatePinnedToCore(flashTask, "flash", FLASH_STACK, nullptr, 10, nullptr, 0) != pdPASS) {
    if (callLock) vSemaphoreDelete(callLock);
    if (callReady) vSemaphoreDelete(callReady);
    if (done) vSemaphoreDelete(done);
    callLock = callReady = nullptr;
    return false;
  }
  callDone = done;
  return true;
}

bool bigStacksInPsram() {
  static int can = -1;
  if (can < 0) {
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    can = chip.revision >= 3 && heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0;
  }
  return can;
}

static void drop(BigTask * t) {
  heap_caps_free(t->tcb);
  heap_caps_free(t->stack);
  heap_caps_free(t);
}

// The ones that ended (suspended, bigStackEnd; or deleted by themselves) go here: a task cannot free the stack it
// runs on
static void collect() {
  for (BigTask ** p = &tasks; *p;) {
    BigTask * t = *p;
    if (t->taken ? eTaskGetState(t->handle) != eDeleted : !t->ended || eTaskGetState(t->handle) != eSuspended) {
      p = &t->next;
      continue;
    }
    *p = t->next;
    vTaskDelay(pdMS_TO_TICKS(t->taken ? 50 : 2));  // off its core for sure, and off the lists of the idle task
    if (!t->taken) vTaskDelete(t->handle);
    drop(t);
  }
}

static TaskHandle_t create(TaskFunction_t f, const char * name, uint32_t bytes, void * arg, UBaseType_t priority,
                           BaseType_t core, bool taken) {
  std::lock_guard<std::mutex> g(tasksLock);
  collect();
  if (!flashTaskReady()) return nullptr;
  BigTask * t = (BigTask *)heap_caps_calloc(1, sizeof(BigTask), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!t) return nullptr;
  t->tcb = (StaticTask_t *)heap_caps_calloc(1, sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  t->stack = (StackType_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!t->tcb || !t->stack) {
    drop(t);
    return nullptr;
  }
  t->taken = taken;
  t->next = tasks;  // in the list before it runs: it may end at once
  tasks = t;
  t->handle = xTaskCreateStaticPinnedToCore(f, name, bytes, arg, priority, t->stack, t->tcb, core);
  return t->handle;
}

bool bigStackTask(TaskFunction_t f, const char * name, uint32_t bytes, void * arg, UBaseType_t priority) {
  if (bigStacksInPsram() && create(f, name, bytes, arg, priority, 0, false)) return true;
  return __real_xTaskCreatePinnedToCore(f, name, bytes, arg, priority, nullptr, 0) == pdPASS;
}

void bigStackEnd() {
  if (stackInPsram()) {
    {
      std::lock_guard<std::mutex> g(tasksLock);
      for (BigTask * t = tasks; t; t = t->next)
        if (t->handle == xTaskGetCurrentTaskHandle()) t->ended = true;
    }
    for (;;) vTaskSuspend(nullptr);
  }
  vTaskDelete(nullptr);
  for (;;) {}
}

// Tasks made as any other that are taken here: the web server and the names on the network, which ESP-IDF makes by
// itself, and Bluetooth (bt.cpp). They end with vTaskDelete().
static bool taken(const char * name) {
  for (auto n : { "httpd", "mdns", "bt" })
    if (strcmp(name, n) == 0) return true;
  return false;
}
extern "C" BaseType_t __wrap_xTaskCreatePinnedToCore(TaskFunction_t f, const char * name, uint32_t bytes, void * arg,
                                                     UBaseType_t priority, TaskHandle_t * handle, BaseType_t core) {
  if (name && taken(name) && bigStacksInPsram()) {
    TaskHandle_t h = create(f, name, bytes, arg, priority, core, true);
    if (h) {
      if (handle) *handle = h;
      return pdPASS;
    }
  }
  return __real_xTaskCreatePinnedToCore(f, name, bytes, arg, priority, handle, core);
}
