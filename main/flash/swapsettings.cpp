// The settings of the emulators: what the loader writes into them before starting one, and the changes of the NVS
// editor of the web page.
#include <memory>
#include <new>
#include <string.h>
#include <sys/stat.h>

#include "nvs.h"
#include "nvsedit.h"
#include "nvsopen.h"

#include "board.h"
#include "bt.h"
#include "btshare.h"
#include "cardfile.h"
#include "catalog.h"
#include "flashsync.h"
#include "input.h"
#include "logger.h"
#include "presets.h"
#include "slotstate.h"
#include "store.h"
#include "swapparts.h"
#include "versions.h"
#include "video.h"

using namespace swapping;

static bool namespaceUsed(const char * space) {
  if (nvsBegin() != ESP_OK) return false;
  nvs_iterator_t it = nvs_entry_find("nvs", space, NVS_TYPE_ANY);
  bool used = it != nullptr;
  if (it) nvs_release_iterator(it);
  nvsEnd();
  return used;
}

// Namespace by version; if it is empty but the other ESPectrum one holds settings, that one.
const char * swapping::videoSpace(std::string const & emulator, std::string const & version) {
  const char * space = emulatorNamespace(emulator.c_str(), version);
  if (space && emulator == "espectrum" && !namespaceUsed(space)) {
    const char * other = strcmp(space, "storage") == 0 ? "espectrum" : "storage";
    if (namespaceUsed(other)) space = other;
  }
  return space;
}

// Reads "videomode" from the emulator settings now in the NVS partition; -1 if missing, -2 on error.
int swapping::readVideo(const char * space, nvs_type_t * typeOut) {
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
std::string swapping::readNvsString(const char * space, const char * key) {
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

bool nvsReplace(std::string const & file) {
  CardFile f(file.c_str());
  if (!f.isOpen() || !nvsUndoSave()) return false;
  Reader source = [&f](uint32_t o, uint8_t * d, uint32_t n) { return f.read(o, d, n); };
  SyncStats stats;
  int64_t t = nowMs();
  SyncResult r = flashSync(flashOf(nvsPart()), nvsPart()->size, source, [](int) {}, stats);
  f.close();
  logSync("NVS restored", stats, t);
  return r == SYNC_OK;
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
// keepType: a key held with another type is left as it is (a preset made for another version must not change what
// the emulator reads there)
static esp_err_t writeEdit(NvsEdit const & e, bool keepType = false) {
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
  if (keepType && !e.erase && now != NVS_TYPE_ANY && now != wanted) {
    nvs_close(h);
    LOG("preset: %s/%s is not %s here, left as it is", e.space.c_str(), key, e.type.c_str());
    return ESP_OK;
  }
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

// The preset chosen for this start, over the settings of the version. False if it is not there any more
static bool applyPreset(Version const & version, std::string const & name) {
  for (auto const & p : presetsFor(emulatorKey(version.id), version.version)) {
    if (p.name != name) continue;
    LOG("preset %s for %s: %d settings", name.c_str(), version.id.c_str(), (int)p.edits.size());
    if (nvsBegin() != ESP_OK) return false;
    for (auto const & e : p.edits) writeEdit(e, true);
    nvsEnd();
    return true;
  }
  LOG("preset %s for %s: not on the card", name.c_str(), version.id.c_str());
  return false;
}

// The settings of LaunchSettings, written into the NVS partition the emulator will read
void swapping::writeSettings(Version const & version, SwapUi & ui, LaunchSettings const & s) {
  int64_t t = nowMs();
  std::unique_ptr<NvsOpen> open(new NvsOpen);
  applyPendingEdits(version);  // the NVS editor first: the options of the loader go over them
  if (!s.preset.empty() && !applyPreset(version, s.preset)) ui.notice(S_PRESET_GONE);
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
