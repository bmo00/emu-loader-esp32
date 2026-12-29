// What the files that change the emulator share (swap.cpp, swapstate.cpp, swapsettings.cpp and swapupdate.cpp). The
// rest of the loader uses swap.h.
#pragma once
#include <memory>
#include <string>

#include "esp_partition.h"
#include "nvs.h"

#include "binfile.h"
#include "customrom.h"
#include "expand.h"
#include "flashsync.h"
#include "sdcard.h"
#include "slotstate.h"
#include "swap.h"

// CPCESP treats settings without "arch" (the CPC model) as a first start: it saves its defaults
// and stops reading, so everything set by the loader would be lost. The loader then sets "arch" before
// anything else: the last one CPCESP used (any version, in settings/cpcesp/arch), or 6128. CPCESP 1.0
// starts with its preferred model (pref_arch, the 464 until it is changed) whatever "arch" says.
#define CPCESP_ARCH SETTINGS_DIR "/cpcesp/arch"
// The NVS partition before the last change made from the web page (NVS editor)
#define NVS_UNDO LOADER_DIR "/nvs.undo"

namespace swapping {
static constexpr uint32_t BLK = 4096;              // flash sector
static constexpr uint32_t LOADER_ROOM = 0x1D0000;  // the loader has to fit in its partition of 4 MB too

struct State {
  uint32_t magic, phase;
  char name[64];
  uint8_t sha[32];             // hash of the app as it was flashed
  uint32_t srcSize, srcMtime;  // source file, to detect updates
  uint32_t roms;               // CustomRoms::id of the custom ROMs in it
};
static const uint32_t MAGIC = 0x3152444C;  // "LDR1"
enum { FLASHING = 1, READY = 2 };
struct Info {
  uint32_t srcSize, srcMtime;
};

// ---- swap.cpp

static const Failure NO_FAILURE = { S_COUNT, "" };
Failure fail(Str message, std::string const & detail);  // to the log too
Failure fail(Str message, esp_err_t e);
std::string errName(esp_err_t e);
int64_t nowMs();
FlashIo flashOf(const esp_partition_t * p);
Progress progressOf(SwapUi & ui);
void logSync(const char * what, SyncStats const & s, int64_t since);
// The settings of the version loaded to the card, and its firmware if it modified itself
Failure saveCurrent(State const & s, SwapUi & ui);
// Checks that the file holds an app that can be flashed and fits in the partition, before anything is touched. known:
// its fingerprint is the one of a good image, so its checksum is not worked out (a few seconds)
Failure inspect(std::string const & path, std::string const & entry, AppPlace & app, const esp_partition_t * p,
                bool known = false);
Failure flashApp(std::string const & path, std::string const & entry, uint32_t start, uint32_t len, SwapUi & ui,
                 const esp_partition_t * p, uint8_t sha[32], CustomRoms const & roms = CustomRoms(),
                 bool * left = nullptr);
// Releases the keyboard and starts the firmware in the emulator slot (mark: restart.h)
[[noreturn]] void startFirmware(uint32_t mark = 0);

// ---- swapstate.cpp

const esp_partition_t * part(esp_partition_type_t t, esp_partition_subtype_t s, const char * label);
const esp_partition_t * nvsPart();
const esp_partition_t * statePart();
const esp_partition_t * slot0();
// Boards with slots
uint8_t activeSlot();
esp_err_t setActiveSlot(uint8_t n);
std::unique_ptr<SlotStates> readStates(int * at = nullptr);  // at: the sector it is in, -1 if there was none
esp_err_t writeStates(SlotStates & s);
void slotSizes(uint32_t sizes[SLOT_COUNT]);
uint32_t busySlots();  // of the loader running and of the one that starts at power on
int slotWith(Version const & version, Info const & src, CustomRoms const & roms, int only);
const esp_partition_t * roomFor(std::string const & id);  // the biggest place an emulator can go in
const esp_partition_t * bootEmulator();                   // the one that starts next; nullptr when it is the loader
State stateOf(SlotState const & c);
bool readState(State & s);
esp_err_t writeState(State const & s);
bool readLoaded(State & s);  // false too if no emulator was booted since the last full flash of the board
CustomRoms romsFor(Version const & version);
bool sameImage(State const & s, Version const & version, Info const & src, CustomRoms const & roms);
// The files kept of a version
std::string shortName(std::string const & id);
std::string dataDir(std::string const & id);
std::string lastPath(std::string const & id);
void makeDataDir(std::string const & id);
bool srcInfo(std::string const & path, Info & i);
bool writeText(std::string const & path, std::string const & text);
std::string readText(std::string const & path);

// ---- swapsettings.cpp

const char * videoSpace(std::string const & emulator, std::string const & version);
int readVideo(const char * space, nvs_type_t * typeOut = nullptr);  // -1 if missing, -2 on error
std::string readNvsString(const char * space, const char * key);
// The settings of LaunchSettings, written into the NVS partition the emulator will read
void writeSettings(Version const & version, SwapUi & ui, LaunchSettings const & s);
}  // namespace swapping
