// A line of text written on the screen: the network and its password (WiFi mode), the user and the
// password of the FTP server (options of the menu).
#include "textinput.h"

#include "input.h"
#include "net_i18n.h"
#include "screen.h"
#include "text.h"

const KeyboardChoice KEYBOARDS[] = {
  { "us", "US", &fabgl::USLayout },           { "uk", "UK", &fabgl::UKLayout },
  { "es", "Español", &fabgl::SpanishLayout }, { "it", "Italiano", &fabgl::ItalianLayout },
  { "fr", "Français", &fabgl::FrenchLayout }, { "de", "Deutsch", &fabgl::GermanLayout },
  { "be", "Belge", &fabgl::BelgianLayout },   { "no", "Norsk", &fabgl::NorwegianLayout },
};
const int KEYBOARD_COUNT = sizeof(KEYBOARDS) / sizeof(KEYBOARDS[0]);

int keyboardFor(std::string const & code, Lang lang) {
  for (int i = 0; i < KEYBOARD_COUNT; ++i)
    if (code == KEYBOARDS[i].code) return i;
  static const int BY_LANG[LANG_COUNT] = { 0, 2, 0, 3, 4 };  // there is no Portuguese layout
  return BY_LANG[lang];
}

// The keyboard of the screen under the line of text: 4 rows of 10 characters (28 x 20 pixels each) and
// its keys, the place of the cursor framed
static constexpr int OSK_X = 20, OSK_Y = 56, OSK_W = 28, OSK_H = 20;

// One place of the keyboard of the screen: a character, or a key of the row under them
void Screen::drawOskPlace(Osk const & k, int row, int col, bool shown) {
  bool on = k.row == row && k.col == col;
  if (row < OSK_ROWS) {
    int x = OSK_X + col * OSK_W, y = OSK_Y + row * OSK_H;
    box(x, y, OSK_W - 2, OSK_H - 2, on ? DARK : BLACK, on ? SELLINE : DIM);
    text(x + (OSK_W - 2 - 8) / 2, y + 3, std::string(1, oskChar(k.page, row, col)), on ? WHITE : GREY);
    return;
  }
  // the keys: shift, symbols and the space take two places, delete, show, ESC (out, nothing written) and
  // OK one
  static const int FIRST[OSK_KEYS + 1] = { 0, 2, 4, 6, 7, 8, 9, 10 };
  std::string label = col == OSK_SHIFT     ? (k.page == OSK_UPPER ? "abc" : "ABC")
                      : col == OSK_SYMBOLS ? (k.page == OSK_SYMBOL ? "abc" : "#+=")
                      : col == OSK_SPACE   ? std::string(netTextOf(N_OSK_SPACE, lang))
                      : col == OSK_DELETE  ? "<-"
                      : col == OSK_SHOW    ? (shown ? "***" : "abc")
                      : col == OSK_EXIT    ? "ESC"
                                           : "OK";
  int x = OSK_X + FIRST[col] * OSK_W, w = (FIRST[col + 1] - FIRST[col]) * OSK_W - 2, y = OSK_Y + OSK_ROWS * OSK_H;
  RGB888 own = col == OSK_OK ? GREEN : col == OSK_EXIT ? RED : CYAN;  // OK and ESC stand out
  box(x, y, w, OSK_H - 2, on ? DARK : BLACK, on ? SELLINE : own == CYAN ? DIM : own);
  centered(x + w / 2, y + 5, label, on ? WHITE : own, true);
}

void Screen::drawOsk(Osk const & k, bool shown) {
  for (int r = 0; r <= OSK_KEY_ROW; ++r)
    for (int c = 0; c < (r == OSK_KEY_ROW ? OSK_KEYS : OSK_COLS); ++c) drawOskPlace(k, r, c, shown);
}

bool Screen::input(std::string const & title, std::string & value, size_t maxLength, bool secret, int & keyboard) {
  std::string s = value;
  bool shown = !secret;
  Osk k;
  ps2->keyboard()->setLayout(KEYBOARDS[keyboard].layout);
  clear();
  header(title, WHITE);
  ps2->keyboard()->emptyVirtualKeyQueue();
  // only what changed is drawn again: drawing the whole keyboard at each key made it flicker
  std::string drawnText = "\x01";
  Osk drawn = k;
  bool drawnShown = shown, whole = true;
  int drawnHelp = -1;
  foot();
  for (;;) {
    std::string v = shown ? s : std::string(s.size(), '*');
    if (v != drawnText) {
      drawnText = v;
      // the end of the text stays visible
      const int CHARS = 36;
      if ((int)v.size() > CHARS - 1) v = v.substr(v.size() - (CHARS - 1));
      box(10, 26, 300, 22, BLACK, CYAN, 2);
      text(16, 31, v + "_", WHITE);
    }
    if (whole || k.page != drawn.page || shown != drawnShown)
      drawOsk(k, shown);
    else if (k.row != drawn.row || k.col != drawn.col) {
      drawOskPlace(k, drawn.row, drawn.col, shown);
      drawOskPlace(k, k.row, k.col, shown);
    }
    drawn = k;
    drawnShown = shown;
    whole = false;
    // the keys of what was used last: the joystick on the keyboard of the screen, or a keyboard
    bool pad = inputPadLast();
    PadKind kind = inputPadKind();
    int help = pad ? -1 - kind : keyboard;
    if (help != drawnHelp) {
      drawnHelp = help;
      box(0, 160, 320, 30, BLACK, BLACK, 0);
      std::string h = keyed(netTextOf(pad ? N_OSK_HELP : N_INPUT_HELP, lang));
      if (pad) {
        // the text has the buttons of a DB9 pad: the ones of this pad that do the same
        static const struct {
          const char * name;
          PadKey key;
        } BUTTONS[] = {
          { "START", PADKEY_OPTIONS }, { "MODE", PADKEY_WIFI }, { "B ", PADKEY_ESCAPE }, { "A ", PADKEY_ENTER }
        };
        for (auto const & b : BUTTONS) {
          const char * button = bluetoothKind(kind) ? padButtonFor(b.key, kind, PADSCREEN_OTHER) : nullptr;
          size_t at = h.find(b.name), n = strlen(b.name);
          while (at != std::string::npos && at > 0 && h[at - 1] != ' ') at = h.find(b.name, at + 1);
          if (button && at != std::string::npos)
            h.replace(at, n, std::string(button) + (b.name[n - 1] == ' ' ? " " : ""));
        }
      }
      centered(160, 164, h, GREY, true);
      if (!pad) centered(160, 178, format(netTextOf(N_LAYOUT, lang), KEYBOARDS[keyboard].name), GREY, true);
    }
    fabgl::VirtualKeyItem item;
    auto got = [&]() {
      KeyWait wait;
      return ps2->keyboard()->getNextVirtualKey(&item, 200);
    };
    while (!got() || !item.down)
      if (inputEnds()) return false;
    followKeys();
    pad = inputPadLast();
    OskResult r = OSK_NOTHING;
    switch (item.vk) {
    case fabgl::VK_UP: oskMove(k, 0, -1); break;
    case fabgl::VK_DOWN: oskMove(k, 0, 1); break;
    case fabgl::VK_LEFT: oskMove(k, -1, 0); break;
    case fabgl::VK_RIGHT: oskMove(k, 1, 0); break;
    case fabgl::VK_RETURN:
    case fabgl::VK_KP_ENTER:
      // A writes the place of the cursor; ENTER of a keyboard accepts the text
      r = pad ? oskPress(k, s, maxLength, shown) : OSK_ACCEPT;
      break;
    case fabgl::VK_ESCAPE: r = pad ? oskBack(s) : OSK_CANCEL; break;
    case fabgl::VK_BACKSPACE:
      if (!s.empty()) s.pop_back();
      break;
    case fabgl::VK_TAB: shown = !shown; break;
    case fabgl::VK_F2:
      keyboard = (keyboard + 1) % KEYBOARD_COUNT;
      ps2->keyboard()->setLayout(KEYBOARDS[keyboard].layout);
      break;
    default:
      if (pad && item.vk == fabgl::VK_O)
        r = OSK_ACCEPT;  // START
      else if (pad && item.vk == fabgl::VK_W)
        shown = !shown;  // MODE: it was writing a W
      // printable ASCII only: names with other characters can be written in loader.ini
      else if (!pad && item.ASCII >= 32 && item.ASCII < 127 && s.size() < maxLength)
        s += (char)item.ASCII;
      break;
    }
    if (r == OSK_ACCEPT) {
      value = s;
      return true;
    }
    if (r == OSK_CANCEL) return false;
  }
}
