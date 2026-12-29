// A new version of the loader, through the emulator slot or a free one (swap.h).
#include <memory>
#include <string.h>
#include <sys/stat.h>

#include "esp_image_format.h"
#include "esp_ota_ops.h"

#include "binfile.h"
#include "catalog.h"
#include "expand.h"
#include "fingerprint.h"
#include "flashsync.h"
#include "logger.h"
#include "restart.h"
#include "sdcard.h"
#include "slotstate.h"
#include "store.h"
#include "swapparts.h"
#include "updateskip.h"
#include "versions.h"

using namespace swapping;

// Tries of the new loader in UPDATE_BIN, "<version> <count>": a version that never comes to install
// itself (it does not start, or fails before copying itself) is given up after MAX_UPDATE_TRIES, so
// every power on does not start it again. Removed when it installs itself.
#define UPDATE_TRIES LOADER_DIR "/update.tries"
static constexpr int MAX_UPDATE_TRIES = 2;
// The emulator loaded when an update started (its id): put back once the new loader runs
#define UPDATE_RESTORE LOADER_DIR "/update.restore"

static int updateTries(const char * version) {
  std::string t = readText(UPDATE_TRIES);
  size_t space = t.find(' ');
  return space != std::string::npos && t.substr(0, space) == version ? atoi(t.c_str() + space + 1) : 0;
}

// False if the card did not keep it
static bool setUpdateTries(const char * version, int count) {
  char t[64];
  snprintf(t, sizeof(t), "%s %d", version, count);
  return writeText(UPDATE_TRIES, t) && updateTries(version) == count;
}

// An UPDATE_BIN that is still there although it is done with (updateskip.h)
#define UPDATE_SKIP LOADER_DIR "/update.skip"

static bool updateWaiting() {
  struct stat st;
  if (stat(UPDATE_BIN, &st) == 0) return !updateSkipped(UPDATE_BIN, UPDATE_SKIP);
  remove(UPDATE_SKIP);  // the same file, put there again, is a new one
  return false;
}

// Installed, or never to be: it goes, also with the read-only attribute
static void updateDone() {
  struct stat st;
  sdWritable(UPDATE_BIN);
  if (remove(UPDATE_BIN) != 0 && stat(UPDATE_BIN, &st) == 0)
    LOG("update: update.bin cannot be deleted, %s",
        skipUpdate(UPDATE_BIN, UPDATE_SKIP) ? "ignored from now on" : "nor noted down");
  else
    remove(UPDATE_SKIP);
  remove(UPDATE_TRIES);
}

// Where a new loader ends: its partition or, on a board with slots, the free one. There it is written
// once and stays
static const esp_partition_t * loaderPart() {
  if (hasSlots()) {
    uint32_t sizes[SLOT_COUNT];
    slotSizes(sizes);
    return slotPartition(chooseSlot(*readStates(), sizes, busySlots(), "", LOADER_ROOM).slot);
  }
  return part(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
}

static bool sameBuild(esp_app_desc_t const & a, esp_app_desc_t const & b) {
  return strcmp(a.version, b.version) == 0 && memcmp(a.app_elf_sha256, b.app_elf_sha256, 32) == 0;
}

// Step 2: this is the new version, running from esp0, where the version before left it
static Failure installFromSlot(SwapUi & ui) {
  const esp_partition_t *from = slot0(), *to = loaderPart();
  esp_image_metadata_t meta;
  esp_partition_pos_t pos = { from->address, from->size };
  if (!to || esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta) != ESP_OK || meta.image_len > to->size)
    return fail(S_ERR_IMAGE, std::string("esp0"));
  const char * version = esp_ota_get_app_description()->version;
  LOG("update: copying %s from esp0 to the loader partition, %u KB", version, (unsigned)(meta.image_len / 1024));
  ui.step(S_UPD_STEP2, std::string("v") + version + " · " + ui.translate(S_UPD_KEEP_ON));
  int64_t t = nowMs();
  Reader source = [from](uint32_t o, uint8_t * d, uint32_t n) { return esp_partition_read(from, o, d, n) == ESP_OK; };
  SyncStats stats;
  SyncResult r = flashSync(flashOf(to), meta.image_len, source, progressOf(ui), stats);
  logSync("loader", stats, t);
  if (r != SYNC_OK) return fail(S_ERR_FLASH, std::string("loader"));
  // checks the copy and clears otadata: the loader partition boots, no emulator is selected
  esp_err_t e = esp_ota_set_boot_partition(to);
  if (e != ESP_OK) return fail(S_ERR_VERIFY, e);
  // esp0 keeps the copy: this code runs from it, and ESP-IDF aborts on erasing the app running. Nothing
  // is loaded anyway (the state was erased in step 1) and the next emulator booted overwrites it.
  updateDone();
  bool network = remove(NETWORK_START) == 0;
  LOG("update: %s installed, restarting%s", version, network ? " to the WiFi mode" : "");
  if (network) restartToNetwork();
  restartToMenu();
}

// This loader is a new one, started from its slot to see whether it works
static bool onTrial() {
  boot_record_t r;
  return hasSlots() && readBootRecord(r) && r.trial == runningSlot();
}

// It got here, with the screen and the card: from now on it is the loader, and the slot of the one
// before is free
static Failure confirmTrial() {
  boot_record_t r;
  readBootRecord(r);
  r.loader = r.trial;
  r.trial = BOOT_NO_SLOT;
  esp_err_t e = writeBootRecord(r);
  if (e != ESP_OK) return fail(S_ERR_FLASH, e);
  updateDone();
  LOG("update: %s works, it stays in slot %d", esp_ota_get_app_description()->version, r.loader);
  if (remove(NETWORK_START) == 0) restartToNetwork();
  restartToMenu();
}

bool loaderUpdatePending() {
  if (onTrial()) return true;
  const esp_partition_t * running = esp_ota_get_running_partition();
  return (running && running->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) || updateWaiting();
}

// The emulator loaded gives its place: its settings are saved, and it is noted down to be put back
static Failure setLoadedAside(State const & s, SwapUi & ui) {
  Failure f = saveCurrent(s, ui);
  if (failed(f)) return f;
  FILE * note = fopen(UPDATE_RESTORE, "w");
  if (note) {
    fputs(s.name, note);
    fclose(note);
  }
  esp_err_t e = esp_partition_erase_range(statePart(), 0, BLK);
  return e == ESP_OK ? NO_FAILURE : fail(S_ERR_FLASH, e);
}

Failure offerSlots(SwapUi & ui) {
  return expand(ui, [&ui]() {
    State s;
    return readLoaded(s) ? setLoadedAside(s, ui) : NO_FAILURE;
  });
}

Failure updateLoader(SwapUi & ui) {
  if (onTrial()) return confirmTrial();
  const esp_partition_t * running = esp_ota_get_running_partition();
  if (running && running->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) return installFromSlot(ui);

  // step 1. The description of an app follows its image header and first segment header
  esp_app_desc_t file;
  struct stat st;
  bool there = stat(UPDATE_BIN, &st) == 0 && !updateSkipped(UPDATE_BIN, UPDATE_SKIP), app = false;
  if (there) {
    BinFile f;
    app = f.open(UPDATE_BIN) && f.read(32, &file, sizeof(file)) && file.magic_word == ESP_APP_DESC_MAGIC_WORD;
  }
  // the WiFi mode waits for the board to come back, also when there was nothing to install
  auto nothing = [](Failure const & f) {
    updateDone();
    if (remove(NETWORK_START) == 0 && !failed(f)) restartToNetwork();
    return f;
  };
  if (!there) return nothing(NO_FAILURE);
  const esp_app_desc_t * mine = esp_ota_get_app_description();
  // only loaders of this project (LOADER_PROJECT, LOADER_MIN_VERSION on): others would not find their parts
  if (!app || strcmp(file.project_name, LOADER_PROJECT) != 0 ||
      parseVersion(file.version).release < parseVersion(LOADER_MIN_VERSION).release)
    return nothing(fail(S_ERR_UPDATE, app ? std::string(file.version) : std::string("update.bin")));
  // the versions before the slots do not start with their table
  if (hasSlots() && parseVersion(file.version).release <= parseVersion(LAST_WITHOUT_SLOTS).release)
    return nothing(fail(S_ERR_UPDATE, std::string(file.version)));
  if (sameBuild(*mine, file)) {
    LOG("update: %s is the version running already", file.version);
    return nothing(NO_FAILURE);
  }
  AppPlace place;
  Failure f = inspect(UPDATE_BIN, "", place, loaderPart());  // fits the loader partition, and so esp0
  if (failed(f)) return nothing(f);
  int tries = updateTries(file.version);
  if (tries >= MAX_UPDATE_TRIES) {
    LOG("update: %s did not install itself in %d tries, given up", file.version, tries);
    return nothing(fail(S_ERR_UPDATE_FAILED, std::string(file.version)));
  }
  // without this count it would be flashed at every start, if it never installs itself
  if (!setUpdateTries(file.version, tries + 1)) return nothing(fail(S_ERR_SAVE, std::string("update.tries")));
  LOG("update: %s > %s, %u KB (try %d)", mine->version, file.version, (unsigned)(place.length / 1024), tries + 1);
  std::string versions = std::string(mine->version) + " > " + file.version;
  ui.step(S_UPD_INSTALL, versions + " · " + ui.translate(S_UPD_KEEP_ON));
  // the emulator loaded gives its place: its settings are saved first, and the new loader puts it
  // back when it runs (restoreAfterUpdate)
  State s;
  if (!hasSlots() && readLoaded(s)) {
    f = setLoadedAside(s, ui);
    if (failed(f)) return nothing(f);
    LOG("update: %s saved, put back after the update", s.name);
  }
  ui.step(S_UPD_COPY, versions + " · " + ui.translate(S_UPD_KEEP_ON));
  uint8_t sha[32];
  const esp_partition_t * to = hasSlots() ? loaderPart() : slot0();
  if (!to) return nothing(fail(S_ERR_TOO_BIG, std::to_string(place.length / 1024) + " KB"));
  if (hasSlots()) {  // what the slot held is no more
    std::unique_ptr<SlotStates> all = readStates();
    all->slot[to->subtype - SLOT_SUBTYPE] = SlotState();
    if (writeStates(*all) != ESP_OK) return nothing(fail(S_ERR_FLASH, std::string("state")));
  }
  f = flashApp(UPDATE_BIN, "", place.start, place.length, ui, to, sha);
  if (failed(f)) return nothing(f);
  esp_err_t e;
  if (hasSlots()) {
    boot_record_t r;
    readBootRecord(r);
    r.trial = to->subtype - SLOT_SUBTYPE;
    e = writeBootRecord(r);
  } else
    e = esp_ota_set_boot_partition(to);  // checks the image
  if (e != ESP_OK) return nothing(fail(S_ERR_VERIFY, e));
  LOG("update: starting %s from %s", file.version, to->label);
  startFirmware(LOADER_UPDATE_MAGIC);
}

bool restoreAfterUpdatePending() { return !readText(UPDATE_RESTORE).empty(); }

Failure restoreAfterUpdate(SwapUi & ui, LaunchSettings const & settings) {
  std::string id = readText(UPDATE_RESTORE);
  if (id.empty()) return NO_FAILURE;
  remove(UPDATE_RESTORE);                      // tried once: a failure does not come back at every start
  if (!loadedId().empty()) return NO_FAILURE;  // something else was loaded meanwhile
  // the file it came from (written when it was flashed), else its folder: the whole card takes seconds
  int64_t t = nowMs();
  std::string file = readText(dataDir(id) + "/source");
  std::vector<Emulator> list;
  if (!file.empty()) list.push_back(scanFile(emulatorKey(id), file));
  if (list.empty() || list[0].versions.empty()) list = scanCatalog(emulatorKey(id), id);
  loadFingerprints(list);  // what each image needs: without it, an old layout counts as blocked
  LOG("update: %s found in %d ms", id.c_str(), (int)(nowMs() - t));
  for (auto const & e : list)
    for (auto const & v : e.versions)
      if (v.id == id) {
        LOG("update: putting %s back", id.c_str());
        ui.step(S_UPD_RESTORE, shortName(id));
        return launch(v, ui, settings, false);
      }
  LOG("update: %s is not on the card any more, not put back", id.c_str());
  return NO_FAILURE;
}
