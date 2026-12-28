// Video modes of the loader. They follow the numbering and the timing table of CPCESP 1.0
// ("videomode" in its settings; table read from the official image, see tools/video_modes.py),
// so the same number and the same boot keys mean the same signal in the loader and in CPCESP.
#pragma once
#include <string>

enum VideoMode {
  V_VGA384_60,
  V_VGA400_60,
  V_VGA720_60,  // 1+Q 2+Q 3+Q
  V_VGA384_50,
  V_VGA400_50,
  V_VGA720_50,  // 1+W 2+W 3+W
  V_CRT384,
  V_CRT384_2E,
  V_CRT768,         // 1+E 2+E 3+E (CPCESP repeats CRT 384x288 for 2+E)
  V_VGA720X576_50,  // 4+W (CPCESP 1.0: the most standard mode for HDMI converters)
  VIDEO_COUNT,
  VIDEO_VGA = V_VGA400_60,  // the default mode
};

struct VideoInfo {
  const char * key;   // value in loader.ini
  const char * name;  // as CPCESP shows it
  const char * keys;  // keys held at power on
};

extern const VideoInfo VIDEO_INFO[VIDEO_COUNT];

// FabGL modeline of each mode and the size of the area the screens are drawn in
struct VideoSignal {
  const char * modeline;
  int w, h;
};
extern const VideoSignal VIDEO_SIGNAL[VIDEO_COUNT];

// The search of a mode: which one is shown, one after another. First the usual one of each kind of screen (a VGA
// monitor, a CRT TV, an HDMI converter), so that none waits for all the modes of the others; then the rest, VGA at
// 60 Hz, at 50 Hz and the other CRT one, which is the same signal for the TV. After ROUNDS of all of them it ends:
// nobody is there to choose, and the first one stays
struct VideoScan {
  static constexpr int COUNT = 9, ROUNDS = 3;
  int step = 0;
  VideoMode mode() const;
  // The next one; false after the last round, and then mode() is the first one again
  bool next() { return ++step < COUNT * ROUNDS; }
};

// Mode for a digit (1-4) and a letter (Q, W, E) held at power on, -1 if not valid
int videoFromKeys(int digit, char letter);

// A digit held and a letter pressed in the menu: the boot keys of the emulators, given to the version
// booted with them. The emulators only read them for a few milliseconds after starting, too soon for
// keys held since before the restart: the loader writes what they mean in the settings instead.
struct BootKeys {
  int digit;    // 1 to 4
  char letter;  // Q, W, E or Z
  BootKeys(int digit = 0, char letter = 0) : digit(digit), letter(letter) {}
  explicit operator bool() const { return digit && letter; }
};

// What `keys` mean to a version of an emulator, as it reads them at power on: its "videomode" and,
// in ESPectrum and MSPX, the aspect (0 4:3, 1 16:9; -1 not changed). False if they mean nothing to it.
bool emulatorBootKeys(const char * emulator, std::string const & version, BootKeys keys, int & videomode, int & aspect);

// NVS namespace where a version of an emulator keeps its settings, nullptr if unknown.
// ESPectrum moved from "storage" (up to 1.4) to "espectrum" (1.5); MSPX uses "espectrum".
const char * emulatorNamespace(const char * emulator, std::string const & version);

// Whether a version of an emulator keeps its easter egg unlocked in its settings ("egg", u8, 1 when
// unlocked; read in the images): ESPectrum from 1.5 (Nick) and CPCESP from 1.0 (Interceptor)
bool emulatorHasEasterEgg(const char * emulator, std::string const & version);

// Whether a version of an emulator has the setting "csync" (u8: composite sync in its CRT modes; read
// in the images): ESPectrum from 1.5 and CPCESP from 1.0
bool emulatorHasCompositeSync(const char * emulator, std::string const & version);

// The audio input of a version of an emulator (tapes from a player): whether it loads from it, and how it
// keeps that it is on ("AudioInMode"): as the text "true" or "false", or as a u8. Read in the images:
// ESPectrum from 1.4.pr6 and CPCESP from 1.0.rc1. MSPX has the settings, but does not read the input.
enum AudioInput { AUDIO_INPUT_NONE, AUDIO_INPUT_TEXT, AUDIO_INPUT_NUMBER };
AudioInput emulatorAudioInput(const char * emulator, std::string const & version);

// Whether a mode of the menu is one of the CRT ones (15 kHz)
inline bool isCrtMode(int mode) { return mode >= V_CRT384 && mode <= V_CRT768; }
enum { CRT_WIDTH = 384, CRT_HEIGHT = 288 };  // the points of the picture in the CRT modes (their modeline)

// Value of "videomode" for a version of an emulator, -1 if the loader does not know how it
// stores it (see the table in docs/en/emulator-settings.md)
int emulatorVideoMode(const char * emulator, std::string const & version, int mode);
