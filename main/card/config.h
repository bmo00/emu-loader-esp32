// User settings, stored in /loader.ini at the root of the card.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "emulators.h"
#include "i18n.h"
#include "video.h"
// Versions shown: all, or one kind of release (Stage = STAGE_RELEASE + FILTER_RELEASE - filter)
enum Filter { FILTER_ALL, FILTER_RELEASE, FILTER_RC, FILTER_PRERELEASE, FILTER_BETA, FILTER_ALPHA, FILTER_COUNT };

// Manifests of the web installers of the built-in emulators (net/manifest.h), in their order
// (emulators.h). load() gives loader.ini these addresses when it has others
static const int WEB_COUNT = 3;
static const char * const OFFICIAL_WEB[WEB_COUNT] = { "https://retroespmachine.com/firmware/espectrum/manifest.json",
                                                      "https://retroespmachine.com/firmware/cpcesp/manifest.json",
                                                      "https://retroespmachine.com/firmware/mspx/manifest.json" };

// GPIOs the audio input can be wired to on a board without its socket, 0 none: those of the menus of the
// emulators. The last two are also the second PS/2 port
static const int AUDIO_PINS[] = { 0, 34, 39, 26, 27 };
static const int AUDIO_PIN_COUNT = sizeof(AUDIO_PINS) / sizeof(AUDIO_PINS[0]);

// The number keys of the menu, 1 to 9 (key_1 to key_9)
static const int NUMBER_KEYS = 9;

// Where the web page puts the games it sends: one folder of the card for each built-in emulator, and one for the
// ROMs of the Spectrum (folder_spectrum, folder_cpc, folder_msx, folder_roms)
// The emulators that can have a video mode of their own (video_espectrum, video_cpcesp, video_mspx): the ones the
// loader sets the mode of
static const int VIDEO_EMULATORS = 3;
static const char * const VIDEO_EMULATOR[VIDEO_EMULATORS] = { "espectrum", "cpcesp", "mspx" };
static const char * const VIDEO_KEY[VIDEO_EMULATORS] = { "video_espectrum", "video_cpcesp", "video_mspx" };
static const int GAME_FOLDERS = 4;
static const char * const GAME_FOLDER[GAME_FOLDERS] = { "SPECTRUM", "CPC", "MSX", "SPECTRUM/ROMS" };
static const char * const FOLDER_KEY[GAME_FOLDERS] = { "folder_spectrum", "folder_cpc", "folder_msx", "folder_roms" };

// Whether a value can be a line of loader.ini: without line ends (the name of a network can have them)
bool iniTextOk(std::string const & s);

// What the user and the password of the FTP server can be: up to 63 characters, no control ones
bool ftpTextOk(std::string const & s);
// A folder of the card as loader.ini keeps it: "A/B", up to 63 characters, nothing hidden, and none of the characters
// that a name of the card or a line of the file cannot have
bool folderTextOk(std::string const & s);

// loader.ini was written, renamed or deleted, and not by save(): what was read of it is old (web page, FTP)
void iniReplaced();

struct Config {
  int autoboot = 3;  // seconds before booting the loaded firmware, 0 disables it
  VideoMode video = VIDEO_VGA;
  bool videoAuto = true;  // video=auto (default): look for a mode at start-up
  int scanSeconds = 4;    // time on each mode while looking for one, 2 to 10
  bool created = false;   // loader.ini did not exist, or has no language chosen: first start
  bool unread = false;    // it is there and the card did not give it: these are not its settings, and are not saved
  bool notText = false;   // the same, as it is not a text in UTF-8 (UTF-16 of an editor of Windows): the menu says so
  mutable bool absent = false;  // it was not there, and could not be made: not saved over one that appears
  bool videoSync = true;        // also set this video mode in the emulators
  bool joystickSync = true;     // turn on the joystick adapter in the emulators when one was found
  bool resetButtonOff =
      false;                   // the next emulator booted with the setting gets no hardware reset button (rst_button=0)
  bool compositeSync = false;  // CRT modes: both sync pulses on the HSync pin (SCART), also in the emulators
  bool loaderOffer = true;     // the WiFi mode offers a newer loader found on GitHub
  int theme = 0;               // the look of the screens (ThemeId, screen.h): theme=
  int menu = 2;                // MenuLayout (themes.h, MENU_CARDS): how the menu shows the emulators (menu=)
  bool boardSync = true;       // tell the emulators the board (and its PSRAM) they run on, as they find it
  bool startMsgOff = false;    // the start message of the emulators (with its countdown) not shown: only
                               // with boardSync, as some find the board only while they show it
  bool easterEggs = false;     // unlock the easter eggs of the emulators that keep them in their settings
  int audioIn = 0;             // one of AUDIO_PINS, given to the emulators; not used on the boards with the socket
  bool audioOn = false;        // the emulators listen to the audio input from their start
  int screensaver = 5;         // minutes without a key before the screen saver, 0 off
  bool wifiStart = false;      // the servers of the WiFi mode go on behind the menu, where the board can
  bool bluetooth = true;       // Bluetooth pads in the menu, where the board has PSRAM
  bool bluetoothShare = true;  // the pairings go to ESPectrum and come back (btshare.h)
  bool ps2Port2 = true;        // ps2_port2=auto: listen on the second PS/2 port where it is free
  bool verify = true;          // check firmware fingerprints
  int videoTry = -1;           // mode waiting for confirmation, set by the V key
  Lang lang = LANG_EN;
  bool log = false;              // also write messages to /loader.log
  Filter filter = FILTER_ALL;    // which versions the menu shows
  std::string defaultBoot;       // fixed auto boot, empty for the loaded firmware
  int centerX = 0, centerY = 0;  // picture position in CRT mode, -16 to 16
  int sdKHz = 19000;             // SD card clock; 19000 is what ESPectrum uses on this board
  // What each number key starts, written as defaultBoot; empty: numberEmulator() (menu.h)
  std::string numberBoot[NUMBER_KEYS];
  std::string numberPreset[NUMBER_KEYS];  // the preset each number starts its version with (preset_1..9); empty: none
  // The video mode each of VIDEO_EMULATOR always starts in; -1: as the menu (video, with video_sync)
  int emulatorVideo[VIDEO_EMULATORS] = { -1, -1, -1 };
  int videoOf(std::string const & emulator) const;  // the one of an emulator by its key, -1 if none
  // Where the games sent from the web page go; empty: GAME_FOLDER
  std::string gameFolder[GAME_FOLDERS];
  std::string folderOf(int which) const { return gameFolder[which].empty() ? GAME_FOLDER[which] : gameFolder[which]; }
  // WiFi transfer (WiFi mode)
  // The passwords are kept in the flash (secret.h), unless loader.ini has them: then they stay there
  std::string wifiSsid, wifiPassword;
  bool wifiPasswordInIni = false;
  bool wifiAccessPoint = false;  // own network instead of joining one
  std::string apPassword;        // of the own network; generated the first time it is used
  bool apPasswordInIni = false;
  bool passwordNote = false;  // loader.ini says where the passwords are: the loader wrote it, or read it
  bool passwordLine = false;  // it has a line for one of them, even empty
  std::string hostname = "esp32loader";
  std::string keyboard;  // layout for typing: us, uk, es, it, fr, de; empty: from the language
  std::string updateRepo = "bmo00/emu-loader-esp32";  // GitHub "owner/repo" of the loader releases
  // GitHub repositories of the built-in emulators (espectrum, cpcesp, mspx); empty: none
  std::string emulatorRepo[3] = { "EremusOne/ESPectrum", "EremusOne/CPCESP", "" };
  // Web installers of the built-in emulators: OFFICIAL_WEB, or empty: not looked for
  std::string emulatorWeb[WEB_COUNT] = { OFFICIAL_WEB[0], OFFICIAL_WEB[1], OFFICIAL_WEB[2] };
  // extra_emulator1 to extra_emulator32 are kept in emulators() (emulators.h), given to it by load()
  bool updatePrereleases = false;  // update_channel=prerelease: also offer prereleases
  bool updateCheck = false;        // look for new versions of everything when the WiFi mode starts (else when asked)
  bool dbUpdate = true;            // the list of known images with each search of versions (fingerprint.h)
  // FTP server of the WiFi mode (net/ftpserver.h). Without a user or a password any is taken; the password
  // is kept as those of the WiFi
  bool ftp = false;
  // commands over the serial port (board/serialctl.h): off unless asked for, the port is shared on some boards
  bool serialControl = false;
  std::string ftpUser, ftpPassword;
  bool ftpPasswordInIni = false;

  // If loader.ini was replaced since load(), save() only writes what this Config changed: the rest stays as the new
  // file says
  void load();             // creates the file if it does not exist, and puts the official web installers in it
  bool save() const;       // keeps the comments written by the user
  static bool readOnly();  // loader.ini has the read-only attribute: whoever put it does not want it changed
  // Everything to its default but the extra emulators, which go with their images. With a restart after it, which is a
  // first start. The passwords go from the flash too. False if it could not be written: nothing has changed
  static bool reset();
  // Once after load(): the passwords of a loader.ini from before the flash kept them (without the note) go there
  void movePasswords();
  void readPasswords();    // from the flash, those loader.ini does not have
  void keepPasswords();    // to the flash, those loader.ini does not have; to loader.ini if that fails. Then save()
  void readFtpPassword();  // from the flash, when loader.ini does not have it
  void keepFtpPassword();  // the same, of the FTP server

private:
  static constexpr int KEYS = 38 + WEB_COUNT + 2 * NUMBER_KEYS + GAME_FOLDERS + VIDEO_EMULATORS;
  struct Values;
  bool read(class IniReader & in);
  void sums(uint32_t (&out)[KEYS]) const;
  void remember(const char * key = nullptr) const;
  mutable uint32_t known[KEYS] = {};  // a checksum of each setting as it was read or saved
  uint32_t revision = 0;              // of loader.ini, in iniReplaced()
};
