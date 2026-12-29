#include "swap.h"

#include <memory>
#include <new>
#include <string.h>

#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "fabgl.h"
#include "nvs.h"
#include "nvsopen.h"

#include "binfile.h"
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
#include "swapparts.h"
#include "versions.h"
#include "video.h"
#include "zxkeyboard.h"

using namespace swapping;

Failure swapping::fail(Str message, std::string const & detail) {
  LOG("error: %s (%s)", textOf(message, LANG_EN), detail.c_str());
  return { message, detail };
}
// The image has no table of error names: the code, as in esp_err.h
std::string swapping::errName(esp_err_t e) {
  char t[16];
  snprintf(t, sizeof(t), "0x%x", (unsigned)e);
  return t;
}
Failure swapping::fail(Str message, esp_err_t e) { return fail(message, errName(e)); }

int64_t swapping::nowMs() { return esp_timer_get_time() / 1000; }

FlashIo swapping::flashOf(const esp_partition_t * p) {
  return {
    p->size,
    [p](uint32_t o, void * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; },
    [p](uint32_t o, uint32_t n) { return esp_partition_erase_range(p, o, n) == ESP_OK; },
    [p](uint32_t o, const void * d, uint32_t n) { return esp_partition_write(p, o, d, n) == ESP_OK; },
  };
}

void swapping::logSync(const char * what, SyncStats const & s, int64_t since) {
  LOG("%s: %u sectors same, %u written, %u block + %u sector erases, %d ms", what, (unsigned)s.same,
      (unsigned)s.written, (unsigned)s.blocksErased, (unsigned)s.sectorsErased, (int)(nowMs() - since));
}

Progress swapping::progressOf(SwapUi & ui) {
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

// The SHA-256 of an image esp_image_verify has just checked: the one at its end, which it compared with
// what it read. Read again only for an image without one.
static esp_err_t shaOf(const esp_partition_t * p, esp_image_metadata_t const & meta, uint8_t sha[32]) {
  if (!meta.image.hash_appended) return esp_partition_get_sha256(p, sha);
  memcpy(sha, meta.image_digest, 32);
  return ESP_OK;
}

// Saves the NVS and, if the emulator modified itself (update or custom ROM), its app.
Failure swapping::saveCurrent(State const & s, SwapUi & ui) {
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

// Releases the keyboard and starts the firmware in the emulator slot (mark: restart.h)
void swapping::startFirmware(uint32_t mark) {
  zxStop();
  fabgl::PS2Controller::end();
  vTaskDelay(pdMS_TO_TICKS(20));
  restartIntoFirmware(mark);
}

static std::string fileName(std::string const & path, std::string const & entry) {
  std::string const & s = entry.empty() ? path : entry;
  return s.substr(s.rfind('/') + 1);
}

// Checks that the file holds an app that can be flashed and fits in the partition, before anything is touched. known:
// its fingerprint is the one of a good image, so its checksum is not worked out (a few seconds)
Failure swapping::inspect(std::string const & path, std::string const & entry, AppPlace & app,
                          const esp_partition_t * p, bool known) {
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
Failure swapping::flashApp(std::string const & path, std::string const & entry, uint32_t start, uint32_t len,
                           SwapUi & ui, const esp_partition_t * p, uint8_t sha[32], CustomRoms const & roms,
                           bool * left) {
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
