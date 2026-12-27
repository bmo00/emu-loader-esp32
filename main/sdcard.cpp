#include "sdcard.h"

#include <atomic>

#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "sdmmc_cmd.h"

#include "catalog.h"
#include "netmem.h"

// SD pins: MISO depends on the board
static const gpio_num_t MISO_PINS[] = { GPIO_NUM_2, GPIO_NUM_35 };
#define PIN_MOSI GPIO_NUM_12
#define PIN_CLK GPIO_NUM_14
#define PIN_CS GPIO_NUM_13

static sdmmc_card_t * card = nullptr;
static sdmmc_host_t host = SDSPI_HOST_DEFAULT();
static bool busReady = false;
static int clockKHz = 0;
static int miso = -1;  // pin that worked

static bool busOn(gpio_num_t misoPin) {
  if (busReady) spi_bus_free((spi_host_device_t)host.slot);
  busReady = false;
  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_MOSI;
  bus.miso_io_num = misoPin;
  bus.sclk_io_num = PIN_CLK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 4096;
  esp_err_t e = spi_bus_initialize((spi_host_device_t)host.slot, &bus, 2);
  busReady = e == ESP_OK;
  return busReady;
}

static bool mountOn(gpio_num_t misoPin) {
  if ((miso != misoPin || !busReady) && !busOn(misoPin)) return false;
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = PIN_CS;
  slot.host_id = (spi_host_device_t)host.slot;
  esp_vfs_fat_sdmmc_mount_config_t mount = {};
  mount.format_if_mount_failed = false;
  mount.max_files = 4;
  mount.allocation_unit_size = 16 * 1024;
  if (esp_vfs_fat_sdspi_mount(SD_ROOT, &host, &slot, &mount, &card) != ESP_OK) {
    card = nullptr;
    return false;
  }
  miso = misoPin;
  return true;
}

bool sdMount(int kHz) {
  if (card) return true;
  SmallInternal hold;  // the driver of the SPI bus
  host.slot = HSPI_HOST;
  host.max_freq_khz = kHz;
  bool ok = false;
  if (miso >= 0)
    ok = mountOn((gpio_num_t)miso);
  else
    for (auto p : MISO_PINS)
      if ((ok = mountOn(p))) break;
  if (!ok) return false;
  // the card may report a lower limit than ours
  clockKHz = card->max_freq_khz && card->max_freq_khz < kHz ? card->max_freq_khz : kHz;
  host.set_card_clk(host.slot, clockKHz);
  return true;
}

void sdUnmount() {
  if (!card) return;
  esp_vfs_fat_sdcard_unmount(SD_ROOT, card);
  card = nullptr;
}

int sdClockKHz() { return clockKHz; }

int sdMisoPin() { return miso; }

uint64_t sdCapacity() { return card ? (uint64_t)card->csd.capacity * card->csd.sector_size : 0; }

// in KB: read from other tasks than the one that asked
static std::atomic<uint32_t> freeKB{ 0 }, totalKB{ 0 };

void sdSpaceKnow(SdSpace const & s) {
  freeKB = (uint32_t)(s.free / 1024);
  totalKB = (uint32_t)(s.total / 1024);
}

SdSpace sdSpace() {
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  SdSpace s = { 0, 0 };
  if (card && f_getfree("0:", &clusters, &fs) == FR_OK) {
    uint64_t cluster = (uint64_t)fs->csize * 512;
    s.free = clusters * cluster;
    s.total = (uint64_t)(fs->n_fatent - 2) * cluster;
  }
  sdSpaceKnow(s);
  return s;
}

SdSpace sdSpaceKnown() { return { (uint64_t)freeKB * 1024, (uint64_t)totalKB * 1024 }; }
