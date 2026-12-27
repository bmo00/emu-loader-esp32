// Texts and their places on the screen that do not need the screen itself, so the PC tests can
// check that every text fits in every language and with every keyboard (tests/test.cpp).
#pragma once
#include <stdint.h>
#include <string>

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

// Short name of a filter of the menu (Filter, release, RC, PR, beta, alpha)
const char * filterName(Lang lang, int filter);

// The keys grid of the menu: two rows of four cells, key then what it does, each column as wide as
// its longest key and text, the space left shared between the columns.
enum { CELL_EMULATOR, CELL_VERSION, CELL_BOOT, CELL_HELP, CELL_VIDEO, CELL_OPTIONS, CELL_WIFI, CELL_FILTER, CELLS };
struct KeysGrid {
  const char * key[CELLS];    // "" for the arrows (drawn, 14 pixels)
  const char * label[CELLS];  // "" for the filter: filterName()
  int keyX[4], labelX[4];     // per column, in pixels
  int filterChars;            // room for the longest filter name
  int width;                  // pixels the columns take, without the space between them
};
// pad: what sent the last key, a DB9 joystick or a Bluetooth pad (its buttons named), or PADKIND_NONE: a
// keyboard (the membrane of the ZX Spectrum with membrane). column: the one of the list the arrows are on;
// there Left and Right (CELL_EMULATOR) go to the other one, and Up and Down (CELL_VERSION) move in it
enum ListColumn { COLUMN_NONE, COLUMN_EMULATORS, COLUMN_VERSIONS };
KeysGrid keysGrid(Lang lang, bool membrane, PadKind pad, ListColumn column = COLUMN_NONE);

// "640 KB", "32 MB", "4.2 GB": the units of the web page
std::string sizeText(uint64_t bytes);

// What is being done of a list of steps on the screen (the search of versions, the start of the WiFi mode)
enum StepState { STEP_WAITING, STEP_WORKING, STEP_DONE, STEP_FAILED };

// The space of the card at the foot of the screens: what is free, how much of the icon is filled (0 to
// `height` rows: what is used, one at least) and whether it runs short. No text: not known
struct SpaceMark {
  std::string text;
  int rows;
  enum Level { ENOUGH, SHORT, FULL } level;  // SHORT: less than 10 % free; FULL: less than 50 MB
  bool operator==(SpaceMark const & o) const { return text == o.text && rows == o.rows && level == o.level; }
};
SpaceMark spaceMark(uint64_t freeBytes, uint64_t total, int height);
