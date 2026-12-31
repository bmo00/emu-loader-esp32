// Firmware swapping: save settings, flash from SD, restore settings.
#pragma once
#include <string>
#include <vector>

#include "esp_err.h"

#include "catalog.h"
#include "i18n.h"
#include "video.h"

struct SwapUi {
  // A step, with a line under it saying what it works on
  virtual void step(Str s, std::string const & detail = "") = 0;
  virtual const char * translate(Str s) = 0;  // in the language of the screen
  virtual Lang language() = 0;
  virtual void progress(int percent) = 0;
  // Asks whether the settings of another version must be copied
  virtual bool confirmCopy(std::string const & fromId) = 0;
  virtual bool confirm(Str question) = 0;
  // Asks whether an emulator gives its slot to the one chosen
  virtual bool confirmReplace(std::vector<std::string> const & names) = 0;
  // Shows a message for a moment
  virtual void notice(Str s) = 0;
};

struct Failure {
  Str message;
  std::string detail;  // file or error code, shown under the message
};
inline bool failed(Failure const & f) { return f.message != S_COUNT; }  // S_COUNT: no error

// Id of the firmware currently in the emulator slot, empty if none
std::string loadedId();

// The slots of a board with more flash (slots.h), for the screen and the web page
enum SlotUse {
  USE_FREE,
  USE_BEFORE,   // a version that gave its place to another: whole, the first to be written over
  USE_FLASHED,  // starts without flashing
  USE_LOADED,   // its settings are the ones in the flash
  USE_LOADER,
  USE_SPARE,  // empty, and the one the next version of the loader goes to
};
struct SlotInfo {
  int n;  // its number
  SlotUse use;
  uint32_t size;
  std::string id;  // of the version, empty for USE_FREE, USE_LOADER and USE_SPARE
};
std::vector<SlotInfo> slotList();       // as they are divided now; empty on a board without slots
std::vector<std::string> flashedIds();  // the versions in them
// Whether the user can put that emulator there, before knowing the size of the image
bool slotTakes(int slot, std::string const & key);
// Empties a slot, any but the one of the loader. The settings of the version loaded are saved first, and
// nothing is emptied if they cannot be
bool canFreeSlot(SlotInfo const & s);
Failure freeSlot(int slot, SwapUi & ui);

// Deletes the saved settings of a version (not a saved firmware).
Failure resetSettings(Version const & version);

// A new version of the loader (UPDATE_BIN) cannot be written over the one running: it goes through
// the emulator slot.
//   1. the version running, from the loader partition (the WiFi mode, or the menu): saves the settings
//      of the emulator loaded, notes it down, flashes UPDATE_BIN into esp0 and starts it from there
//   2. the new version, running from esp0: copies itself to the loader partition, makes it the boot
//      partition again and restarts (to the WiFi mode if NETWORK_START is there)
//   3. at its start, the new version flashes the emulator noted down again (restoreAfterUpdate)
// A power cut during 2 leaves esp0 complete: the bootloader starts it when the loader partition
// does not hold a valid app, and 2 runs again.
// A new version that does not come to step 2 (it does not start) is given up after two tries
// (update.tries); the bootloader also goes back to the loader partition after a few failed starts.
// Call at start-up with the screen ready. Returns when there is nothing to install (no file, the
// same build, or a file that is not a loader for this partition table, which is removed) or on
// failure.
Failure updateLoader(SwapUi & ui);
// A loader update is waiting (update.bin on the card) or half done (this loader runs from esp0): the
// menu does it before reading the card
bool loaderUpdatePending();

// A board with more flash than the table uses (expand.h, canExpand): asks, and makes the slots. The
// emulator loaded is put back after the restart
Failure offerSlots(SwapUi & ui);

// NVS editor of the web page (nvsedit.h). A change to the settings of the emulator loaded, written
// into the NVS partition now; the partition is copied first (nvsUndo puts that copy back).
struct NvsEdit;
esp_err_t nvsWriteEdits(std::vector<NvsEdit> const & edits);
bool nvsUndoAvailable();
bool nvsUndo();
// The settings of the emulator loaded, replaced by a whole copy of the partition on the card (a backup restored).
// The partition is copied first, as for a change
bool nvsReplace(std::string const & file);
// Where the pending changes of the copy saved for a version are kept
std::string nvsEditsPath(std::string const & id);

// What the loader writes into the settings of the emulator before booting it
struct LaunchSettings {
  int videoMode = -1;           // the mode of its own of the emulator, or the one of the menu (video_sync); -1 none
  BootKeys keys;                // held in the menu: they win over videoMode
  int compositeSync = -1;       // csync of the menu when that mode is a CRT one, -1 none
  bool joystick = false;        // turn on the DB9 adapter or mouse where one was found (joystick_sync)
  bool bluetooth = false;       // the pairings to ESPectrum and MSPX (bluetooth_share)
  bool resetButtonOff = false;  // its hardware reset button setting to 0 (reset_button_off)
  bool boardSync = false;       // the emulator told the board it runs on (board_sync)
  bool startMsgOff = false;     // the emulator without its start message (start_msg_off)
  int audioIn = 0;              // GPIO of the audio input chosen by the user (audio_in), 0 none
  bool audioOn = false;         // the audio input on from the start (audio_on)
  bool easterEggs = false;      // its easter egg unlocked, if it keeps one (easter_eggs)
  int slot = -1;                // the slot chosen by hand; -1: the loader chooses
  std::string preset;           // the preset to write over its settings (presets.h), by its name; empty: none
  // Called once every question is answered, before the flash and the settings are written: the menu
  // stops Bluetooth then, not before (a question could not be answered with a Bluetooth pad)
  void (*quiet)() = nullptr;
  // the same, only asked for: quiet() comes later and waits for what is left of it
  void (*quietSoon)() = nullptr;
};

// Boots the given firmware. Only returns on failure. start: false flashes it (and writes its
// settings) without starting it: NO_FAILURE when done.
Failure launch(Version const & version, SwapUi & ui, LaunchSettings const & settings, bool start = true);
// True when the version is the one in the emulator slot, and its file and custom ROMs have not changed: launch() starts
// it without reading the file
bool inEmulatorSlot(Version const & version);
// After an update: flashes again the emulator that was loaded when it started, with its settings, so
// it stays loaded (the update used its place). NO_FAILURE when there was none, or it is not on the card.
Failure restoreAfterUpdate(SwapUi & ui, LaunchSettings const & settings);
bool restoreAfterUpdatePending();  // there is an emulator to put back
// Namespace of the settings of the version now in the flash (its id); null if none or not known
const char * emulatorSpace(std::string const & id);
