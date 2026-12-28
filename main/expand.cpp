#include "expand.h"

#include <functional>
#include <memory>
#include <new>
#include <string.h>
#include <sys/stat.h>

#include "esp_attr.h"
#include "esp_flash.h"
#include "esp_ota_ops.h"
#include "esp_rom_md5.h"
#include "miniz.h"

#include "flashsync.h"
#include "logger.h"
#include "restart.h"
#include "sha256.h"
#include "slots.h"
#include "store.h"

static constexpr uint32_t MB = 1024 * 1024, SECTOR = 4096;
static constexpr uint32_t BOOT_AT = 0x1000, TABLE_AT = 0x8000, BOOT_MAX = TABLE_AT - BOOT_AT;
static constexpr uint32_t DATA_AT = 0x3F0000, DATA_SIZE = 0x10000;  // ldrstate and ldrnvs in the table of 4 MB
#define SLOTS_NO LOADER_DIR "/slots.no"                             // the user said no
#define SLOTS_ASK LOADER_DIR "/slots.ask"                           // chosen in the options
#define FLASH_COPY LOADER_DIR "/flash-start.bin"                    // the bootloader and the table before

extern const uint8_t bootZ[] asm("_binary_bootloader_z_start");
extern const uint8_t bootZEnd[] asm("_binary_bootloader_z_end");

static Failure fail(Str message, const char * detail) {
  LOG("slots: error: %s", detail);
  return { message, detail };
}

// ---- the slots

static const esp_partition_t * dataPart(int subtype, const char * name) {
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)subtype, name);
}

const esp_partition_t * slotPartition(unsigned n) {
  return n < 16 ? esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(SLOT_SUBTYPE + n), nullptr)
                : nullptr;
}

bool hasSlots() {
  static const bool found = slotPartition(0) != nullptr;
  return found;
}

uint8_t runningSlot() {
  const esp_partition_t * p = esp_ota_get_running_partition();
  return hasSlots() && p ? p->subtype - SLOT_SUBTYPE : BOOT_NO_SLOT;
}

static int readRecords(boot_record_t r[2]) {
  const esp_partition_t * p = dataPart(0x40, "ldrstate");
  if (!p || esp_partition_read(p, BOOT_RECORD_OFFSET, &r[0], sizeof(r[0])) != ESP_OK ||
      esp_partition_read(p, BOOT_RECORD_OFFSET + BOOT_RECORD_SECTOR, &r[1], sizeof(r[1])) != ESP_OK)
    return -1;
  return boot_record_pick(r);
}

bool readBootRecord(boot_record_t & out) {
  boot_record_t r[2];
  int n = readRecords(r);
  if (n >= 0) {
    out = r[n];
    return true;
  }
  out = { BOOT_RECORD_MAGIC, 0, runningSlot(), BOOT_NO_SLOT, BOOT_NO_SLOT, 0, 0 };
  return false;
}

esp_err_t writeBootRecord(boot_record_t r) {
  boot_record_t old[2];
  int n = readRecords(old);
  const esp_partition_t * p = dataPart(0x40, "ldrstate");
  if (!p) return ESP_ERR_NOT_FOUND;
  r.magic = BOOT_RECORD_MAGIC;
  r.number = n < 0 ? 1 : old[n].number + 1;
  r.check = boot_record_check(&r);
  uint32_t at = BOOT_RECORD_OFFSET + (n == 0 ? BOOT_RECORD_SECTOR : 0);
  esp_err_t e = esp_partition_erase_range(p, at, BOOT_RECORD_SECTOR);
  if (e == ESP_OK) e = esp_partition_write(p, at, &r, sizeof(r));
  boot_record_t back;
  if (e == ESP_OK) e = esp_partition_read(p, at, &back, sizeof(back));
  if (e == ESP_OK && memcmp(&back, &r, sizeof(r)) != 0) e = ESP_FAIL;
  LOG("boot record %u: loader in slot %d, trial %d, emulator %d (0x%x)", (unsigned)r.number, r.loader, (int8_t)r.trial,
      (int8_t)r.emulator, (unsigned)e);
  return e;
}

// ---- making them

uint32_t flashChipSize() {
  uint32_t id = 0;
  if (esp_flash_read_id(nullptr, &id) != ESP_OK) return 0;
  uint32_t power = id & 0xFF;
  return power >= 20 && power <= 27 ? 1u << power : 0;
}

// The table is the one of partitions.csv, and this loader runs from its place
static bool tableOf4MB() {
  const esp_partition_t * run = esp_ota_get_running_partition();
  const esp_partition_t * state = dataPart(0x40, "ldrstate");
  const esp_partition_t * nvs = dataPart(ESP_PARTITION_SUBTYPE_DATA_NVS, "ldrnvs");
  return run && run->subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY && run->address == 0x220000 && state &&
         state->address == DATA_AT && nvs && nvs->address == DATA_AT + 0x4000;
}

// Only with 16 MB: the table of 8 MB has not been tried on a board, and a wrong one needs a USB cable
bool canExpand() {
  static const bool more = !hasSlots() && tableOf4MB() && flashChipSize() == 16 * MB;
  return more;
}

bool offerExpand() {
  struct stat st;
  bool asked = remove(SLOTS_ASK) == 0;
  return canExpand() && (asked || stat(SLOTS_NO, &st) != 0);
}

void askSlots() {
  if (FILE * ask = fopen(SLOTS_ASK, "w")) fclose(ask);
}

static bool flashRead(uint32_t at, void * to, uint32_t n) { return esp_flash_read(nullptr, to, at, n) == ESP_OK; }

// A chip with less flash than its id says answers with the same data at more than one address. Only
// reads: a write there would land on the first 4 MB. The bootloader and the table are never blank
static bool memoryIsThere(uint32_t size, uint8_t * a, uint8_t * b) {
  for (uint32_t at : { BOOT_AT, TABLE_AT })
    for (uint32_t high = 4 * MB; high < size; high += 4 * MB) {
      if (!flashRead(at, a, SECTOR) || !flashRead(high + at, b, SECTOR)) return false;
      if (memcmp(a, b, SECTOR) == 0) {
        LOG("slots: 0x%x reads as 0x%x: not %u MB", (unsigned)(high + at), (unsigned)at, (unsigned)(size / MB));
        return false;
      }
    }
  return true;
}

// ESP-IDF refuses writes to the bootloader and to the table. While this object lives, those two are
// allowed, and nothing else that was not
static DRAM_ATTR const esp_flash_os_functions_t * usual;
static DRAM_ATTR esp_flash_os_functions_t allowing;
static IRAM_ATTR esp_err_t guard(void * arg, size_t at, size_t size) {
  if (at >= 0x1000 && at < 0x9000 && size <= 0x9000 - at) return ESP_OK;
  return usual->region_protected(arg, at, size);
}
struct AllowStart {
  AllowStart() {
    usual = esp_flash_default_chip->os_func;
    allowing = *usual;
    allowing.region_protected = guard;
    esp_flash_default_chip->os_func = &allowing;
  }
  ~AllowStart() { esp_flash_default_chip->os_func = usual; }
};

// Writes and reads back; what is already equal is not touched
static bool put(uint32_t at, uint32_t room, const uint8_t * data, uint32_t len) {
  FlashIo io = { room, [at](uint32_t o, void * d, uint32_t n) { return flashRead(at + o, d, n); },
                 [at](uint32_t o, uint32_t n) { return esp_flash_erase_region(nullptr, at + o, n) == ESP_OK; },
                 [at](uint32_t o, const void * d, uint32_t n) {
                   return esp_flash_write(nullptr, d, at + o, n) == ESP_OK;
                 } };
  Reader from = [data](uint32_t o, uint8_t * d, uint32_t n) {
    memcpy(d, data + o, n);
    return true;
  };
  for (int i = 0; i < 3; ++i) {
    SyncStats stats, again;
    if (flashSync(io, len, from, [](int) {}, stats) != SYNC_OK) continue;
    // a second pass that finds every sector equal is the check
    if (flashSync(io, len, from, [](int) {}, again) == SYNC_OK && again.written == 0) return true;
  }
  return false;
}

// The bootloader of this build, for the size of this flash and with the speed of the one it replaces
static std::unique_ptr<uint8_t[]> newBootloader(uint32_t flashSize, uint8_t speed, uint8_t mode, uint32_t & len) {
  std::unique_ptr<uint8_t[]> out(new (std::nothrow) uint8_t[BOOT_MAX]);
  std::unique_ptr<tinfl_decompressor> z(new (std::nothrow) tinfl_decompressor);
  if (!out || !z) return nullptr;
  tinfl_init(z.get());
  size_t in = bootZEnd - bootZ, n = BOOT_MAX;
  if (tinfl_decompress(z.get(), bootZ, &in, out.get(), out.get(), &n,
                       TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != TINFL_STATUS_DONE ||
      n < 1024 || out[0] != 0xE9 || out[23] != 1)
    return nullptr;
  out[2] = mode;
  out[3] = (flashSize == 16 * MB ? 0x40 : 0x30) | (speed & 0x0F);
  Sha256 sha;  // at its end, of all that goes before
  sha.update(out.get(), n - 32);
  sha.final(&out[n - 32]);
  len = n;
  return out;
}

static void md5Of(const uint8_t * data, uint32_t len, uint8_t out[16]) {
  md5_context_t c;
  esp_rom_md5_init(&c);
  esp_rom_md5_update(&c, data, len);
  esp_rom_md5_final(out, &c);
}

static Failure makeSlots(SwapUi & ui, uint32_t size, std::function<Failure()> const & beforeWriting) {
  // everything is ready in memory before anything is written
  std::unique_ptr<uint8_t[]> before(new (std::nothrow) uint8_t[BOOT_MAX]);
  std::unique_ptr<uint8_t[]> data(new (std::nothrow) uint8_t[2 * SECTOR]);
  if (!before || !data) return fail(S_ERR_SLOTS, "memory");
  if (!memoryIsThere(size, data.get(), data.get() + SECTOR)) return fail(S_ERR_SLOTS, "flash size");
  if (!flashRead(BOOT_AT, before.get(), BOOT_MAX) || before[0] != 0xE9) return fail(S_ERR_SLOTS, "bootloader");
  uint32_t bootLen = 0;
  std::unique_ptr<uint8_t[]> boot = newBootloader(size, before[3], before[2], bootLen);
  if (!boot) return fail(S_ERR_SLOTS, "new bootloader");
  std::vector<uint8_t> table = tableImage(slotTable(size), md5Of);

  SaveResult s = storeSave(
      FLASH_COPY, 0x9000, [](uint32_t o, uint8_t * d, uint32_t n) { return flashRead(o, d, n); }, false, [](int) {});
  if (s != SAVE_OK && s != SAVE_UNCHANGED)
    return fail(s == SAVE_NO_SPACE ? S_ERR_SPACE : S_ERR_SAVE, "flash-start.bin");
  Failure f = beforeWriting();
  if (failed(f)) return f;

  // the data of the loader, at the end of the flash: nothing uses that place yet
  ui.step(S_SLOTS_MAKING, ui.translate(S_UPD_KEEP_ON));
  uint32_t end = size - DATA_SIZE;
  for (uint32_t o = 0; o < DATA_SIZE; o += SECTOR) {
    bool record = o >= BOOT_RECORD_OFFSET && o < BOOT_RECORD_OFFSET + 2 * BOOT_RECORD_SECTOR;
    if (record)
      memset(data.get(), 0xFF, SECTOR);
    else if (!flashRead(DATA_AT + o, data.get(), SECTOR))
      return fail(S_ERR_SLOTS, "read");
    if (o == BOOT_RECORD_OFFSET) {
      boot_record_t r = { BOOT_RECORD_MAGIC, 1, 1, BOOT_NO_SLOT, BOOT_NO_SLOT, 0, 0 };
      r.check = boot_record_check(&r);
      memcpy(data.get(), &r, sizeof(r));
    }
    if (!put(end + o, SECTOR, data.get(), SECTOR)) return fail(S_ERR_SLOTS, "data");
    ui.progress((o + SECTOR) * 90 / DATA_SIZE);
  }

  // The new bootloader starts the old table too, so between the two the board works. A write that
  // fails is undone; only a power cut during one of them needs the USB
  AllowStart allowed;
  LOG("slots: bootloader, %u bytes", (unsigned)bootLen);
  if (!put(BOOT_AT, BOOT_MAX, boot.get(), bootLen)) {
    bool back = put(BOOT_AT, BOOT_MAX, before.get(), BOOT_MAX);
    return fail(S_ERR_SLOTS, back ? "write, undone" : "write, NOT undone");
  }
  ui.progress(95);
  if (!flashRead(TABLE_AT, data.get(), SECTOR)) return fail(S_ERR_SLOTS, "read table");
  if (!put(TABLE_AT, SECTOR, table.data(), table.size())) {
    bool back = put(TABLE_AT, SECTOR, data.get(), SECTOR);
    return fail(S_ERR_SLOTS, back ? "table, undone" : "table, NOT undone");
  }
  ui.progress(100);
  return { S_COUNT, "" };
}

Failure expand(SwapUi & ui, std::function<Failure()> const & beforeWriting) {
  uint32_t size = flashChipSize();
  LOG("slots: %u MB of flash, the table uses 4", (unsigned)(size / MB));
  if (!ui.confirm(S_Q_SLOTS)) {
    LOG("slots: not wanted");
    if (FILE * no = fopen(SLOTS_NO, "w")) fclose(no);
    return { S_COUNT, "" };
  }
  // ESP-IDF keeps to the size in the header of the bootloader, 4 MB, until the next start
  uint32_t was = esp_flash_default_chip->size;
  esp_flash_default_chip->size = size;
  Failure f = makeSlots(ui, size, beforeWriting);
  if (failed(f)) {
    esp_flash_default_chip->size = was;
    return f;
  }
  LOG("slots: ready, restarting");
  restartToMenu();
}
