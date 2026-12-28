#include "swap.h"

#include <algorithm>
#include <memory>
#include <new>
#include <string.h>
#include <sys/stat.h>

#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "fabgl.h"
#include "nvs.h"
#include "nvsedit.h"
#include "nvsopen.h"

#include "binfile.h"
#include "board.h"
#include "bt.h"
#include "btshare.h"
#include "cardfile.h"
#include "catalog.h"
#include "customrom.h"
#include "expand.h"
#include "fingerprint.h"
#include "flashsync.h"
#include "input.h"
#include "logger.h"
#include "net_i18n.h"
#include "restart.h"
#include "sdcard.h"
#include "slotstate.h"
#include "stats.h"
#include "store.h"
#include "updateskip.h"
#include "versions.h"
#include "video.h"
#include "zxkeyboard.h"

static constexpr uint32_t BLK = 4096;      // flash sector
static const uint32_t MAGIC = 0x3152444C;  // "LDR1"
enum { FLASHING = 1, READY = 2 };
static constexpr uint32_t LOADER_ROOM = 0x1D0000;  // the loader has to fit in its partition of 4 MB too

struct State {
  uint32_t magic, phase;
  char name[64];
  uint8_t sha[32];             // hash of the app as it was flashed
  uint32_t srcSize, srcMtime;  // source file, to detect updates
  uint32_t roms;               // CustomRoms::id of the custom ROMs in it
};
struct Info {
  uint32_t srcSize, srcMtime;
};

static const Failure NO_FAILURE = { S_COUNT, "" };

static Failure fail(Str message, std::string const & detail) {
  LOG("error: %s (%s)", textOf(message, LANG_EN), detail.c_str());
  return { message, detail };
}
// The image has no table of error names: the code, as in esp_err.h
static std::string errName(esp_err_t e) {
  char t[16];
  snprintf(t, sizeof(t), "0x%x", (unsigned)e);
  return t;
}
static Failure fail(Str message, esp_err_t e) { return fail(message, errName(e)); }

static const esp_partition_t * part(esp_partition_type_t t, esp_partition_subtype_t s, const char * label) {
  return esp_partition_find_first(t, s, label);
}
static const esp_partition_t * nvsPart() {
  return part(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
}
static const esp_partition_t * statePart() {
  return part(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ldrstate");
}
static const esp_partition_t * slot0() {
  return part(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
}

// ---- boards with slots (expand.h): what each one holds (slotstate.h). The emulator of the boot record
// is the one whose settings are in the NVS partition

static uint8_t activeSlot() {
  boot_record_t r;
  return readBootRecord(r) && r.emulator < SLOT_COUNT ? r.emulator : BOOT_NO_SLOT;
}
static esp_err_t setActiveSlot(uint8_t n) {
  boot_record_t r;
  if (readBootRecord(r) && r.emulator == n) return ESP_OK;
  r.emulator = n;
  return writeBootRecord(r);
}

// The copy that counts, or an empty one; at: the sector it is in, -1 if there was none
static std::unique_ptr<SlotStates> readStates(int * at = nullptr) {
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
static esp_err_t writeStates(SlotStates & s) {
  int at;
  uint32_t number = readStates(&at)->number;
  s.seal(number + 1);
  uint32_t o = at == 0 ? BLK : 0;
  esp_err_t e = esp_partition_erase_range(statePart(), o, BLK);
  return e != ESP_OK ? e : esp_partition_write(statePart(), o, &s, sizeof(s));
}

static void slotSizes(uint32_t sizes[SLOT_COUNT]) {
  for (int i = 0; i < SLOT_COUNT; ++i) {
    const esp_partition_t * p = slotPartition(i);
    sizes[i] = p ? p->size : 0;
  }
}
// The slots of the loader running and of the one that starts at power on
static uint32_t busySlots() {
  boot_record_t r;
  readBootRecord(r);
  return 1u << runningSlot() | 1u << r.loader;
}

// The biggest place an emulator can go in
static const esp_partition_t * roomFor(std::string const & id) {
  if (!hasSlots()) return slot0();
  uint32_t sizes[SLOT_COUNT];
  slotSizes(sizes);
  return slotPartition(largestSlot(sizes, emulatorKey(id)));
}

// The emulator that starts next; nullptr when it is the loader
static const esp_partition_t * bootEmulator() {
  if (hasSlots()) return slotPartition(activeSlot());
  const esp_partition_t * p = esp_ota_get_boot_partition();
  return p && p->subtype != ESP_PARTITION_SUBTYPE_APP_FACTORY ? p : nullptr;
}

static State stateOf(SlotState const & c) {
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

static bool readState(State & s) {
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
static esp_err_t writeState(State const & s) {
  esp_err_t e = esp_partition_erase_range(statePart(), 0, BLK);
  return e != ESP_OK ? e : esp_partition_write(statePart(), 0, &s, sizeof(s));
}

// What the screen shows of a version id: "espectrum/ESPectrum.1.5.rc6" -> "ESPectrum.1.5.rc6"
static std::string shortName(std::string const & id) { return id.substr(id.find('/') + 1); }

static std::string dataDir(std::string const & id) { return SETTINGS_DIR "/" + id; }
// Remembers the last saved version of each emulator
static std::string lastPath(std::string const & id) { return SETTINGS_DIR "/" + emulatorKey(id) + "/last"; }

// Creates settings/<emulator>/<version>
static void makeDataDir(std::string const & id) {
  mkdir(LOADER_DIR, 0777);
  mkdir(SETTINGS_DIR, 0777);
  mkdir(dataDir(emulatorKey(id)).c_str(), 0777);
  mkdir(dataDir(id).c_str(), 0777);
}

static bool srcInfo(std::string const & path, Info & i) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return false;
  i.srcSize = st.st_size;
  i.srcMtime = st.st_mtime;
  return true;
}

static bool writeText(std::string const & path, std::string const & text) {
  FILE * f = fopen(path.c_str(), "wb");
  if (!f) return false;
  bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
  return (fclose(f) == 0) && ok;
}

static std::string readText(std::string const & path) {
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return "";
  std::string t(LISTING_LINE, 0);
  t.resize(fread(&t[0], 1, t.size(), f));
  fclose(f);
  return t;
}

// Releases the keyboard and starts the firmware in the emulator slot (mark: restart.h)
[[noreturn]] static void startFirmware(uint32_t mark = 0) {
  zxStop();
  fabgl::PS2Controller::end();
  vTaskDelay(pdMS_TO_TICKS(20));
  restartIntoFirmware(mark);
}

// Tries of the new loader in UPDATE_BIN, "<version> <count>": a version that never comes to install
// itself (it does not start, or fails before copying itself) is given up after MAX_UPDATE_TRIES, so
// every power on does not start it again. Removed when it installs itself.
#define UPDATE_TRIES LOADER_DIR "/update.tries"
// The emulator loaded when an update started (its id): put back once the new loader runs
#define UPDATE_RESTORE LOADER_DIR "/update.restore"
// The NVS partition before the last change made from the web page (NVS editor)
#define NVS_UNDO LOADER_DIR "/nvs.undo"
static constexpr int MAX_UPDATE_TRIES = 2;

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

static int64_t nowMs() { return esp_timer_get_time() / 1000; }

static FlashIo flashOf(const esp_partition_t * p) {
  return {
    p->size,
    [p](uint32_t o, void * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; },
    [p](uint32_t o, uint32_t n) { return esp_partition_erase_range(p, o, n) == ESP_OK; },
    [p](uint32_t o, const void * d, uint32_t n) { return esp_partition_write(p, o, d, n) == ESP_OK; },
  };
}

static void logSync(const char * what, SyncStats const & s, int64_t since) {
  LOG("%s: %u sectors same, %u written, %u block + %u sector erases, %d ms", what, (unsigned)s.same,
      (unsigned)s.written, (unsigned)s.blocksErased, (unsigned)s.sectorsErased, (int)(nowMs() - since));
}

static Progress progressOf(SwapUi & ui) {
  return [&ui](int pc) { ui.progress(pc); };
}

static Failure saved(SaveResult r, std::string const & path, int64_t since) {
  if (r == SAVE_OK || r == SAVE_UNCHANGED) {
    LOG("%s %s in %d ms", path.c_str(), r == SAVE_OK ? "saved" : "unchanged", (int)(nowMs() - since));
    return NO_FAILURE;
  }
  logMemory("save failed");
  std::string file = path.substr(sizeof(SD_ROOT) - 1);
  return fail(r == SAVE_VERIFY_ERROR   ? S_ERR_SDCHECK
              : r == SAVE_SOURCE_ERROR ? S_ERR_READ
              : r == SAVE_NO_SPACE     ? S_ERR_SPACE
                                       : S_ERR_SAVE,
              file);
}

// Where the time of a save goes: the longest wait between two reports of its progress, and from what
// percentage (20 to 70 is the writing, up to 100 the check; after that, the renames)
struct SlowStep {
  int64_t start = nowMs(), last = start;
  int at = 0, longest = 0, longestAt = 0;
  void now(int pc) {
    int64_t t = nowMs();
    if (t - last > longest) {
      longest = (int)(t - last);
      longestAt = at;
    }
    last = t;
    at = pc;
  }
  void log() {
    now(at);
    if (last - start > 2000) LOG("slow save: %d ms of it from %d %%", longest, longestAt);
  }
};

static Failure partToStore(const esp_partition_t * p, uint32_t len, std::string const & path, bool keepPrevious,
                           SwapUi & ui) {
  int64_t t = nowMs();
  Reader read = [p](uint32_t o, uint8_t * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; };
  SlowStep slow;
  SaveResult r = storeSave(path, len, read, keepPrevious, [&ui, &slow](int pc) {
    slow.now(pc);
    ui.progress(pc);
  });
  slow.log();
  return saved(r, path, t);
}

static Failure fileToStore(std::string const & from, uint32_t len, std::string const & path, SwapUi & ui) {
  int64_t t = nowMs();
  CardFile in(from);
  if (!in.isOpen()) return fail(S_ERR_READ, from);
  Reader read = [&in](uint32_t o, uint8_t * d, uint32_t n) { return in.read(o, d, n); };
  SaveResult r = storeSave(path, len, read, true, progressOf(ui));
  in.close();
  return saved(r, path, t);
}

static bool namespaceUsed(const char * space) {
  if (nvsBegin() != ESP_OK) return false;
  nvs_iterator_t it = nvs_entry_find("nvs", space, NVS_TYPE_ANY);
  bool used = it != nullptr;
  if (it) nvs_release_iterator(it);
  nvsEnd();
  return used;
}

// Namespace by version; if it is empty but the other ESPectrum one holds settings, that one.
static const char * videoSpace(std::string const & emulator, std::string const & version) {
  const char * space = emulatorNamespace(emulator.c_str(), version);
  if (space && emulator == "espectrum" && !namespaceUsed(space)) {
    const char * other = strcmp(space, "storage") == 0 ? "espectrum" : "storage";
    if (namespaceUsed(other)) space = other;
  }
  return space;
}

// Reads "videomode" from the emulator settings now in the NVS partition; -1 if missing, -2 on error.
static int readVideo(const char * space, nvs_type_t * typeOut = nullptr) {
  esp_err_t e = nvsBegin();
  if (e != ESP_OK) {
    LOG("video: NVS not usable (%s)", errName(e).c_str());
    return -2;
  }
  int value = -1;
  nvs_type_t type = NVS_TYPE_ANY;
  for (nvs_iterator_t it = nvs_entry_find("nvs", space, NVS_TYPE_ANY); it; it = nvs_entry_next(it)) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    if (strcmp(info.key, "videomode") == 0) {
      type = info.type;
      nvs_release_iterator(it);
      break;
    }
  }
  nvs_handle_t h;
  if (type != NVS_TYPE_ANY && nvs_open_from_partition("nvs", space, NVS_READONLY, &h) == ESP_OK) {
    uint8_t u8;
    int8_t i8;
    if (type == NVS_TYPE_U8 && nvs_get_u8(h, "videomode", &u8) == ESP_OK)
      value = u8;
    else if (type == NVS_TYPE_I8 && nvs_get_i8(h, "videomode", &i8) == ESP_OK)
      value = i8;
    else
      value = -2;
    nvs_close(h);
  }
  nvsEnd();
  if (typeOut) *typeOut = type;
  return value;
}

// A string from the emulator settings now in the NVS partition, empty if missing.
static std::string readNvsString(const char * space, const char * key) {
  std::string value;
  if (nvsBegin() != ESP_OK) return value;
  nvs_handle_t h;
  if (nvs_open_from_partition("nvs", space, NVS_READONLY, &h) == ESP_OK) {
    char text[32];
    size_t len = sizeof(text);
    if (nvs_get_str(h, key, text, &len) == ESP_OK) value = text;
    nvs_close(h);
  }
  nvsEnd();
  return value;
}

// CPCESP treats settings without "arch" (the CPC model) as a first start: it saves its defaults
// and stops reading, so everything set by the loader would be lost. The loader then sets "arch" before
// anything else: the last one CPCESP used (any version, in settings/cpcesp/arch), or 6128. CPCESP 1.0
// starts with its preferred model (pref_arch, the 464 until it is changed) whatever "arch" says.
#define CPCESP_ARCH SETTINGS_DIR "/cpcesp/arch"

// The SHA-256 of an image esp_image_verify has just checked: the one at its end, which it compared with
// what it read. Read again only for an image without one.
static esp_err_t shaOf(const esp_partition_t * p, esp_image_metadata_t const & meta, uint8_t sha[32]) {
  if (!meta.image.hash_appended) return esp_partition_get_sha256(p, sha);
  memcpy(sha, meta.image_digest, 32);
  return ESP_OK;
}

// Saves the NVS and, if the emulator modified itself (update or custom ROM), its app.
static Failure saveCurrent(State const & s, SwapUi & ui) {
  std::string d = dataDir(s.name);
  makeDataDir(s.name);
  LOG("saving settings of %s", s.name);
  ui.step(S_SAVING, shortName(s.name));
  Failure f = partToStore(nvsPart(), nvsPart()->size, d + "/nvs.bin", true, ui);
  if (failed(f)) return f;
  if (!writeText(lastPath(s.name), s.name)) return fail(S_ERR_SAVE, lastPath(s.name));
  // shows in the log whether the emulator kept or changed the video mode it was given
  if (emulatorNamespace(emulatorKey(s.name).c_str(), versionOfId(s.name))) {
    NvsOpen open;
    const char * space = videoSpace(emulatorKey(s.name), versionOfId(s.name));
    nvs_type_t type = NVS_TYPE_ANY;
    int left = readVideo(space, &type);
    LOG("%s left videomode %d (type %d) in %s", s.name, left, (int)type, space);
    if (emulatorKey(s.name) == "cpcesp") {
      std::string arch = readNvsString(space, "arch");
      if (!arch.empty()) writeText(CPCESP_ARCH, arch);
    }
  }
  const esp_partition_t * run = bootEmulator();
  if (!run) return NO_FAILURE;
  esp_partition_pos_t pos = { run->address, run->size };
  esp_image_metadata_t meta;
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta) != ESP_OK) return NO_FAILURE;
  uint8_t sha[32];
  esp_err_t e = shaOf(run, meta, sha);
  if (e != ESP_OK) return fail(S_ERR_VERIFY, e);
  if (memcmp(sha, s.sha, 32) == 0) return NO_FAILURE;
  LOG("the firmware modified itself, saving %u bytes", (unsigned)meta.image_len);
  ui.step(S_SAVING_FW, shortName(s.name));
  f = partToStore(run, meta.image_len, d + "/app.bin", false, ui);
  if (failed(f)) return f;
  Info i = { s.srcSize, s.srcMtime };
  std::string info((const char *)&i, sizeof(i));
  return writeText(d + "/app.info", info) ? NO_FAILURE : fail(S_ERR_SAVE, d + "/app.info");
}

static std::string fileName(std::string const & path, std::string const & entry) {
  std::string const & s = entry.empty() ? path : entry;
  return s.substr(s.rfind('/') + 1);
}

// Checks that the file holds an app that can be flashed and fits in the partition, before anything is touched. known:
// its fingerprint is the one of a good image, so its checksum is not worked out (a few seconds)
static Failure inspect(std::string const & path, std::string const & entry, AppPlace & app, const esp_partition_t * p,
                       bool known = false) {
  BinFile f;
  if (!f.open(path, entry)) return fail(S_ERR_MISSING, fileName(path, entry));
  AppFault fault = findApp(f, app, !known);
  if (fault != APP_GOOD) {
    LOG("%s: %s", fileName(path, entry).c_str(), fault == APP_OTHER_CHIP ? "for another chip" : "not a whole image");
    return fail(S_ERR_IMAGE, fileName(path, entry));
  }
  if (!p) return fail(S_ERR_TOO_BIG, std::to_string(app.length / 1024) + " KB");  // no slot it can go in
  if (app.length > p->size)
    return fail(S_ERR_TOO_BIG, std::to_string(app.length / 1024) + " KB > " + std::to_string(p->size / 1024) + " KB");
  return NO_FAILURE;
}

// The loader is no emulator: in their place it would take itself for its own update, and copy itself over the one that
// started it
static Failure notTheLoader(std::string const & project, SwapUi & ui) {
  if (project != LOADER_PROJECT) return NO_FAILURE;
  LOG("the image is a loader: not flashed as an emulator");
  return fail(S_ERR_COMPAT, std::string(netTextOf(N_IS_LOADER, ui.language())));
}

// Where the image is inside a zip, written once it was flashed and checked: finding it means
// unzipping nearly all of it, and flashing it unzips it again. One line, "<size> <mtime> <start>
// <length> <entry>", with the size and time of the zip.
static std::string zipImagePath(std::string const & id) { return dataDir(id) + "/zip.image"; }

static void rememberZipImage(Version const & v, Info const & src, uint32_t start, uint32_t len) {
  char t[64];
  snprintf(t, sizeof(t), "%u %u %u %u ", (unsigned)src.srcSize, (unsigned)src.srcMtime, (unsigned)start, (unsigned)len);
  writeText(zipImagePath(v.id), t + v.entry);
}

// False if it is not known, or the file is another one: then inspect() looks for it
static bool knownZipImage(Version const & v, Info const & src, AppPlace & app) {
  std::string t = readText(zipImagePath(v.id));
  uint32_t values[4];
  const char * p = t.c_str();
  for (uint32_t & value : values) {
    char * end;
    value = strtoul(p, &end, 10);
    if (end == p || *end != ' ') return false;
    p = end + 1;
  }
  uint32_t from = values[2], length = values[3];
  if (values[0] != src.srcSize || values[1] != src.srcMtime || v.entry != p) return false;
  // it opens, with the memory to unzip it, and an image starts there: nothing is flashed otherwise
  BinFile f;
  uint8_t magic;
  const esp_partition_t * room = roomFor(v.id);
  if (!room || !length || length > room->size || !f.open(v.path, v.entry) || from > f.size() ||
      length > f.size() - from || !f.read(from, &magic, 1) || magic != 0xE9)
    return false;
  app.start = from;
  app.length = length;
  app.project = appProject(f, from);
  return true;
}

// roms: the custom ROMs to put in the image. left: one of them had no place in it.
static Failure flashApp(std::string const & path, std::string const & entry, uint32_t start, uint32_t len, SwapUi & ui,
                        const esp_partition_t * p, uint8_t sha[32], CustomRoms const & roms = CustomRoms(),
                        bool * left = nullptr) {
  BinFile f;
  if (!f.open(path, entry)) return fail(S_ERR_READ, fileName(path, entry));
  int64_t t = nowMs();
  // read forwards only: a zip entry is decompressed once
  Reader source = [&f, start](uint32_t o, uint8_t * d, uint32_t n) { return f.read(start + o, d, n); };
  SyncStats stats;
  SyncResult r;
  bool twice = false;
  if (roms.any()) {
    // the ROMs go in as the image passes; out of the way before the check, which uses the SHA hardware too
    std::unique_ptr<RomPatch> patch(new RomPatch(source, len));
    CardFile files[ROM_SLOTS];
    for (int i = 0; i < ROM_SLOTS; ++i) {
      CustomRom const & rom = roms.rom[i];
      if (rom.name.empty()) continue;
      CardFile & file = files[i];
      if (!file.open(romPath((RomSlot)i, rom.name))) return fail(S_ERR_READ, rom.name);
      patch->set((RomSlot)i, rom.size, [&file](uint32_t o, uint8_t * d, uint32_t n) { return file.read(o, d, n); });
    }
    RomPatch & image = *patch;
    r = flashSync(
        flashOf(p), len, [&image](uint32_t o, uint8_t * d, uint32_t n) { return image.read(o, d, n); }, progressOf(ui),
        stats);
    twice = r == SYNC_OK && image.repeated();
    for (int i = 0; i < ROM_SLOTS; ++i) {
      if (roms.rom[i].name.empty()) continue;
      LOG("custom ROM %s: %s, %s", ROM_SLOT[i].title, roms.rom[i].name.c_str(),
          image.placed((RomSlot)i) ? "flashed" : "no place for it in this version");
      if (left && !image.placed((RomSlot)i)) *left = true;
    }
  } else
    r = flashSync(flashOf(p), len, source, progressOf(ui), stats);
  f.close();
  logSync("flash", stats, t);
  if (twice) {
    LOG("custom ROMs: a mark is twice in the image, flashed without them");
    if (left) *left = true;
    return flashApp(path, entry, start, len, ui, p, sha);
  }
  if (r == SYNC_SOURCE_ERROR) return fail(S_ERR_READ, path);
  if (r != SYNC_OK) return fail(S_ERR_FLASH, std::string("write"));
  t = nowMs();
  esp_partition_pos_t pos = { p->address, p->size };
  esp_image_metadata_t meta;
  esp_err_t e = esp_image_verify(ESP_IMAGE_VERIFY, &pos, &meta);
  LOG("image verified in %d ms", (int)(nowMs() - t));
  if (e == ESP_OK) e = shaOf(p, meta, sha);
  return e == ESP_OK ? NO_FAILURE : fail(S_ERR_VERIFY, e);
}

// Writes the chosen copy to the NVS partition and reads it back. Empty path: empty NVS.
static Failure restoreNvs(std::string const & path, Sum const & sum, SwapUi & ui) {
  const esp_partition_t * p = nvsPart();
  int64_t t = nowMs();
  CardFile f;
  if (!path.empty() && !f.open(path)) return fail(S_ERR_NVS, path);
  // no copy: empty settings, all 0xFF
  Reader source = [&f](uint32_t o, uint8_t * d, uint32_t n) {
    if (!f.isOpen()) {
      memset(d, 0xFF, n);
      return true;
    }
    return f.read(o, d, n);
  };
  SyncStats stats;
  SyncResult r = flashSync(flashOf(p), p->size, source, progressOf(ui), stats);
  f.close();
  logSync("settings", stats, t);
  if (r == SYNC_SOURCE_ERROR) return fail(S_ERR_NVS, path);
  if (r != SYNC_OK) return fail(S_ERR_NVS, std::string("write"));
  if (path.empty()) return NO_FAILURE;
  // the settings as written, read back (a block of memory only while it is read)
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[BLK]);
  if (!buf) return fail(S_ERR_NVS, std::string("memory"));
  uint32_t crc = 0;
  for (uint32_t i = 0; i < p->size; i += BLK) {
    if (esp_partition_read(p, i, buf.get(), BLK) != ESP_OK) return fail(S_ERR_NVS, std::string("read"));
    crc = crc32Update(crc, buf.get(), BLK);
  }
  return crc == sum.crc ? NO_FAILURE : fail(S_ERR_NVS, std::string("CRC"));
}

// The state is only valid if an emulator was booted since the last full flash of the board:
// flashing the loader from USB clears otadata, so the boot partition is the loader again.
static bool readLoaded(State & s) { return readState(s) && s.phase == READY && bootEmulator(); }

std::string loadedId() {
  State s;
  return readLoaded(s) ? s.name : "";
}

static CustomRoms romsFor(Version const & version) {
  return hasCustomRoms(emulatorKey(version.id)) ? loadCustomRoms() : CustomRoms();
}

// The version flashed, from the file as it is now and with these custom ROMs
static bool sameImage(State const & s, Version const & version, Info const & src, CustomRoms const & roms) {
  return version.id == s.name && src.srcSize == s.srcSize && src.srcMtime == s.srcMtime && roms.id == s.roms;
}

// The slot that holds this version as it is on the card, -1 if none; only: that one or none, if not -1
static int slotWith(Version const & version, Info const & src, CustomRoms const & roms, int only) {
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

// CPCESP reads its settings only if they have "arch" (CPCESP_ARCH): written where it is missing, before
// the rest. 0.84 is left alone.
static void seedArch(Version const & version) {
  std::string shown = version.shown();
  if (emulatorKey(version.id) != "cpcesp" || releaseBefore(shown, "0.84.1")) return;
  const char * space = videoSpace("cpcesp", shown);
  if (!space || !readNvsString(space, "arch").empty()) return;
  std::string arch = readText(CPCESP_ARCH);
  if (arch.empty() || arch.size() > 8) arch = "6128";
  if (nvsBegin() != ESP_OK) return;
  nvs_handle_t h;
  esp_err_t e = nvs_open_from_partition("nvs", space, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_str(h, "arch", arch.c_str());
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
  }
  nvsEnd();
  LOG("cpcesp: first start, arch %s so that its settings are read, %s", arch.c_str(), errName(e).c_str());
}

// Writes "videomode" in the emulator settings, now in the NVS partition, and reads it back: the one
// the boot keys mean to the emulator, or else `mode`. False if it could not be set; the NVS is never
// erased here.
static bool syncVideo(Version const & version, int mode, BootKeys keys) {
  std::string const & id = version.id;
  std::string emulator = emulatorKey(id);
  int value = -1, aspect = -1;
  if (keys && emulatorBootKeys(emulator.c_str(), version.shown(), keys, value, aspect))
    LOG("boot keys %d+%c: videomode %d, aspect %d", keys.digit, keys.letter, value, aspect);
  else
    value = emulatorVideoMode(emulator.c_str(), version.shown(), mode);
  const char * space = videoSpace(emulator, version.shown());
  if (value < 0 || !space) return true;  // unknown emulator: nothing to do
  nvs_type_t type;
  int old = readVideo(space, &type);
  LOG("video sync %s: namespace %s, videomode %d (type %d), wanted %d", emulator.c_str(), space, old, (int)type, value);
  if (old == -2) return false;
  // ESPectrum keeps the aspect as the text "true" or "false" (16:9 or 4:3)
  const char * aspectText = aspect < 0 ? nullptr : aspect ? "true" : "false";
  if (aspectText && readNvsString(space, "asp169") == aspectText) aspectText = nullptr;
  if (old == value && !aspectText) return true;
  if (type != NVS_TYPE_ANY && type != NVS_TYPE_U8 && type != NVS_TYPE_I8) return false;
  esp_err_t e = nvsBegin();
  nvs_handle_t h;
  if (e == ESP_OK) {
    e = nvs_open_from_partition("nvs", space, NVS_READWRITE, &h);
    if (e == ESP_OK) {
      e = type == NVS_TYPE_I8 ? nvs_set_i8(h, "videomode", value) : nvs_set_u8(h, "videomode", value);
      if (e == ESP_OK && aspectText) e = nvs_set_str(h, "asp169", aspectText);
      if (e == ESP_OK) e = nvs_commit(h);
      nvs_close(h);
    }
    nvsEnd();
  }
  int now = readVideo(space);
  LOG("video sync %s: %s, read back %d", emulator.c_str(), errName(e).c_str(), now);
  return e == ESP_OK && now == value;
}

// The emulators take a DB9 adapter (ESPjoy or others) or a mouse as their "second PS/2 device"
// (PS2Dev2: 0 none, 1 keyboard / DB9 adapter, 2 mouse). On the TTGO VGA32 and similar boards it is the
// second port; on ESPectrum boards, which have the membrane, the only PS/2 port (there 1 also opens it
// for a PS/2 keyboard). It becomes what the loader found on that port: a mouse 2, a joystick (or on
// ESPectrum boards a keyboard) 1, when it was none or the other one of the two; other values stay.
// With a mouse, the mouse of the emulator is turned on where it was off: ESPectrum from 1.4.pr2
// (Mouse=1, Kempston) and CPCESP from 1.0.rc2, which has the DB9 adapter since then too (mouse=1, AMX).
// MSPX has no mouse.
// The emulators with a hardware reset button (rst_button: the GPIO of the button, 0 none) reset the
// ESP32 after a long press. Set to a pin with nothing on it (GPI34, 36 and 39 have no pull-up) it
// reads as pressed and the board restarts again and again: reset_button_off puts it back to 0. CPCESP
// has it only for the TTGO VGA32 and the Olimex: the button of an ESPectrum+ or a RobGo-RG is always on.
static void syncResetButton(Version const & version) {
  std::string emulator = emulatorKey(version.id);
  const char * space = videoSpace(emulator, version.shown());
  if (!space || nvsBegin() != ESP_OK) return;
  nvs_handle_t h;
  esp_err_t e = nvs_open_from_partition("nvs", space, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    uint8_t old = 0;
    esp_err_t r = nvs_get_u8(h, "rst_button", &old);
    if (r == ESP_OK && old == 0)
      LOG("reset button %s: already off", emulator.c_str());
    else {
      e = nvs_set_u8(h, "rst_button", 0);
      if (e == ESP_OK) e = nvs_commit(h);
      LOG("reset button %s: rst_button %d -> 0, %s", emulator.c_str(), r == ESP_OK ? old : -1, errName(e).c_str());
    }
    nvs_close(h);
  } else
    LOG("reset button %s: %s", emulator.c_str(), errName(e).c_str());
  nvsEnd();
}

// What the emulators find at their first start after they are flashed: the board they run on (Board,
// u8: 0 TTGO VGA32, 1 Olimex, 2 ESPectrum without PSRAM, 3 with it, 4 ESPectrum+ in the versions that
// read its keyboard, 5 RobGo-RG, 6 RobGo-RG+), in ESPectrum and MSPX the size of the PSRAM too
// (psram_size, u16, KB), and what goes with the board. Read in their images:
// - ESPectrum 1.4.pr6 to 1.5.rc5 (Board; psram_size from 1.4.pr6.11) and MSPX look at it only while
//   they show their start message (StartMsg): without it they stay a TTGO VGA32 with no PSRAM (an
//   ESPectrum board starts with a picture out of sync). For ESPectrum boards they set the second PS/2
//   device (PS2Dev2 1), and for the ESPectrum+ the reset button (rst_button GPI34), the audio input
//   (AudioInGPIO GPI36) and, ESPectrum 1.5, its AY chip (ayConfig 1).
// - ESPectrum from 1.5.rc6 and CPCESP from 1.0.rc1 look at it while Board is missing or 255 and ask
//   ("Hardware detected... Correct?"); then they set all of those for the board (0 for the others).
//   ESPectrum measures the PSRAM only with its start message; CPCESP always.
// The loader writes the size of the PSRAM, and the board it found: on ESPectrum boards, which it knows
// for sure (the membrane, the MCP23017), over any other value; elsewhere only where it is missing or 255
// (a RobGo-RG, which it takes for another board, keeps what was chosen in the emulator), or of a board with the
// card on another pin (cardOn35): the settings came in a card used in an ESPectrum+, say, and the emulator found no
// card and restarted. With the board, what the emulator sets for it.
// An Olimex may be a RobGo-RG+, which is told apart only by a device on its second PS/2 port: without one that
// answered on the pins of the Olimex, the emulators that ask are left to ask (Board 255).
// The device found on the second PS/2 port, and reset_button_off, are written after this. Only with board_sync
// (config.h).
static bool cardOn35(int board) { return board == 1 || board == 4 || board == 6; }
static void syncBoard(Version const & version) {
  std::string emulator = emulatorKey(version.id);
  std::string shown = version.shown();
  bool espectrum = emulator == "espectrum", cpcesp = emulator == "cpcesp", mspx = emulator == "mspx";
  if ((espectrum && versionBefore(shown, "1.4.pr6")) || (cpcesp && versionBefore(shown, "1.0.rc1")) ||
      !(espectrum || cpcesp || mspx))
    return;
  // the ones that ask set every value for the board; the others only what the board they found needs
  bool asks = cpcesp || (espectrum && !versionBefore(shown, "1.5.rc6"));
  bool psramKey = mspx || (espectrum && !versionBefore(shown, "1.4.pr6.11"));
  bool ay = cpcesp || (espectrum && !versionBefore(shown, "1.5.pr1"));
  bool mcp = version.features > 0 && (version.features & FEATURE_MCP_KEYBOARD);
  int value = -1;
  bool sure = false;
  switch (hostBoard.board) {
  case BOARD_TTGO_VGA32: value = 0; break;
  case BOARD_OLIMEX: value = asks && !inputPort1Used() ? 255 : 1; break;
  case BOARD_ESPECTRUM:
    value = hostBoard.psramKB > 0 ? 3 : 2;
    sure = true;
    break;
  case BOARD_ESPECTRUM_PLUS:
    value = mcp ? 4 : 3;
    sure = true;
    break;
  default: break;  // RobGo-RG+ and boards not known: the emulator finds or asks
  }
  const char * space = videoSpace(emulator, shown);
  if (!space || nvsBegin() != ESP_OK) return;
  nvs_handle_t h;
  if (nvs_open_from_partition("nvs", space, NVS_READWRITE, &h) == ESP_OK) {
    bool changed = false;
    // the PSRAM, as the emulator measures it (the size of its heap, in KB)
    uint16_t psram = 0, psramNow = hostBoard.psramKB > 0 ? (uint16_t)hostBoard.psramKB : 0;
    esp_err_t r = nvs_get_u16(h, "psram_size", &psram);
    if (psramKey && hostBoard.psramKB >= 0 && (r == ESP_ERR_NVS_NOT_FOUND || (r == ESP_OK && psram != psramNow))) {
      esp_err_t e = nvs_set_u16(h, "psram_size", psramNow);
      changed = changed || e == ESP_OK;
      LOG("board sync %s: psram_size %d -> %u, %s", emulator.c_str(), r == ESP_OK ? psram : -1, psramNow,
          errName(e).c_str());
    }
    uint8_t old = 0;
    r = nvs_get_u8(h, "Board", &old);
    bool none = r == ESP_ERR_NVS_NOT_FOUND || (r == ESP_OK && old == 255);
    bool otherCard = r == ESP_OK && cardOn35(old) != (value == 255 || cardOn35(value));
    if (none && value == 255) {
      LOG("board sync %s: Olimex or RobGo-RG+, the emulator asks", emulator.c_str());
    } else if (value >= 0 && (none || otherCard || (r == ESP_OK && sure && old != value))) {
      esp_err_t e = nvs_set_u8(h, "Board", value);
      changed = changed || e == ESP_OK;
      LOG("board sync %s: Board %d -> %d, %s", emulator.c_str(), r == ESP_OK ? old : -1, value, errName(e).c_str());
      // what the emulator sets with the board it finds
      bool zx = value >= 2 && value <= 4, plus = value == 4;
      auto set = [&](const char * key, int v) {
        nvs_set_u8(h, key, (uint8_t)v);
        LOG("board sync %s: %s %d", emulator.c_str(), key, v);
      };
      bool wasPlus = r == ESP_OK && old == 4;
      if (asks || zx || wasPlus) set("PS2Dev2", zx ? 1 : 0);
      if (asks || plus || wasPlus) {
        set("rst_button", plus && !cpcesp ? 34 : 0);  // fixed in CPCESP, without the setting
        set("AudioInGPIO", plus ? 36 : 0);
        if (ay) set("ayConfig", plus ? 1 : 0);
      }
    }
    if (changed) nvs_commit(h);
    nvs_close(h);
  }
  nvsEnd();
}

// The easter egg of ESPectrum 1.5 and CPCESP 1.0 (typing a word at the end of their credits) is kept as
// egg=1 in their settings: with easter_eggs the loader writes it, in the versions known to have it
// and in any other whose settings hold the key already.
// Writes the u8 setting `key` = value of an emulator: where its settings hold the key already (a
// different value), or where they lack it and `known` says the version has it (read in its image)
static void syncU8(Version const & version, const char * key, uint8_t value, bool known) {
  std::string emulator = emulatorKey(version.id);
  const char * space = videoSpace(emulator, version.shown());
  if (!space || nvsBegin() != ESP_OK) return;
  nvs_handle_t h;
  if (nvs_open_from_partition("nvs", space, NVS_READWRITE, &h) == ESP_OK) {
    uint8_t old = 0;
    esp_err_t r = nvs_get_u8(h, key, &old);
    if (r == ESP_OK ? old != value : r == ESP_ERR_NVS_NOT_FOUND && known) {
      esp_err_t e = nvs_set_u8(h, key, value);
      if (e == ESP_OK) e = nvs_commit(h);
      LOG("%s %s: %d -> %d, %s", emulator.c_str(), key, r == ESP_OK ? old : -1, value, errName(e).c_str());
    }
    nvs_close(h);
  }
  nvsEnd();
}

static void syncEasterEgg(Version const & version) {
  syncU8(version, "egg", 1, emulatorHasEasterEgg(emulatorKey(version.id).c_str(), version.shown()));
}

// Writes the on/off setting `key` of an emulator, kept as the text "true"/"false" or as a number: as the
// emulator wrote it, when only one of the two is there; `asText` when there is none, or both (as
// earlier loaders left 1.5.pr3)
static void syncFlag(Version const & version, const char * key, bool value, bool asText) {
  std::string emulator = emulatorKey(version.id);
  const char * space = videoSpace(emulator, version.shown());
  if (!space || nvsBegin() != ESP_OK) return;
  int texts = 0, numbers = 0;
  for (nvs_iterator_t it = nvs_entry_find("nvs", space, NVS_TYPE_ANY); it; it = nvs_entry_next(it)) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    if (strcmp(info.key, key) != 0) continue;
    if (info.type == NVS_TYPE_STR) ++texts;
    if (info.type == NVS_TYPE_U8) ++numbers;
  }
  bool text = texts && !numbers ? true : numbers && !texts ? false : asText;
  const char * wanted = value ? "true" : "false";
  nvs_handle_t h;
  if (nvs_open_from_partition("nvs", space, NVS_READWRITE, &h) == ESP_OK) {
    bool there = false;  // what is written already says so
    if (texts + numbers == 1) {
      char old[8] = "";
      size_t len = sizeof(old);
      uint8_t number = !value;
      there = text ? nvs_get_str(h, key, old, &len) == ESP_OK && strcmp(old, wanted) == 0
                   : nvs_get_u8(h, key, &number) == ESP_OK && (number != 0) == value;
    }
    if (!there) {
      // every copy goes (nvs_erase_key takes one of any type each time), then the one of its type
      for (int i = 0; i < 8 && nvs_erase_key(h, key) == ESP_OK; ++i) continue;
      esp_err_t e = text ? nvs_set_str(h, key, wanted) : nvs_set_u8(h, key, value);
      if (e == ESP_OK) e = nvs_commit(h);
      LOG("%s %s: %d as text and %d as number before, now %s as %s, %s", emulator.c_str(), key, texts, numbers, wanted,
          text ? "text" : "number", errName(e).c_str());
    }
    nvs_close(h);
  }
  nvsEnd();
}

// The start message of the emulators (logo, Patreon link and a countdown of some seconds), shown until
// it is seen once: StartMsg off. ESPectrum has it from 1.2, CPCESP and MSPX in all their versions. Each
// version keeps it its own way: ESPectrum 1.2 to 1.5.pr3 as the text "true"/"false" (in "storage" up
// to 1.4, in "espectrum" from 1.5), 1.5 as a number; CPCESP 1.0 as text (in "cpcesp") and MSPX 0.1 as a
// number (in "espectrum"), both read in their images. The type is the one the emulator wrote, when it
// wrote one, and only one is left; with none written yet, the one of the emulator. MSPX also shows the
// message, with a shorter countdown, at one start in 32 whatever its setting (esp_random() & 31 == 0):
// that cannot be turned off from outside.
static void syncStartMsg(Version const & version) {
  std::string emulator = emulatorKey(version.id);
  bool espectrum = emulator == "espectrum";
  if (espectrum && versionBefore(version.shown(), "1.2")) return;
  bool text = espectrum ? versionBefore(version.shown(), "1.5.pr4") : emulator == "cpcesp";
  syncFlag(version, "StartMsg", false, text);
}

// The audio input of the emulators (tapes from a player): its GPIO (AudioInGPIO, 0 none), and with
// audio_on that they listen to it from their start (AudioInMode); without it, that is left as it is
// (Shift+F2 in them). On a board with the socket its GPIO, where the emulator has none; on the others the
// one chosen (audio_in). Not over a pin the emulator uses: its reset button, or its second PS/2 device.
static void syncAudioInput(Version const & version, LaunchSettings const & s) {
  std::string emulator = emulatorKey(version.id);
  AudioInput kind = emulatorAudioInput(emulator.c_str(), version.shown());
  int fixed = audioInputPin(hostBoard.board), pin = fixed ? (s.boardSync || s.audioOn ? fixed : 0) : s.audioIn;
  const char * space = videoSpace(emulator, version.shown());
  if (kind == AUDIO_INPUT_NONE || !pin || !space || nvsBegin() != ESP_OK) return;
  bool busy = false;
  nvs_handle_t h;
  if (nvs_open_from_partition("nvs", space, NVS_READWRITE, &h) == ESP_OK) {
    uint8_t old = 0, button = 0, second = 0;
    nvs_get_u8(h, "AudioInGPIO", &old);
    nvs_get_u8(h, "rst_button", &button);
    nvs_get_u8(h, "PS2Dev2", &second);
    busy = !fixed && (button == pin || (second && (pin == 26 || pin == 27)));
    if (busy)
      LOG("audio input %s: GPIO %d is in use (rst_button %d, PS2Dev2 %d)", emulator.c_str(), pin, button, second);
    else if (fixed ? old == 0 : old != pin) {
      esp_err_t e = nvs_set_u8(h, "AudioInGPIO", pin);
      if (e == ESP_OK) e = nvs_commit(h);
      LOG("audio input %s: AudioInGPIO %d -> %d, %s", emulator.c_str(), old, pin, errName(e).c_str());
    }
    nvs_close(h);
  }
  nvsEnd();
  if (s.audioOn && !busy) syncFlag(version, "AudioInMode", true, kind == AUDIO_INPUT_TEXT);
}

// csync: the sync of the emulator in its CRT modes, both pulses on the HSync pin (SCART)
static void syncCompositeSync(Version const & version, bool on) {
  syncU8(version, "csync", on, emulatorHasCompositeSync(emulatorKey(version.id).c_str(), version.shown()));
}

// The mouse setting of an emulator version: nullptr if it has none
static const char * mouseKey(std::string const & emulator, std::string const & version) {
  if (emulator == "espectrum") return versionBefore(version, "1.4.pr2") ? nullptr : "Mouse";
  if (emulator == "cpcesp") return "mouse";  // with the DB9 adapter (FEATURE_DB9_ADAPTER), from 1.0.rc2
  return nullptr;
}

static void syncSecondPs2(Version const & version) {
  std::string emulator = emulatorKey(version.id);
  // ESPectrum always (images not read yet included); CPCESP from 1.0.rc2 and MSPX from 0.1 have the
  // same setting, found in their image
  if (emulator != "espectrum" && !(version.features > 0 && (version.features & FEATURE_DB9_ADAPTER))) return;
  int port = hostBoard.zxBoard ? 1 : 2;  // the bit of the port the emulators use
  const char * mouse = (inputMousePorts() & port) ? mouseKey(emulator, version.shown()) : nullptr;
  bool joystick = hostBoard.zxBoard ? (inputPadPorts() & 1) || inputKeyboard() : (inputPadPorts() & 2) != 0;
  if (!mouse && !joystick) return;
  uint8_t wanted = mouse ? 2 : 1;
  const char * space = videoSpace(emulator, version.shown());
  if (!space || nvsBegin() != ESP_OK) return;
  nvs_handle_t h;
  esp_err_t e = nvs_open_from_partition("nvs", space, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    uint8_t old = 0;
    esp_err_t r = nvs_get_u8(h, "PS2Dev2", &old);
    if (r == ESP_ERR_NVS_NOT_FOUND || (r == ESP_OK && (old == 0 || old == 3 - wanted))) {
      e = nvs_set_u8(h, "PS2Dev2", wanted);
      if (e == ESP_OK) e = nvs_commit(h);
      LOG("second PS/2 sync %s: PS2Dev2 %d -> %d (%s), %s", emulator.c_str(), r == ESP_OK ? old : -1, wanted,
          mouse ? "mouse" : "joystick", errName(e).c_str());
    } else
      LOG("second PS/2 sync %s: PS2Dev2 is %d, left as it is", emulator.c_str(), r == ESP_OK ? old : -1);
    if (mouse) {
      // its mouse on, where it was off (or not written yet): Kempston in ESPectrum, AMX in CPCESP
      r = nvs_get_u8(h, mouse, &old);
      if (r == ESP_ERR_NVS_NOT_FOUND || (r == ESP_OK && old == 0)) {
        e = nvs_set_u8(h, mouse, 1);
        if (e == ESP_OK) e = nvs_commit(h);
        LOG("second PS/2 sync %s: %s %d -> 1, %s", emulator.c_str(), mouse, r == ESP_OK ? old : -1, errName(e).c_str());
      }
    }
    nvs_close(h);
  }
  nvsEnd();
}

Failure resetSettings(Version const & version) {
  std::string nvs = dataDir(version.id) + "/nvs.bin";
  LOG("reset settings of %s", version.id.c_str());
  for (const char * suffix : { "", ".crc", ".prev", ".prev.crc", ".tmp", ".tmp.crc" }) {
    std::string path = nvs + suffix;
    struct stat st;
    if (remove(path.c_str()) != 0 && stat(path.c_str(), &st) == 0) return fail(S_ERR_SAVE, path);
  }
  // if it is the loaded one, its settings are also in the flash and would be saved again
  if (version.id == loadedId()) {
    esp_err_t e = esp_partition_erase_range(nvsPart(), 0, nvsPart()->size);
    if (e != ESP_OK) return fail(S_ERR_NVS, e);
  }
  return NO_FAILURE;
}

const char * emulatorSpace(std::string const & id) {
  if (id.empty()) return nullptr;
  return videoSpace(emulatorKey(id), versionOfId(id));
}

// The pairings to the emulator, when its image has Bluetooth (btshare.h)
static void syncBluetooth(Version const & version) {
  std::string emulator = emulatorKey(version.id);
  int share = btShareWith(emulator, version.features);
  const char * space = videoSpace(emulator, version.shown());
  if (hostBoard.psramKB == 0) {
    if (share != BT_SHARE_NONE) bluetoothOffInEmulator(space);
    bluetoothShareCleared();
    return;
  }
  LOG("bluetooth sync %s: %s", version.id.c_str(),
      share == BT_SHARE_NONE   ? "no Bluetooth in it"
      : share == BT_SHARE_KEYS ? "pairings"
                               : "pairings and slots");
  if (share != BT_SHARE_NONE && space)
    bluetoothShareToEmulator(space, share == BT_SHARE_SLOTS,
                             version.features >= 0 && (version.features & FEATURE_BT_SCAN_BOOT), version.id);
  else
    bluetoothShareCleared();
}

// The settings of LaunchSettings, written into the NVS partition the emulator will read
static void applyPendingEdits(Version const & version);

static void writeSettings(Version const & version, SwapUi & ui, LaunchSettings const & s) {
  int64_t t = nowMs();
  std::unique_ptr<NvsOpen> open(new NvsOpen);
  applyPendingEdits(version);  // the NVS editor first: the options of the loader go over them
  if (s.videoMode >= 0 || s.keys || s.compositeSync >= 0 || s.boardSync || s.joystick || s.resetButtonOff ||
      s.easterEggs || s.startMsgOff || s.audioIn || s.audioOn)
    seedArch(version);
  if ((s.videoMode >= 0 || s.keys) && !syncVideo(version, s.videoMode, s.keys)) ui.notice(S_VIDEO_SYNC_FAIL);
  if (s.compositeSync >= 0) syncCompositeSync(version, s.compositeSync);
  if (s.boardSync) syncBoard(version);
  if (s.joystick) syncSecondPs2(version);
  if (s.resetButtonOff) syncResetButton(version);
  if (s.easterEggs) syncEasterEgg(version);
  if (s.startMsgOff) syncStartMsg(version);
  syncAudioInput(version, s);  // after the pins of the board, the second PS/2 device and the reset button
  // without PSRAM always: the Bluetooth of the emulator goes off there, whatever the options say
  if (s.bluetooth || hostBoard.psramKB == 0)
    syncBluetooth(version);
  else
    bluetoothShareCleared();
  open.reset();
  LOG("settings for the emulator in %d ms", (int)(nowMs() - t));
}

// ESPectrum before 1.4.11 may find a ZX membrane keyboard that is not there (GPIO 34, 35 and 39 high
// when it starts, as an audio input can leave them; 1.4.11 reads them several times) and read 1+Q in
// it: it then saves the VGA mode over the CRT one the loader set. Pressing 3+Q on the PS/2 keyboard
// while it starts wins over that, so it is said before starting it in CRT.
static void warnCrtBootKeys(Version const & version, SwapUi & ui, LaunchSettings const & s) {
  bool crt = s.keys ? s.keys.digit == 3 : s.videoMode >= 0 && isCrtMode(s.videoMode);
  if (!crt || emulatorKey(version.id) != "espectrum" || !versionBefore(version.version, "1.4.11")) return;
  LOG("%s may start in VGA: 3+Q asked for", version.id.c_str());
  ui.notice(S_CRT_PRESS_KEYS);
}

Failure launch(Version const & version, SwapUi & ui, LaunchSettings const & settings, bool startIt) {
  std::string const & name = version.id;
  int64_t started = nowMs();
  LOG("boot %s", name.c_str());
  inputSettle();                     // what is on the PS/2 port is one of the settings
  ui.step(S_WAIT, shortName(name));  // checks and card access below take a moment
  sdFindFree();                      // the settings, the log
  Info src;
  if (!srcInfo(version.path, src)) return fail(S_ERR_MISSING, name);
  if (problem(version) == PROBLEM_PSRAM) {
    // the loader has the marks of an image that needs it, and what is wrong with it is another thing
    BinFile image;
    if (image.open(version.path, version.entry)) {
      Failure loader = notTheLoader(imageProject(image), ui);
      if (failed(loader)) return loader;
    }
    return fail(S_ERR_PSRAM, shortName(name));
  }
  State s;
  bool have = readLoaded(s);
  // the one in the emulator slot, its file and its custom ROMs as they were: started without opening the file (a zip would
  // be unzipped for it)
  CustomRoms roms = romsFor(version);
  bool byHand = settings.slot >= 0 && hasSlots();
  bool inFlash = have && sameImage(s, version, src, roms) && (!byHand || settings.slot == activeSlot());
  int slot = inFlash ? -1
                     : slotWith(version, src, roms,
                                byHand ? settings.slot : -1);  // flashed, but its settings are not in the NVS
  bool flashed = slot >= 0;
  uint32_t evicts = 0;  // the slots of the emulators that are given up
  AppPlace app;
  Failure f = NO_FAILURE;
  if (!inFlash && !flashed) {
    // read again, the file may have been replaced; one the database knows is that same file
    if (!version.dbVersion) version.compat = -1;
    if (layoutBlocked(version))
      return version.compat == COMPAT_SPIFFS ? fail(S_ERR_COMPAT, std::string("SPIFFS"))
                                             : fail(S_ERR_IMAGE, fileName(version.path, version.entry));
    if (version.entry.empty() || !knownZipImage(version, src, app)) {
      f = inspect(version.path, version.entry, app, roomFor(name),
                  version.check == CHECK_OFFICIAL || version.check == CHECK_KNOWN);
      if (failed(f)) return f;
    }
    f = notTheLoader(app.project, ui);
    if (failed(f)) return f;
    if (hasSlots()) {
      uint32_t sizes[SLOT_COUNT];
      slotSizes(sizes);
      std::unique_ptr<SlotStates> all = readStates();
      SlotChoice c;
      if (byHand) {
        SlotFit fit = canPut(*all, sizes, busySlots(), settings.slot, emulatorKey(name), app.length, &c);
        if (fit == SLOT_BUSY || fit == SLOT_LAST) return fail(S_ERR_SLOT_KEPT, "slot " + std::to_string(settings.slot));
      } else
        c = chooseSlot(*all, sizes, busySlots(), emulatorKey(name), app.length);
      if (c.slot < 0) return fail(S_ERR_TOO_BIG, std::to_string(app.length / 1024) + " KB");
      if (c.evicts) {
        std::vector<std::string> names;
        for (int i = 0; i < SLOT_COUNT; ++i)
          if (c.evicts & 1u << i) names.push_back(shortName(stateOf(all->slot[i]).name));
        if (!ui.confirmReplace(names)) return fail(S_CANCELLED, shortName(name));
        evicts = c.evicts;
      }
      slot = c.slot;
    }
  }

  if (inFlash) {
    ui.step(S_STARTING, shortName(name));  // already in the emulator slot
    if (settings.quiet) settings.quiet();
    writeSettings(version, ui, settings);
    if (!startIt) return NO_FAILURE;
    warnCrtBootKeys(version, ui, settings);
    startFirmware();
  }
  const uint32_t nvsSize = nvsPart()->size;
  std::string nvs = dataDir(name) + "/nvs.bin", chosen;
  Sum sum = { 0, 0 };
  Found found = FOUND_NONE;
  // with good settings of its own there is nothing left to ask: Bluetooth stops while the others are saved
  bool early = have && name != s.name && (found = storeFind(nvs, nvsSize, chosen, sum)) == FOUND_CURRENT;
  if (early && settings.quietSoon) settings.quietSoon();
  // if saving fails nothing else is touched
  if (have) {
    f = saveCurrent(s, ui);
    if (failed(f)) {
      if (early && settings.quiet) settings.quiet();
      return f;
    }
  }
  if (!early) found = storeFind(nvs, nvsSize, chosen, sum);

  // first run of this version: offer the settings of the last one used of the same emulator
  std::string last = readText(lastPath(name)), from;
  Sum fromSum;
  // of an older one only: an emulator reads the settings of the versions before it, not those of a
  // later one (ESPectrum 1.5 pr1 with the settings of 1.5 rc5 started without a picture)
  if (found == FOUND_NONE && !last.empty() && last != name &&
      settingsCarryOver(emulatorKey(name), versionOfId(last), version.version)) {
    Found other = storeFind(dataDir(last) + "/nvs.bin", nvsSize, from, fromSum);
    if ((other == FOUND_CURRENT || other == FOUND_PREVIOUS) && ui.confirmCopy(last)) {
      makeDataDir(name);
      ui.step(S_COPYING, std::string(ui.translate(S_FROM)) + " " + shortName(last));
      f = fileToStore(from, fromSum.size, nvs, ui);
      if (failed(f)) return f;
      found = storeFind(nvs, nvsSize, chosen, sum);
      if (found != FOUND_CURRENT) return fail(S_ERR_SDCHECK, name);
    }
  }

  // every choice is made before the flash is touched
  if (found == FOUND_PREVIOUS) {
    LOG("settings of %s are damaged, using the previous copy", name.c_str());
    ui.notice(S_USING_PREV);
  } else if (found == FOUND_DAMAGED) {
    LOG("no good copy of the settings of %s", name.c_str());
    if (!ui.confirm(S_Q_NVS_DAMAGED)) return fail(S_CANCELLED, name);
    chosen.clear();
  } else if (found == FOUND_NONE)
    chosen.clear();

  if (settings.quiet) settings.quiet();

  // use the saved app only if the source file has not changed since
  std::string path = version.path, entry = version.entry;
  Info i;
  std::string info = readText(dataDir(name) + "/app.info");
  if (!flashed && info.size() == sizeof(i)) {
    memcpy(&i, info.data(), sizeof(i));
    if (i.srcSize == src.srcSize && i.srcMtime == src.srcMtime) {
      std::string copy;
      Sum appSum;
      Found a = storeFind(dataDir(name) + "/app.bin", 0, copy, appSum);
      if (a == FOUND_CURRENT || a == FOUND_PREVIOUS) {
        path = copy;
        entry.clear();
        f = inspect(path, entry, app, hasSlots() ? slotPartition(slot) : slot0(), true);  // storeFind read it whole
        if (failed(f)) return f;
      } else if (a == FOUND_DAMAGED) {
        if (!ui.confirm(S_Q_APP_DAMAGED)) return fail(S_CANCELLED, name);
      }
    }
  }

  State n = {};
  n.magic = MAGIC;
  n.phase = FLASHING;
  strlcpy(n.name, name.c_str(), sizeof(n.name));
  n.srcSize = src.srcSize;
  n.srcMtime = src.srcMtime;
  n.roms = roms.id;
  // nothing is saved while in FLASHING state, so a power cut cannot overwrite good copies
  std::unique_ptr<SlotStates> all;
  esp_err_t e;
  if (hasSlots()) {
    all = readStates();
    for (int i = 0; !flashed && i < SLOT_COUNT; ++i)
      if (shareFlash(i, slot)) all->slot[i] = SlotState();  // written over
    e = setActiveSlot(BOOT_NO_SLOT);
    if (e == ESP_OK && !flashed) e = writeStates(*all);
  } else
    e = writeState(n);
  if (e != ESP_OK) return fail(S_ERR_FLASH, e);
  bool romLeft = false;
  if (flashed) {
    LOG("%s is in slot %d already", name.c_str(), slot);
  } else {
    const esp_partition_t * to = hasSlots() ? slotPartition(slot) : slot0();
    LOG("flashing %u KB to %s from %s%s%s", (unsigned)(app.length / 1024), to->label, path.c_str(),
        entry.empty() ? "" : " : ", entry.c_str());
    // what is flashed, and from where: a zip, or the copy saved after the emulator updated itself
    std::string source = shortName(name);
    if (path != version.path)
      source += std::string(" (") + ui.translate(S_SAVED_COPY) + ")";
    else if (!entry.empty())
      source += std::string(", ") + ui.translate(S_FROM) + " " + fileName(path, "");
    ui.step(S_FLASHING, source);
    romLeft = roms.damaged;
    f = flashApp(path, entry, app.start, app.length, ui, to, n.sha, roms, &romLeft);
    if (failed(f)) {
      remove(zipImagePath(name).c_str());  // looked for again the next time, in case it was not there
      return f;
    }
  }
  if (romLeft) ui.notice(S_ROM_LEFT);
  ui.step(chosen.empty() ? S_SETTINGS_EMPTY : S_RESTORING, shortName(name));
  f = restoreNvs(chosen, sum, ui);
  if (failed(f)) return f;
  remove(NVS_UNDO);  // the copy kept by the NVS editor was of the settings of the previous one
  writeSettings(version, ui, settings);
  // the file it came from, so a loader update can put it back without reading the whole card
  makeDataDir(name);
  writeText(dataDir(name) + "/source", version.path);
  if (!flashed && !entry.empty()) rememberZipImage(version, src, app.start, app.length);
  if (hasSlots()) {
    SlotState & c = all->slot[slot];
    if (!flashed) {
      strlcpy(c.name, n.name, sizeof(c.name));
      memcpy(c.sha, n.sha, sizeof(c.sha));
      c.srcSize = n.srcSize;
      c.srcMtime = n.srcMtime;
      c.roms = n.roms;
    }
    for (int i = 0; i < SLOT_COUNT; ++i)
      if (evicts & 1u << i && all->slot[i].phase == SLOT_READY) all->slot[i].phase = SLOT_REPLACED;
    slotStarted(*all, slot);
    e = writeStates(*all);
    if (e == ESP_OK) e = setActiveSlot(slot);
  } else {
    n.phase = READY;
    e = writeState(n);
    if (e == ESP_OK) e = esp_ota_set_boot_partition(slot0());
  }
  if (e != ESP_OK) return fail(S_ERR_FLASH, e);
  if (!startIt) {
    LOG("%s flashed, swap took %d ms", name.c_str(), (int)(nowMs() - started));
    return NO_FAILURE;
  }
  LOG("starting %s, swap took %d ms", name.c_str(), (int)(nowMs() - started));
  warnCrtBootKeys(version, ui, settings);
  ui.step(S_STARTING, shortName(name));
  startFirmware();
  return NO_FAILURE;
}

// ---- a new version of the loader, through the emulator slot (swap.h)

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

// ---- NVS editor (web page)

std::string nvsEditsPath(std::string const & id) { return dataDir(id) + "/nvs.edits"; }

bool nvsUndoAvailable() {
  struct stat st;
  return stat(NVS_UNDO, &st) == 0 && (uint32_t)st.st_size == nvsPart()->size;
}

// The partition as it is, before a change from the web page
static bool nvsUndoSave() {
  const esp_partition_t * p = nvsPart();
  FILE * f = fopen(NVS_UNDO ".tmp", "wb");
  if (!f) return false;
  std::unique_ptr<uint8_t[]> buf(new (std::nothrow) uint8_t[4096]);
  bool ok = buf != nullptr;
  for (uint32_t o = 0; ok && o < p->size; o += 4096)
    ok = esp_partition_read(p, o, buf.get(), 4096) == ESP_OK && fwrite(buf.get(), 1, 4096, f) == 4096;
  ok = fclose(f) == 0 && ok;
  remove(NVS_UNDO);
  return ok && rename(NVS_UNDO ".tmp", NVS_UNDO) == 0;
}

bool nvsUndo() {
  if (!nvsUndoAvailable()) return false;
  CardFile f(NVS_UNDO);
  if (!f.isOpen()) return false;
  Reader source = [&f](uint32_t o, uint8_t * d, uint32_t n) { return f.read(o, d, n); };
  SyncStats stats;
  int64_t t = nowMs();
  SyncResult r = flashSync(flashOf(nvsPart()), nvsPart()->size, source, [](int) {}, stats);
  f.close();
  logSync("NVS undo", stats, t);
  if (r != SYNC_OK) return false;
  remove(NVS_UNDO);
  return true;
}

// The type of a key now in the partition, NVS_TYPE_ANY if it is not there
static nvs_type_t typeOf(const char * space, const char * key) {
  nvs_type_t type = NVS_TYPE_ANY;
  for (nvs_iterator_t it = nvs_entry_find("nvs", space, NVS_TYPE_ANY); it; it = nvs_entry_next(it)) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    if (strcmp(info.key, key) == 0) {
      type = info.type;
      nvs_release_iterator(it);
      break;
    }
  }
  return type;
}

// Writes a change into the partition, initialised by the caller
static esp_err_t writeEdit(NvsEdit const & e) {
  nvs_handle_t h;
  esp_err_t err = nvs_open_from_partition("nvs", e.space.c_str(), NVS_READWRITE, &h);
  if (err != ESP_OK) return err;
  const char * key = e.key.c_str();
  static const struct {
    const char * name;
    nvs_type_t type;
  } TYPES[] = { { "u8", NVS_TYPE_U8 },   { "i8", NVS_TYPE_I8 },   { "u16", NVS_TYPE_U16 }, { "i16", NVS_TYPE_I16 },
                { "u32", NVS_TYPE_U32 }, { "i32", NVS_TYPE_I32 }, { "str", NVS_TYPE_STR } };
  nvs_type_t wanted = NVS_TYPE_ANY;
  for (auto const & t : TYPES)
    if (e.type == t.name) wanted = t.type;
  nvs_type_t now = typeOf(e.space.c_str(), key);
  // a key of another type is removed first: NVS would keep both
  if (e.erase || (now != NVS_TYPE_ANY && now != wanted)) {
    err = nvs_erase_key(h, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
  }
  if (err == ESP_OK && !e.erase) {
    long long v = atoll(e.value.c_str());
    switch (wanted) {
    case NVS_TYPE_U8: err = nvs_set_u8(h, key, (uint8_t)v); break;
    case NVS_TYPE_I8: err = nvs_set_i8(h, key, (int8_t)v); break;
    case NVS_TYPE_U16: err = nvs_set_u16(h, key, (uint16_t)v); break;
    case NVS_TYPE_I16: err = nvs_set_i16(h, key, (int16_t)v); break;
    case NVS_TYPE_U32: err = nvs_set_u32(h, key, (uint32_t)v); break;
    case NVS_TYPE_I32: err = nvs_set_i32(h, key, (int32_t)v); break;
    case NVS_TYPE_STR: err = nvs_set_str(h, key, e.value.c_str()); break;
    default: err = ESP_ERR_INVALID_ARG;
    }
  }
  if (err == ESP_OK) err = nvs_commit(h);
  nvs_close(h);
  LOG("NVS editor: %s %s/%s %s %s, %s", e.erase ? "erase" : "set", e.space.c_str(), key, e.type.c_str(),
      e.erase ? "" : e.value.c_str(), errName(err).c_str());
  return err;
}

esp_err_t nvsWriteEdits(std::vector<NvsEdit> const & edits) {
  if (!nvsUndoSave()) return ESP_FAIL;
  esp_err_t err = nvsBegin();
  if (err != ESP_OK) return err;
  for (auto const & e : edits)
    if (err == ESP_OK) err = writeEdit(e);
  nvsEnd();
  return err;
}

// The changes left pending for a version, written once its settings are in the partition
static void applyPendingEdits(Version const & version) {
  std::string path = nvsEditsPath(version.id);
  bool noRoom;
  std::vector<NvsEdit> edits = nvsEditsRead(path, &noRoom);
  if (noRoom) LOG("NVS editor: no memory for the changes pending of %s, left for the next time", version.id.c_str());
  if (edits.empty()) return;
  if (nvsBegin() == ESP_OK) {
    for (auto const & e : edits) writeEdit(e);
    nvsEnd();
  }
  remove(path.c_str());
}
