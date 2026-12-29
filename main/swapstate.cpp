// What is in the flash: the version loaded, the slots of the boards with more flash, and the files kept of each
// version.
#include <algorithm>
#include <memory>
#include <string.h>
#include <sys/stat.h>

#include "esp_ota_ops.h"
#include "nvs.h"

#include "catalog.h"
#include "customrom.h"
#include "expand.h"
#include "logger.h"
#include "restart.h"
#include "slotstate.h"
#include "store.h"
#include "swapparts.h"

using namespace swapping;

const esp_partition_t * swapping::part(esp_partition_type_t t, esp_partition_subtype_t s, const char * label) {
  return esp_partition_find_first(t, s, label);
}
const esp_partition_t * swapping::nvsPart() {
  return part(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
}
const esp_partition_t * swapping::statePart() {
  return part(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ldrstate");
}
const esp_partition_t * swapping::slot0() {
  return part(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
}

// ---- boards with slots (expand.h): what each one holds (slotstate.h). The emulator of the boot record
// is the one whose settings are in the NVS partition

uint8_t swapping::activeSlot() {
  boot_record_t r;
  return readBootRecord(r) && r.emulator < SLOT_COUNT ? r.emulator : BOOT_NO_SLOT;
}
esp_err_t swapping::setActiveSlot(uint8_t n) {
  boot_record_t r;
  if (readBootRecord(r) && r.emulator == n) return ESP_OK;
  r.emulator = n;
  return writeBootRecord(r);
}

// The copy that counts, or an empty one; at: the sector it is in, -1 if there was none
std::unique_ptr<SlotStates> swapping::readStates(int * at) {
  std::unique_ptr<SlotStates> best(new SlotStates), other(new SlotStates);
  best->clear();
  int found = -1;
  for (int i = 0; i < 2; ++i)
    if (esp_partition_read(statePart(), i * BLK, other.get(), sizeof(SlotStates)) == ESP_OK && other->good() &&
        (found < 0 || other->number > best->number)) {
      std::swap(best, other);
      found = i;
    }
  if (at) *at = found;
  return best;
}
esp_err_t swapping::writeStates(SlotStates & s) {
  int at;
  uint32_t number = readStates(&at)->number;
  s.seal(number + 1);
  uint32_t o = at == 0 ? BLK : 0;
  esp_err_t e = esp_partition_erase_range(statePart(), o, BLK);
  return e != ESP_OK ? e : esp_partition_write(statePart(), o, &s, sizeof(s));
}

void swapping::slotSizes(uint32_t sizes[SLOT_COUNT]) {
  for (int i = 0; i < SLOT_COUNT; ++i) {
    const esp_partition_t * p = slotPartition(i);
    sizes[i] = p ? p->size : 0;
  }
}
// The slots of the loader running and of the one that starts at power on
uint32_t swapping::busySlots() {
  boot_record_t r;
  readBootRecord(r);
  return 1u << runningSlot() | 1u << r.loader;
}

// The biggest place an emulator can go in
const esp_partition_t * swapping::roomFor(std::string const & id) {
  if (!hasSlots()) return slot0();
  uint32_t sizes[SLOT_COUNT];
  slotSizes(sizes);
  return slotPartition(largestSlot(sizes, emulatorKey(id)));
}

// The emulator that starts next; nullptr when it is the loader
const esp_partition_t * swapping::bootEmulator() {
  if (hasSlots()) return slotPartition(activeSlot());
  const esp_partition_t * p = esp_ota_get_boot_partition();
  return p && p->subtype != ESP_PARTITION_SUBTYPE_APP_FACTORY ? p : nullptr;
}

State swapping::stateOf(SlotState const & c) {
  State s = {};
  s.magic = MAGIC;
  s.phase = c.phase == SLOT_EMPTY ? FLASHING : READY;
  strlcpy(s.name, safeId(std::string(c.name, strnlen(c.name, sizeof(c.name)))).c_str(), sizeof(s.name));
  memcpy(s.sha, c.sha, sizeof(s.sha));
  s.srcSize = c.srcSize;
  s.srcMtime = c.srcMtime;
  s.roms = c.roms;
  return s;
}

bool swapping::readState(State & s) {
  if (hasSlots()) {
    uint8_t n = activeSlot();
    if (n == BOOT_NO_SLOT) return false;
    s = stateOf(readStates()->slot[n]);
    return true;
  }
  if (esp_partition_read(statePart(), 0, &s, sizeof(s)) != ESP_OK || s.magic != MAGIC) return false;
  s.name[sizeof(s.name) - 1] = 0;
  strlcpy(s.name, safeId(s.name).c_str(), sizeof(s.name));
  return true;
}
esp_err_t swapping::writeState(State const & s) {
  esp_err_t e = esp_partition_erase_range(statePart(), 0, BLK);
  return e != ESP_OK ? e : esp_partition_write(statePart(), 0, &s, sizeof(s));
}

// What the screen shows of a version id: "espectrum/ESPectrum.1.5.rc6" -> "ESPectrum.1.5.rc6"
std::string swapping::shortName(std::string const & id) { return id.substr(id.find('/') + 1); }

std::string swapping::dataDir(std::string const & id) { return SETTINGS_DIR "/" + id; }
// Remembers the last saved version of each emulator
std::string swapping::lastPath(std::string const & id) { return SETTINGS_DIR "/" + emulatorKey(id) + "/last"; }

// Creates settings/<emulator>/<version>
void swapping::makeDataDir(std::string const & id) {
  mkdir(LOADER_DIR, 0777);
  mkdir(SETTINGS_DIR, 0777);
  mkdir(dataDir(emulatorKey(id)).c_str(), 0777);
  mkdir(dataDir(id).c_str(), 0777);
}

bool swapping::srcInfo(std::string const & path, Info & i) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return false;
  i.srcSize = st.st_size;
  i.srcMtime = st.st_mtime;
  return true;
}

bool swapping::writeText(std::string const & path, std::string const & text) {
  FILE * f = fopen(path.c_str(), "wb");
  if (!f) return false;
  bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
  return (fclose(f) == 0) && ok;
}

std::string swapping::readText(std::string const & path) {
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return "";
  std::string t(LISTING_LINE, 0);
  t.resize(fread(&t[0], 1, t.size(), f));
  fclose(f);
  return t;
}

// The state is only valid if an emulator was booted since the last full flash of the board:
// flashing the loader from USB clears otadata, so the boot partition is the loader again.
bool swapping::readLoaded(State & s) { return readState(s) && s.phase == READY && bootEmulator(); }

std::string loadedId() {
  State s;
  return readLoaded(s) ? s.name : "";
}

CustomRoms swapping::romsFor(Version const & version) {
  return hasCustomRoms(emulatorKey(version.id)) ? loadCustomRoms() : CustomRoms();
}

// The version flashed, from the file as it is now and with these custom ROMs
bool swapping::sameImage(State const & s, Version const & version, Info const & src, CustomRoms const & roms) {
  return version.id == s.name && src.srcSize == s.srcSize && src.srcMtime == s.srcMtime && roms.id == s.roms;
}

// The slot that holds this version as it is on the card, -1 if none; only: that one or none, if not -1
int swapping::slotWith(Version const & version, Info const & src, CustomRoms const & roms, int only) {
  if (!hasSlots()) return -1;
  std::unique_ptr<SlotStates> all = readStates();
  for (int i = 0; i < SLOT_COUNT; ++i)
    if ((only < 0 || i == only) && all->slot[i].phase != SLOT_EMPTY &&
        sameImage(stateOf(all->slot[i]), version, src, roms))
      return i;
  return -1;
}

std::vector<SlotInfo> slotList() {
  std::vector<SlotInfo> list;
  if (!hasSlots()) return list;
  uint32_t sizes[SLOT_COUNT], busy = busySlots();
  slotSizes(sizes);
  std::unique_ptr<SlotStates> all = readStates();
  int active = activeSlot(), spare = chooseSlot(*all, sizes, busy, "", LOADER_ROOM).slot;
  for (int i : slotsInUse(*all, sizes)) {
    SlotState const & c = all->slot[i];
    SlotInfo s = { i, USE_FREE, sizes[i], "" };
    if (busy & 1u << i)
      s.use = USE_LOADER;
    else if (c.phase != SLOT_EMPTY) {
      s.use = c.phase == SLOT_REPLACED ? USE_BEFORE : i == active ? USE_LOADED : USE_FLASHED;
      s.id = stateOf(c).name;
    } else if (i == spare)
      s.use = USE_SPARE;
    list.push_back(s);
  }
  return list;
}

std::vector<std::string> flashedIds() {
  std::vector<std::string> ids;
  for (auto const & s : slotList())
    if (!s.id.empty()) ids.push_back(s.id);
  return ids;
}

bool slotTakes(int slot, std::string const & key) {
  if (!hasSlots()) return false;
  uint32_t sizes[SLOT_COUNT];
  slotSizes(sizes);
  return canPut(*readStates(), sizes, busySlots(), slot, key, 0) == SLOT_FITS;
}

bool canFreeSlot(SlotInfo const & s) { return !s.id.empty(); }

Failure freeSlot(int slot, SwapUi & ui) {
  std::string id;
  for (auto const & s : slotList())
    if (s.n == slot && canFreeSlot(s)) id = s.id;
  if (id.empty()) return fail(S_ERR_SLOT_KEPT, "slot " + std::to_string(slot));
  esp_err_t e = ESP_OK;
  if (slot == activeSlot()) {
    // its settings are only in the NVS partition, which is of nobody afterwards
    State s;
    if (readLoaded(s)) {
      Failure f = saveCurrent(s, ui);
      if (failed(f)) return f;
    }
    e = setActiveSlot(BOOT_NO_SLOT);
    if (e == ESP_OK) remove(NVS_UNDO);
  }
  std::unique_ptr<SlotStates> all = readStates();
  all->slot[slot] = SlotState();
  if (e == ESP_OK) e = writeStates(*all);
  LOG("slot %d emptied, it had %s (0x%x)", slot, id.c_str(), (unsigned)e);
  return e == ESP_OK ? NO_FAILURE : fail(S_ERR_FLASH, e);
}

bool inEmulatorSlot(Version const & version) {
  State s;
  Info src;
  if (hasSlots()) return srcInfo(version.path, src) && slotWith(version, src, romsFor(version), -1) >= 0;
  return readLoaded(s) && srcInfo(version.path, src) && sameImage(s, version, src, romsFor(version));
}
