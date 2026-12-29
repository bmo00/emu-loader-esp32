// Texts and their places on the screen that do not need the screen itself, so the PC tests can
// check that every text fits in every language and with every keyboard (tests/test.cpp).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "i18n.h"
#include "pad.h"

// Characters a UTF-8 text takes on the screen (one per character: the fonts are Latin-1)
int textChars(const char * utf8);
inline int textChars(std::string const & s) { return textChars(s.c_str()); }

// The text with the key names of the keyboard in use: the membrane (ESC BREAK, F1 EDIT, TAB EXT) or
// a joystick (ENTER and SPACE A, ESC B); whole words only
// The keys a text names (ENTER, ESC, U...), as the device used last names them on that screen: the
// membrane of the ZX Spectrum (BREAK, EDIT, EXT), or the buttons of a pad (pad.h)
std::string keyNames(const char * text, bool membrane, PadKind pad, PadScreen screen);

// Name of a filter of the menu, in the options (Filter: all, release, RC, PR, beta, alpha)
const char * filterName(Lang lang, int filter);

// A row of keys above the foot: each key and what it does, in a line of the small font, spread over the screen.
struct KeyCell {
  std::string key, label;
  int x, labelX;  // set by placeKeys()
};
// Sets where they go; returns the pixels the cells take, without the space between them (KEYS_ROOM at most,
// with KEYS_GAP between two)
int placeKeys(std::vector<KeyCell> & cells);
enum { KEYS_ROOM = 316, KEYS_GAP = 6 };
// The ones of the menu. pad: what sent the last key, a DB9 joystick or a Bluetooth pad (its buttons named),
// or PADKIND_NONE: a keyboard (the membrane of the ZX Spectrum with membrane)
std::vector<KeyCell> menuKeys(Lang lang, bool membrane, PadKind pad);
// The ones of a text, "N Networks   U Check versions": parted by two spaces or more, the key goes first
std::vector<KeyCell> keysOf(std::string const & text);

// A text over up to 'lines' lines of 'chars' characters. Cut between words, so a file name or a path stays whole; if it
// does not fit that way, or a word is longer than a line, also between folders or the parts of a file name
std::vector<std::string> wrapText(std::string const & utf8, int lines, int chars);

// "640 KB", "32 MB", "4.2 GB": the units of the web page
std::string sizeText(uint64_t bytes);
// The size of a ROM or of a slot: "16 KB", or "16385 B" when it is not a whole number of them
std::string kilobytes(uint32_t size);

// What is being done of a list of steps on the screen (the search of versions, the start of the WiFi mode)
enum StepState { STEP_WAITING, STEP_WORKING, STEP_DONE, STEP_FAILED };
// Several of them told as one (the sources of an emulator). has: whether there is one in each state; found: whether
// they gave something new, which is what is told though another one failed
StepState stepsTogether(const bool has[4], bool found);

// The space of the card at the foot of the screens: what is free, how much of the icon is filled (one to
// `height` rows: what is free too) and whether it runs short. No text: not known
struct SpaceMark {
  std::string text;
  int rows;
  enum Level { ENOUGH, SHORT, FULL } level;  // SHORT: less than 10 % free; FULL: less than 50 MB
  bool operator==(SpaceMark const & o) const { return text == o.text && rows == o.rows && level == o.level; }
};
SpaceMark spaceMark(uint64_t freeBytes, uint64_t total, int height);
