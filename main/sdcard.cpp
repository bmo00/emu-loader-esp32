#include "sdcard.h"

#include <atomic>

#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "nvs.h"
#include "nvs_flash.h"
// after ff.h: it uses its types
#include "diskio.h"
#include "diskio_impl.h"
#include "diskio_sdmmc.h"
#include "sdmmc_cmd.h"

#include "cardfile.h"
#include "catalog.h"
#include "fatfree.h"
#include "fatsweep.h"
#include "logger.h"
#include "netmem.h"
#include "store.h"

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

// The card as FatFs uses it, but for the sectors known to have only deleted entries of a folder. The four are
// the functions of ESP-IDF, which does not declare them
extern "C" DRESULT ff_sdmmc_read(BYTE drive, BYTE * to, DWORD sector, UINT count);
extern "C" DRESULT ff_sdmmc_write(BYTE drive, const BYTE * from, DWORD sector, UINT count);
extern "C" DSTATUS ff_sdmmc_status(BYTE drive);
extern "C" DRESULT ff_sdmmc_ioctl(BYTE drive, BYTE command, void * value);

static DeletedSectors * deleted = nullptr;  // with FatFs taken

static DRESULT readCard(BYTE drive, BYTE * to, DWORD sector, UINT count) {
  if (!deleted || count != 1) return ff_sdmmc_read(drive, to, sector, count);
  if (deleted->read(sector, to)) return RES_OK;
  DRESULT r = ff_sdmmc_read(drive, to, sector, count);
  if (r == RES_OK) deleted->wasRead(sector, to);
  return r;
}

static DRESULT writeCard(BYTE drive, const BYTE * from, DWORD sector, UINT count) {
  if (deleted) deleted->written(sector, count);
  DRESULT r = ff_sdmmc_write(drive, from, sector, count);
  if (deleted && count == 1 && r == RES_OK) deleted->wasRead(sector, from);
  return r;
}

static void useSkips() {
  static const ff_diskio_impl_t functions = { ff_sdmmc_status, ff_sdmmc_status, readCard, writeCard, ff_sdmmc_ioctl };
  BYTE drive = ff_diskio_get_pdrv_card(card);
  if (drive < FF_VOLUMES) ff_diskio_register(drive, &functions);
}

void sdSkip(DeletedSectors * known) {
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  if (card && f_getfree("0:", &clusters, &fs) == FR_OK) {
    while (!ff_req_grant(fs->sobj)) {}
    deleted = known;
    ff_rel_grant(fs->sobj);
  } else
    deleted = nullptr;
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
  useSkips();
  miso = misoPin;
  return true;
}

// The volume once sdFindFree() has left it next to free clusters, and where that was when the card was
// unmounted: it is mounted again to change its clock (WiFi), and FatFs would start from what the card says
static FATFS * volatile placed = nullptr;
static DWORD placedAt = 0;

static void placeAgain() {
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  if (!placedAt || f_getfree("0:", &clusters, &fs) != FR_OK || placedAt >= fs->n_fatent) return;
  fs->last_clst = placedAt;
  placed = fs;
}

bool sdMount(int kHz) {
  if (card) return true;
  SmallInternal hold;  // the driver of the SPI bus
  storeFits = sdFits;  // the copies ask before they are written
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
  placeAgain();
  return true;
}

void sdUnmount() {
  if (!card) return;
  if (placed) placedAt = placed->last_clst;
  placed = nullptr;
  esp_vfs_fat_sdcard_unmount(SD_ROOT, card);
  card = nullptr;
}

// That place is also kept from one power on to the next: an emulator can leave in the card one in the middle
// of a full zone. It is only where to start: with another card, or more files, it takes a bit longer
#define PLACE_PARTITION "ldrnvs"
#define PLACE_NAMESPACE "card"
#define PLACE_KEY "free"

static uint32_t placeKept() {
  nvs_handle_t h;
  uint32_t at = 0;
  if (nvs_flash_init_partition(PLACE_PARTITION) != ESP_OK) return 0;
  if (nvs_open_from_partition(PLACE_PARTITION, PLACE_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return 0;
  if (nvs_get_u32(h, PLACE_KEY, &at) != ESP_OK) at = 0;
  nvs_close(h);
  return at;
}

static void keepPlace(uint32_t at) {
  nvs_handle_t h;
  if (nvs_open_from_partition(PLACE_PARTITION, PLACE_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_u32(h, PLACE_KEY, at) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}

void sdFindFree() {
  static constexpr int SECTORS = 8;
  static constexpr uint32_t RUN = 64;  // clusters together: 256 KB with the smallest ones usual
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  if (!card || placed || f_getfree("0:", &clusters, &fs) != FR_OK || fs->fs_type != FS_FAT32) return;
  uint32_t kept = placeKept();
  uint8_t * buffer = cardBuffer(SECTORS * 512);
  if (!buffer) return;
  if (!ff_req_grant(fs->sobj)) {  // the log may be written from another task
    free(buffer);
    return;
  }
  int64_t t = esp_timer_get_time();
  uint32_t from = kept ? kept : fs->last_clst, pieces = 0;
  uint32_t found = fatFindFree<SECTORS>(from, fs->n_fatent, RUN, buffer, [&](uint32_t sector, uint8_t * to) {
    ++pieces;
    return disk_read(fs->pdrv, to, fs->fatbase + sector, SECTORS) == RES_OK;
  });
  // only where FatFs starts looking: it checks that they are free
  if (found) fs->last_clst = found - 1;
  ff_rel_grant(fs->sobj);
  free(buffer);
  if (!found) return;
  placed = fs;
  // the flash is not written for a few clusters: the first piece read next time has them all
  if (found < kept || found - kept > SECTORS * 128 / 2) keepPlace(found);
  if (pieces > 1)
    LOG("free clusters looked for: from %u to %u, %u KB read in %d ms", (unsigned)from, (unsigned)found,
        (unsigned)(pieces * SECTORS / 2), (int)((esp_timer_get_time() - t) / 1000));
}

// Emptying a file to write it again, FatFs goes on from the clusters it had: the next ones may be all used
extern "C" FRESULT __real_f_open(FIL * file, const TCHAR * path, BYTE mode);
extern "C" FRESULT __wrap_f_open(FIL * file, const TCHAR * path, BYTE mode) {
  FATFS * fs = (mode & FA_CREATE_ALWAYS) ? placed : nullptr;
  DWORD before = fs ? fs->last_clst : 0;
  FRESULT r = __real_f_open(file, path, mode);
  if (fs && r == FR_OK && fs->last_clst < before) fs->last_clst = before;
  return r;
}

int sdClockKHz() { return clockKHz; }

int sdMisoPin() { return miso; }

SdCard sdCard() {
  SdCard c = {};
  c.format = "FAT";
  if (!card) return c;
  c.maker = card->cid.mfg_id;
  strlcpy(c.name, card->cid.name, sizeof(c.name));
  c.month = card->cid.date & 15;
  c.year = 2000 + (card->cid.date >> 4 & 255);
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  if (f_getfree("0:", &clusters, &fs) == FR_OK)
    c.format = fs->fs_type == FS_EXFAT ? "exFAT" : fs->fs_type == FS_FAT32 ? "FAT32" : "FAT16";
  return c;
}

uint64_t sdCapacity() { return card ? (uint64_t)card->csd.capacity * card->csd.sector_size : 0; }

// in KB: read from other tasks than the one that asked
static std::atomic<uint32_t> freeKB{ 0 }, totalKB{ 0 };

void sdSpaceKnow(SdSpace const & s) {
  freeKB = (uint32_t)(s.free / 1024);
  totalKB = (uint32_t)(s.total / 1024);
}

static SdSpace askSpace(bool count) {
  FATFS * fs = nullptr;
  DWORD clusters = 0;
  SdSpace s = { 0, 0 };
  if (card && f_getfree("0:", &clusters, &fs) == FR_OK) {
    if (count) {
      fs->free_clst = 0xFFFFFFFF;  // forgotten: FatFs counts them in the FAT
      if (f_getfree("0:", &clusters, &fs) != FR_OK) return sdSpaceKnown();
    }
    uint64_t cluster = (uint64_t)fs->csize * 512;
    s.free = clusters * cluster;
    s.total = (uint64_t)(fs->n_fatent - 2) * cluster;
  }
  sdSpaceKnow(s);
  return s;
}

SdSpace sdSpace() { return askSpace(false); }

SdSpace sdSpaceKnown() { return { (uint64_t)freeKB * 1024, (uint64_t)totalKB * 1024 }; }

bool sdFits(uint64_t bytes) {
  SdSpace s = askSpace(false);
  if (!s.total || bytes <= s.free) return true;
  s = askSpace(true);
  return !s.total || bytes <= s.free;
}

void sdWritable(const char * path) { f_chmod((std::string("0:") + (path + sizeof(SD_ROOT) - 1)).c_str(), 0, AM_RDO); }
