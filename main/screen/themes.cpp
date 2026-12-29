#include "themes.h"

#include <strings.h>

const char * const THEME_KEYS[THEME_COUNT] = { "grafito", "noche", "grises", "spectrum", "amstrad", "msx" };

int themeIndex(std::string const & key) {
  for (int i = 0; i < THEME_COUNT; ++i)
    if (strcasecmp(key.c_str(), THEME_KEYS[i]) == 0) return i;
  return -1;
}

const char * const MENU_KEYS[MENU_LAYOUT_COUNT] = { "list", "carousel", "cards", "minimal" };

int menuIndex(std::string const & key) {
  for (int i = 0; i < MENU_LAYOUT_COUNT; ++i)
    if (strcasecmp(key.c_str(), MENU_KEYS[i]) == 0) return i;
  return -1;
}
