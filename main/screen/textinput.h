// The keyboard layouts to write with (Screen::input).
#pragma once
#include <string>

#include "fabgl.h"

#include "i18n.h"

struct KeyboardChoice {
  const char * code;
  const char * name;
  fabgl::KeyboardLayout const * layout;
};
extern const KeyboardChoice KEYBOARDS[];
extern const int KEYBOARD_COUNT;
// Layout of loader.ini "keyboard", or the usual one for the language
int keyboardFor(std::string const & code, Lang lang);
