// The options, the first choice of language and the list of video modes.
#include <algorithm>

#include "esp_timer.h"

#include "bigstack.h"
#include "board.h"
#include "bt.h"
#include "customrom.h"
#include "expand.h"
#include "fingerprint.h"
#include "input.h"
#include "layout.h"
#include "restart.h"
#include "slotstate.h"
#include "textinput.h"
#include "ui.h"

namespace {
enum Kind { CHECK, VALUE, LINK };
enum Id {
  NONE,
  LANGUAGE,
  THEME,
  MENU,
  AUTOBOOT,
  SAVER,
  SCAN,
  CSYNC,
  CENTER_X,
  CENTER_Y,
  BT_ON_OFF,
  BT_DEVICES,
  FTP_ACCESS,
  FTP_USER,
  FTP_PASSWORD,
  BOARD_SYNC,
  BT_SHARE,
  WIFI_START,
  STARTMSG,
  AUDIO_IN,
  AUDIO_ON,
  ROMS,
  NUMBERS,
  HELP,
  SLOTS,
  VIDEO_MODE,
  VERSIONS,
  INFO,
  STATS,
  CREDITS,
  RESET
};
struct Line {
  int section;
  Kind kind;
  Str label, help;  // short, in the list; what it does, in the box below
  Id id;
  bool Config::* flag;  // CHECK: the setting it turns on and off
  Str group;            // the name over it, in a section with groups
  constexpr Line(int section, Kind kind, Str label, Str help, Id id, bool Config::* flag, Str group = S_COUNT)
      : section(section), kind(kind), label(label), help(help), id(id), flag(flag), group(group) {}
};
static const Str SECTIONS[] = { S_SEC_GENERAL,   S_SEC_LOOK, S_SEC_VIDEO,   S_SEC_INTEGRATIONS,
                                S_SEC_BLUETOOTH, S_SEC_FTP,  S_SEC_UPDATES, S_SEC_SYSTEM };
const int SECTION_COUNT = sizeof(SECTIONS) / sizeof(SECTIONS[0]);
constexpr Line LINES[] = {
  { 0, VALUE, S_OPT_LANGUAGE, S_HELP_LANGUAGE, LANGUAGE, nullptr },
  { 0, VALUE, S_OPT_AUTOBOOT, S_HELP_AUTOBOOT, AUTOBOOT, nullptr },
  { 0, CHECK, S_SHORT_LOG, S_HELP_LOG, NONE, &Config::log },
  { 0, LINK, S_H_NUMBERS, S_HELP_NUMBERS, NUMBERS, nullptr },
  { 0, LINK, S_OPT_HELP_LINK, S_HELP_HELP_LINK, HELP, nullptr },
  { 1, VALUE, S_OPT_THEME, S_HELP_THEME, THEME, nullptr },
  { 1, VALUE, S_OPT_MENU, S_HELP_MENU, MENU, nullptr },
  { 1, VALUE, S_OPT_VERSIONS, S_HELP_VERSIONS, VERSIONS, nullptr },
  { 1, VALUE, S_OPT_SAVER, S_HELP_SAVER, SAVER, nullptr },
  { 2, VALUE, S_H_VIDEO, S_HELP_VIDEO_MODE, VIDEO_MODE, nullptr },
  { 2, VALUE, S_SHORT_SCAN, S_HELP_SCAN, SCAN, nullptr },
  { 2, CHECK, S_SHORT_CSYNC, S_HELP_CSYNC, CSYNC, &Config::compositeSync },
  { 2, VALUE, S_SHORT_CENTER_X, S_HELP_CENTER, CENTER_X, nullptr },
  { 2, VALUE, S_SHORT_CENTER_Y, S_HELP_CENTER, CENTER_Y, nullptr },
  // what the loader sets up in ESPectrum, CPCESP and MSPX: their settings (swapsettings.cpp), and the ROMs
  // that ESPectrum is flashed with. In groups, each one under its name
  { 3, CHECK, S_SHORT_SYNC, S_HELP_SYNC, NONE, &Config::videoSync, S_SEC_VIDEO },
  { 3, VALUE, S_SHORT_AUDIO_IN, S_HELP_AUDIO_IN, AUDIO_IN, nullptr, S_GROUP_AUDIO },
  { 3, CHECK, S_SHORT_AUDIO_ON, S_HELP_AUDIO_ON, AUDIO_ON, &Config::audioOn, S_GROUP_AUDIO },
  { 3, CHECK, S_SHORT_JOYSYNC, S_HELP_JOYSYNC, NONE, &Config::joystickSync, S_GROUP_PADS },
  { 3, CHECK, S_SHORT_BOARD_SYNC, S_HELP_BOARD_SYNC, BOARD_SYNC, &Config::boardSync, S_GROUP_BOARD },
  { 3, CHECK, S_SHORT_STARTMSG, S_HELP_STARTMSG, STARTMSG, &Config::startMsgOff, S_GROUP_BOARD },
  { 3, CHECK, S_SHORT_RSTOFF, S_HELP_RSTOFF, NONE, &Config::resetButtonOff, S_GROUP_BOARD },
  { 3, LINK, S_H_ROMS, S_HELP_ROMS, ROMS, nullptr, S_GROUP_ROMS },
  { 4, CHECK, S_SEC_BLUETOOTH, S_HELP_BT_ON, BT_ON_OFF, &Config::bluetooth },
  { 4, CHECK, S_BT_SHARE, S_HELP_BT_SHARE, BT_SHARE, &Config::bluetoothShare },
  { 4, LINK, S_H_BLUETOOTH, S_HELP_BLUETOOTH, BT_DEVICES, nullptr },
  { 5, CHECK, S_WIFI_START, S_HELP_WIFI_START, WIFI_START, &Config::wifiStart },
  { 5, CHECK, S_SHORT_FTP, S_HELP_FTP, NONE, &Config::ftp },
  { 5, VALUE, S_FTP_ACCESS, S_HELP_FTP_ACCESS, FTP_ACCESS, nullptr },
  { 5, VALUE, S_FTP_USER, S_HELP_FTP_USER, FTP_USER, nullptr },
  { 5, VALUE, S_FTP_PASSWORD, S_HELP_FTP_PASSWORD, FTP_PASSWORD, nullptr },
  { 6, CHECK, S_SHORT_LOADER_OFFER, S_HELP_LOADER_OFFER, NONE, &Config::loaderOffer },
  { 6, CHECK, S_SHORT_UPDATE_CHECK, S_HELP_UPDATE_CHECK, NONE, &Config::updateCheck },
  { 6, CHECK, S_SHORT_PRERELEASES, S_HELP_PRERELEASES, NONE, &Config::updatePrereleases },
  { 6, CHECK, S_SHORT_DB_UPDATE, S_HELP_DB_UPDATE, NONE, &Config::dbUpdate },
  { 6, CHECK, S_SHORT_VERIFY, S_HELP_VERIFY, NONE, &Config::verify },
  { 7, LINK, S_H_INFO, S_HELP_INFO, INFO, nullptr },
  { 7, CHECK, S_H_STATS, S_HELP_STATS, STATS, nullptr },
  { 7, LINK, S_H_CREDITS, S_HELP_CREDITS, CREDITS, nullptr },
  { 7, LINK, S_RESET, S_HELP_RESET, RESET, nullptr },
  { 7, LINK, S_H_SLOTS, S_HELP_SLOTS, SLOTS, nullptr },  // the last: not on a board of 4 MB
};
const int COUNT = sizeof(LINES) / sizeof(LINES[0]), TOP = 30, STEP = 18, LEFT = 106;
const int GROUPS = 3;  // the section with groups: more lines than fit, so it scrolls
static const int AUTOBOOT_STEPS[] = { 0, 1, 2, 3, 5, 10, 15, 30 };
static const int SAVER_STEPS[] = { 0, 1, 2, 5, 10, 15, 30, 60 };

// The next step; a value from loader.ini between two steps goes to one of them
int nextStep(int now, const int * steps, int count) {
  int at = 0;
  while (at < count - 1 && steps[at] < now) ++at;
  return steps[steps[at] == now ? (at + 1) % count : at];
}

// The first line of a section
int firstOf(int section) {
  int i = 0;
  while (i < COUNT && LINES[i].section != section) ++i;
  return i;
}
}  // namespace

// The sections on the left; on the right the options of the one in use, of three kinds, and under them what the
// selected one does. The arrows move inside one of the two sides: up and down in the sections or in the options of the
// one in use, left and right from one side to the other. A section keeps its last option used
struct Ui::Options {
  Options(Ui & ui, Config & c) : ui(ui), c(c), crt(isCrtMode(ui.mode)), layout(keyboardFor(c.keyboard, c.lang)) {}
  void run();

private:
  Ui & ui;
  Config & c;
  const bool crt;  // only these modes have a position of the picture and composite sync
  const bool slotsHere = hasSlots() || canExpand();
  const int boardAudio = audioInputPin(hostBoard.board);
  int layout;  // of the keyboard, for what is written
  int section = 0, used[SECTION_COUNT] = {}, sel = 0;
  int first = 0;                 // the first line on the screen, in the section with groups
  bool inside = false;           // on the options, not on the sections
  bool moving = false;           // the picture follows the arrows (its position, in the CRT modes)
  int beforeX = 0, beforeY = 0;  // the position to go back to with ESC
  bool full = true;              // all has to be drawn again

  // The setting a CHECK turns on and off
  bool & flagOf(Line const & l) { return l.id == STATS ? ui.statsShown : c.*l.flag; }
  // The FTP server takes anyone without a user nor a password
  bool ftpWithUser() const { return !c.ftpUser.empty() || !c.ftpPassword.empty(); }
  bool write(Str title, std::string & value, bool secret);
  void keepFtp(std::string const & user, std::string const & password);
  bool usable(Line const & l) const;
  bool shown(Line const & l) const { return l.id != SLOTS || slotsHere; }
  int sizeOf(int section) const;
  // In the section with groups, the name of its group goes over the first line of each one, and over the first on
  // the screen
  bool named(int i) const { return i == first || LINES[i].group != LINES[i - 1].group; }
  int place(int i) const;
  std::string valueOf(Line const & l) const;
  void row(int i);
  void rowOf(Id id);
  void sections();
  void helpBox();
  void side();
  void all();
  void move(fabgl::VirtualKey k, bool enter, int horizontal, int vertical);
  bool change(Line const & l);
  void toggle(Line const & l);
  void changeFtp(Id id);
};

bool Ui::Options::write(Str title, std::string & value, bool secret) {
  int was = layout;
  bool ok = ui.input(ui.tr(title), value, 63, secret, layout);
  ui.ps2->keyboard()->setLayout(&fabgl::USLayout);  // the one of the menu
  if (layout != was) c.keyboard = KEYBOARDS[layout].code;
  return ok;
}

void Ui::Options::keepFtp(std::string const & user, std::string const & password) {
  c.ftpUser = user;
  if (password != c.ftpPassword) {
    c.ftpPassword = password;
    c.keepFtpPassword();
  }
  c.save();  // both at once: the password is in the flash already
}

bool Ui::Options::usable(Line const & l) const {
  if (l.id == CENTER_X || l.id == CENTER_Y || l.id == CSYNC) return crt;
  if (l.id == STARTMSG) return c.boardSync;
  if (l.id == AUDIO_IN) return !boardAudio;  // the socket of the board: nothing to choose
  if (l.id == AUDIO_ON) return boardAudio || c.audioIn;
  // not without PSRAM: every emulator with Bluetooth needs it (swapsettings.cpp)
  if (l.id == BT_SHARE) return c.bluetooth && hostBoard.psramKB != 0;
  if (l.id == BT_DEVICES) return c.bluetooth;
  if (l.id == WIFI_START) return bigStacksInPsram();
  if (l.id == FTP_USER || l.id == FTP_PASSWORD) return ftpWithUser();
  return true;
}

int Ui::Options::sizeOf(int section) const {
  int n = 0;
  for (auto const & l : LINES) n += l.section == section && shown(l);
  return n;
}

// In the section with groups: where a line goes, from the first one on the screen, -1 when it does not fit
int Ui::Options::place(int i) const {
  int y = TOP - 4;
  for (int j = first; j <= i; ++j) y += 17 + (named(j) ? 14 : 0);
  return i < first || y > 153 ? -1 : y - 17 + 4;
}

// What is written on the right of a VALUE
std::string Ui::Options::valueOf(Line const & l) const {
  std::string v;
  if (l.id == LANGUAGE)
    v = LANG_NAME[c.lang];
  else if (l.id == THEME)
    v = ui.tr(THEMES[c.theme].name);
  else if (l.id == MENU)
    v = ui.tr((Str)(S_MENU_LIST + c.menu));
  else if (l.id == VERSIONS) {
    v = filterName(c.lang, c.filter);
    if (v[0] >= 'a' && v[0] <= 'z') v[0] += 'A' - 'a';
  } else if (l.id == VIDEO_MODE) {
    v = VIDEO_INFO[ui.mode].name;
    // nobody chose it: which one it is, without its frequency (no room)
    if (c.videoAuto) v = "auto: " + v.substr(0, v.rfind(' '));
  } else if (l.id == AUTOBOOT)
    v = c.autoboot ? format("%d s", c.autoboot) : ui.tr(S_OFF);
  else if (l.id == SAVER)
    v = c.screensaver ? format(ui.tr(S_MINUTES), c.screensaver) : ui.tr(S_OFF);
  else if (l.id == SCAN)
    v = format("%d s", c.scanSeconds);
  else if (l.id == AUDIO_IN)
    v = boardAudio || c.audioIn ? format("GPIO %d", boardAudio ? boardAudio : c.audioIn) : ui.tr(S_OFF);
  else if (l.id == FTP_ACCESS)
    v = ui.tr(ftpWithUser() ? S_FTP_WITH_USER : S_FTP_ANONYMOUS);
  else if (l.id == FTP_USER)
    v = c.ftpUser.empty() ? ui.tr(S_FTP_ANY) : utf8(shorten(latin1(c.ftpUser), 18));
  else if (l.id == FTP_PASSWORD)
    v = c.ftpPassword.empty() ? ui.tr(S_FTP_NONE) : "******";
  else
    v = format("%+d", l.id == CENTER_X ? c.centerX : c.centerY);
  return v;
}

// One line of the right side, over its own background
void Ui::Options::row(int i) {
  Line const & l = LINES[i];
  bool groups = l.section == GROUPS;
  int y = groups ? place(i) : TOP + (i - firstOf(l.section)) * STEP, right = groups ? 302 : 312;
  if (y < 0) return;
  bool position = l.id == CENTER_X || l.id == CENTER_Y;
  bool on = inside && (moving ? position : i == sel), can = usable(l);
  ui.box(LEFT - 4, y - 4, right + 8 - LEFT, 17, on ? DARK : BLACK, on ? SELLINE : BLACK, on ? 1 : 0);
  RGB888 fg = on ? SELTEXT : can ? WHITE : DIM;
  if (l.kind == CHECK) {
    ui.checkbox(LEFT, y, flagOf(l) && can, can);
    ui.text(LEFT + 16, y + 1, ui.tr(l.label), flagOf(l) && can ? fg : on ? SELTEXT : can ? GREY : DIM, true);
    return;
  }
  if (l.kind == LINK) {
    ui.text(LEFT, y + 1, ui.tr(l.label), fg, true);
    ui.triangle(right - 6, y + 5, 1, on ? SELTEXT : can ? CYAN : DIM);
    return;
  }
  int lx = LEFT;
  if (l.id == LANGUAGE) {
    ui.image(LEFT, y - 2, ui.flags[c.lang]);  // 14 high, inside the line
    lx += 26;
  }
  ui.text(lx, y + 1, ui.tr(l.label), fg, true);
  std::string v = valueOf(l);
  if (moving && position) v = "< " + v + " >";
  ui.text(right - (int)latin1(v).size() * 6, y + 1, v, on ? SELTEXT : can ? CYAN : DIM, true);
}

// The line of an option, usable or greyed after a change of another one
void Ui::Options::rowOf(Id id) {
  for (int i = 0; i < COUNT; ++i)
    if (LINES[i].id == id) row(i);
}

// The sections, the one in use lit; less so while the arrows are on its options
void Ui::Options::sections() {
  for (int i = 0; i < SECTION_COUNT; ++i) {
    int y = TOP + i * STEP;
    bool on = i == section, lit = on && !inside;
    ui.box(4, y - 4, 94, 17, lit ? DARK : BLACK, lit ? SELLINE : on ? DIM : BLACK, on ? 1 : 0);
    ui.text(9, y + 1, ui.tr(SECTIONS[i]), lit ? SELTEXT : on ? WHITE : GREY, true);
  }
}

// What the selected option does, in the box below the options
void Ui::Options::helpBox() {
  // on the name of the integrations: which emulators have them
  bool note = !inside && SECTIONS[section] == S_SEC_INTEGRATIONS;
  if (!inside && !note) {
    ui.box(LEFT - 4, 155, 320 - LEFT - 2, 53, BLACK, BLACK, 0);
    return;
  }
  ui.box(LEFT - 4, 155, 320 - LEFT - 2, 53, PANEL, DIM);
  std::string h = !note && LINES[sel].id == VIDEO_MODE && c.videoAuto
                      ? netTextOf(N_HELP_VIDEO_AUTO, ui.lang)
                      : ui.tr(note ? S_HELP_INTEGRATIONS : LINES[sel].help);
  // up to four lines of 34 small characters, cut between words
  std::string all = latin1(h), cut;
  int y = 160;
  while (!all.empty() && y < 200) {
    size_t n = all.size() <= 34 ? all.size() : all.rfind(' ', 34);
    if (n == std::string::npos || n == 0) n = std::min<size_t>(34, all.size());
    // cut in the codepage of the fonts (a character a cell), drawn from UTF-8 as text() takes it
    ui.text(LEFT + 2, y, utf8(all.substr(0, n)), GREY, true);
    all = all.substr(n);
    while (!all.empty() && all[0] == ' ') all.erase(0, 1);
    y += 12;
  }
}

void Ui::Options::side() {
  ui.box(LEFT - 4, TOP - 4, 320 - LEFT, 127, BLACK, BLACK, 0);
  if (section == GROUPS) {
    int from = firstOf(section), count = sizeOf(section), last = from;
    if (first < from || sel < first) first = std::max(from, sel);
    while (place(sel) < 0) ++first;
    for (int i = first; i < from + count && place(i) >= 0; ++i) {
      last = i;
      if (!named(i)) continue;
      int y = place(i) - 14, x = LEFT + (int)latin1(ui.tr(LINES[i].group)).size() * 6 + 5;
      ui.text(LEFT, y, ui.tr(LINES[i].group), CYAN, true);
      ui.box(x, y + 4, 304 - x, 1, DIM, DIM, 0);
    }
    // where the lines on the screen are in the list
    ui.box(312, TOP - 2, 2, 122, DIM, DIM, 0);
    ui.box(311, TOP - 2 + 122 * (first - from) / count, 4, 122 * (last - first + 1) / count, CYAN, CYAN, 0);
  }
  for (int i = 0; i < COUNT; ++i)
    if (LINES[i].section == section && shown(LINES[i])) row(i);
  helpBox();
}

// The language (every text), the theme or the position of the picture changed: all again
void Ui::Options::all() {
  ui.lang = c.lang;  // the screen itself follows the language being chosen
  ui.setOrigin(c.centerX, c.centerY);
  ui.clear();
  ui.header(ui.tr(S_OPTIONS), WHITE);
  ui.box(101, 26, 1, 184, DIM, DIM, 0);
  sections();
  side();
  ui.band(214, 26, theme->bar);
  ui.band(214, 1, theme->barLine);
  ui.text(4, 222, ui.tr(moving ? S_OPT_MOVE_HELP : S_OPT_HELP), GREY, true);
  full = false;
}

// The arrows move the picture, in both directions at once
void Ui::Options::move(fabgl::VirtualKey k, bool enter, int horizontal, int vertical) {
  if (enter)
    moving = false;
  else if (k == fabgl::VK_ESCAPE) {
    c.centerX = beforeX;
    c.centerY = beforeY;
    moving = false;
  } else if (vertical || horizontal) {
    c.centerX = std::max(-16, std::min(16, c.centerX + horizontal));
    c.centerY = std::max(-16, std::min(16, c.centerY + vertical));
  } else
    return;
  full = true;
}

void Ui::Options::changeFtp(Id id) {
  std::string user = c.ftpUser, password;
  if (id == FTP_USER) {
    if (write(S_FTP_USER_PROMPT, user, false)) keepFtp(user, c.ftpPassword);
  } else if (id == FTP_PASSWORD) {
    // the one kept is not shown; left empty, it stays
    if (write(S_FTP_PASS_PROMPT, password, true) && !password.empty()) keepFtp(user, password);
  } else if (ftpWithUser()) {
    if (ui.confirm(S_FTP_Q_ANON)) keepFtp("", "");
  } else if (write(S_FTP_USER_PROMPT, user, false) && write(S_FTP_PASS_PROMPT, password, true))
    keepFtp(user, password);
  full = true;
}

// One of the settings that are turned on and off
void Ui::Options::toggle(Line const & l) {
  if (l.id == BT_ON_OFF) {
    // on or off for good needs its memory back, or kept: saved, and the menu starts again
    if (ui.confirm(S_BT_Q_RESTART)) {
      c.bluetooth = !c.bluetooth;
      if (c.save()) restartToMenu();
      c.bluetooth = !c.bluetooth;
      ui.notSaved(c);
    }
    full = true;
    return;
  }
  bool & flag = flagOf(l);
  flag = !flag;
  if (l.id == BOARD_SYNC) {
    if (!c.boardSync) c.startMsgOff = false;
    rowOf(STARTMSG);
  }
  if (l.id == CSYNC) {
    // the picture of the menu with it at once
    videoCompositeSync(c.compositeSync);
    if (!ui.setMode(ui.mode, c.centerX, c.centerY)) {
      // no memory left for a whole picture: as the other changes of video, with a restart
      if (!c.save()) ui.notSaved(c);  // the restart is needed all the same: there is no whole picture
      restartToMenu();
    }
    full = true;
  }
}

// ENTER on an option. False when what it opens is not over the options: they close, and the menu opens it
bool Ui::Options::change(Line const & l) {
  if (l.kind == CHECK)
    toggle(l);
  else if (l.id == HELP) {
    ui.help();
    full = true;
  } else if (l.id == BT_DEVICES) {
    ui.bluetooth();
    full = true;
  } else if (l.id == SLOTS || l.id == VIDEO_MODE || l.id == INFO || l.id == NUMBERS) {
    ui.open = l.id == SLOTS ? OPEN_SLOTS : l.id == INFO ? OPEN_INFO : l.id == NUMBERS ? OPEN_NUMBERS : OPEN_VIDEO;
    return false;
  } else if (l.id == CREDITS) {
    ui.credits();
    full = true;
  } else if (l.id == RESET) {
    if (ui.confirm(S_RESET_Q)) {
      if (Config::reset()) restartToMenu();
      ui.notSaved(c);
    }
    full = true;
  } else if (l.id == ROMS) {
    ui.customRoms();
    full = true;
  } else if (l.id == LANGUAGE) {
    c.lang = (Lang)((c.lang + 1) % LANG_COUNT);
    full = true;
  } else if (l.id == THEME) {
    c.theme = (c.theme + 1) % THEME_COUNT;
    setTheme(c.theme);  // seen at once
    full = true;
  } else if (l.id == AUDIO_IN) {
    // the next one, but those of the second PS/2 port when something is on it
    int at = 0;
    while (AUDIO_PINS[at] != c.audioIn) ++at;
    do at = (at + 1) % AUDIO_PIN_COUNT;
    while (inputPort1Used() && (AUDIO_PINS[at] == 26 || AUDIO_PINS[at] == 27));
    c.audioIn = AUDIO_PINS[at];
    rowOf(AUDIO_ON);
  } else if (l.id == MENU)
    c.menu = (c.menu + 1) % MENU_LAYOUT_COUNT;
  else if (l.id == VERSIONS)
    c.filter = (Filter)((c.filter + 1) % FILTER_COUNT);
  else if (l.id == AUTOBOOT)
    c.autoboot = nextStep(c.autoboot, AUTOBOOT_STEPS, 8);
  else if (l.id == SAVER)
    c.screensaver = nextStep(c.screensaver, SAVER_STEPS, 8);
  else if (l.id == SCAN)
    c.scanSeconds = c.scanSeconds < 10 ? c.scanSeconds + 1 : 2;
  else if (l.id == FTP_ACCESS || l.id == FTP_USER || l.id == FTP_PASSWORD)
    changeFtp(l.id);
  else {  // the position of the picture
    beforeX = c.centerX;
    beforeY = c.centerY;
    moving = full = true;
  }
  return true;
}

void Ui::Options::run() {
  c.readFtpPassword();                                    // the menu does not need it for anything else
  if (ui.open == OPEN_INFO || ui.open == OPEN_NUMBERS) {  // back from what they opened, where they were
    while (LINES[sel].id != (ui.open == OPEN_INFO ? INFO : NUMBERS)) ++sel;
    section = LINES[sel].section;
    used[section] = sel - firstOf(section);
    inside = true;
  }
  ui.open = OPEN_NOTHING;
  for (;;) {
    if (full) all();
    bool down = false;
    auto k = waitKeyOf(ui.ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (ui.followKeys()) full = true;  // the help names the keys of what was used
    bool enter = k == fabgl::VK_SPACE || k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER;
    int vertical = k == fabgl::VK_UP ? -1 : k == fabgl::VK_DOWN ? 1 : 0;
    int horizontal = k == fabgl::VK_LEFT ? -1 : k == fabgl::VK_RIGHT ? 1 : 0;
    if (moving) {
      move(k, enter, horizontal, vertical);
      continue;
    }
    if (k == fabgl::VK_ESCAPE || k == fabgl::VK_o || k == fabgl::VK_O) return;
    bool page = k == fabgl::VK_TAB || k == fabgl::VK_PAGEDOWN || k == fabgl::VK_PAGEUP;
    if (page || (!inside && vertical)) {
      int by = page ? (k == fabgl::VK_PAGEUP ? -1 : 1) : vertical;
      section = (section + SECTION_COUNT + by) % SECTION_COUNT;
      sel = firstOf(section) + used[section];
      if (full) continue;
      sections();
      side();
      continue;
    }
    if (inside ? horizontal < 0 : horizontal > 0 || enter) {
      inside = !inside;
      if (full) continue;
      sections();
      row(sel);
      helpBox();
      continue;
    }
    if (!inside) continue;
    int was = sel;
    if (vertical) {
      int n = sizeOf(section);
      used[section] = (used[section] + n + vertical) % n;  // round, in the same section
      sel = firstOf(section) + used[section];
      if (section == GROUPS && !full && (sel < first || place(sel) < 0)) {
        side();  // it scrolls
        continue;
      }
    } else if (!enter || !usable(LINES[sel]))
      continue;
    else if (!change(LINES[sel]))
      return;
    if (full) continue;
    if (was != sel) row(was);
    row(sel);
    helpBox();
  }
}

void Ui::options(Config & c) { Options(*this, c).run(); }

void Ui::firstLanguage(Config & c) {
  const int SECONDS = 10;
  int sel = LANG_ES;  // a choice is made anyway after the seconds: Spanish unless another one is chosen
  int64_t end = 0;
  int shown = -1;
  bool full = true;
  ps2->keyboard()->emptyVirtualKeyQueue();
  for (;;) {
    if (full) {
      // the texts follow the flag chosen
      lang = (Lang)sel;
      clear();
      header(tr(S_FIRST_LANG_TITLE), WHITE);
      image(160 - flags[sel].w * 2, 34, flags[sel], true, 4);  // big, its pixels as an 8-bit game draws them
      centered(160, 98, LANG_NAME[sel], WHITE);
      for (int i = 0; i < LANG_COUNT; ++i) {
        int x = 22 + i * 58;
        if (i == sel) box(x - 4, 124, 50, 36, DARK, SELLINE, 2);
        image(x, 128, flags[i], false, 2);
      }
      centered(160, 176, tr(S_FIRST_LANG_HELP), GREY, true);
      version();
      end = esp_timer_get_time() / 1000 + SECONDS * 1000;  // each change gives the whole time again
      shown = -1;
      full = false;
    }
    int left = (int)((end - esp_timer_get_time() / 1000 + 999) / 1000);
    if (left <= 0) break;
    if (left != shown) {
      // the time left, as a bar that empties
      shown = left;
      box(60, 196, 200, 6, BLACK, GREY, 1);
      box(60, 196, 200 * left / SECONDS, 6, AMBER, AMBER, 0);
      box(20, 206, 280, 12, BLACK, BLACK, 0);
      centered(160, 208, format(tr(S_FIRST_LANG_LEFT), left), AMBER, true);
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, 100);
    if (!down) continue;
    if (followKeys()) {  // its help, as the device used names the keys
      box(0, 172, 320, 14, BLACK, BLACK, 0);
      centered(160, 176, tr(S_FIRST_LANG_HELP), GREY, true);
    }
    if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE || k == fabgl::VK_ESCAPE) break;
    if (k == fabgl::VK_LEFT || k == fabgl::VK_UP) {
      sel = (sel + LANG_COUNT - 1) % LANG_COUNT;
      full = true;
    } else if (k == fabgl::VK_RIGHT || k == fabgl::VK_DOWN) {
      sel = (sel + 1) % LANG_COUNT;
      full = true;
    }
  }
  c.lang = lang = (Lang)sel;
}

int Ui::chooseVideo(Config & c, bool & own) {
  // who the mode is for: the menu (-1), or one of the emulators that can have its own (VIDEO_EMULATOR). An emulator
  // has one more choice, the first one: as the menu
  const int AS_MENU = -1;
  int who = -1;
  std::vector<int> choices;
  int at = 0;  // the choice pointed at
  auto current = [&]() {
    int m = who < 0 ? (int)mode : c.emulatorVideo[who];
    return m == V_CRT384_2E ? (int)V_CRT384 : m;  // 2+E is the same mode as 1+E: shown on that line
  };
  auto list = [&]() {
    choices.clear();
    if (who >= 0) choices.push_back(AS_MENU);
    for (int i = 0; i < VIDEO_COUNT; ++i)
      if (i != V_CRT384_2E) choices.push_back(i);
    at = std::find(choices.begin(), choices.end(), current()) - choices.begin();
    if (at >= (int)choices.size()) at = 0;
  };
  auto line = [&](int n) {
    int i = choices[n], y = 48 + n * 14;
    bool on = n == at;
    if (on)
      box(24, y - 2, 272, 13, DARK, SELLINE);
    else
      box(24, y - 2, 272, 13, BLACK, BLACK, 0);
    if (i != AS_MENU) text(36, y, i == V_CRT384 ? "1+E 2+E" : VIDEO_INFO[i].keys, on ? CYAN : GREY, true);
    text(96, y, i == AS_MENU ? tr(S_VIDEO_AS_MENU) : VIDEO_INFO[i].name, i == current() ? GREEN : WHITE, true);
  };
  auto target = [&]() {
    const EmulatorInfo * e = who < 0 ? nullptr : findEmulator(VIDEO_EMULATOR[who]);
    std::string name = who < 0 ? tr(S_VIDEO_MENU) : e ? e->title : VIDEO_EMULATOR[who];
    box(24, 28, 272, 14, PANEL, DIM);
    text(36, 31, tr(S_VIDEO_FOR), GREY, true);
    triangle(100, 35, 0, CYAN);
    text(110, 31, name, WHITE, true);
    triangle(114 + textChars(name) * 6, 35, 1, CYAN);
  };
  // checkbox: write the mode of the menu into the emulator settings before booting
  auto sync = [&]() {
    box(28, 176, 264, 12, BLACK, BLACK, 0);
    checkbox(30, 178, videoSync);
    // with a pad, START does it (its A chooses the mode)
    std::string label = tr(S_VIDEO_SYNC);
    const char * start = pad ? padButtonFor(PADKEY_OPTIONS, padKind, PADSCREEN_OTHER) : nullptr;
    if (pad && label.compare(0, 1, "A") == 0) label = (start ? start : "START") + label.substr(1);
    text(48, 179, label, videoSync ? WHITE : GREY, true);
  };
  auto draw = [&]() {
    clear();
    header(tr(S_VIDEO_TITLE), WHITE);
    target();
    for (int n = 0; n < (int)choices.size(); ++n) line(n);
    // the mode of an emulator is not tried, as the menu keeps its own
    if (who < 0) sync();
    centered(160, 198, tr(who < 0 ? S_VIDEO_HELP : S_VIDEO_OWN_HELP), GREY, true);
    centered(160, 212, tr(who < 0 ? S_VIDEO_BOOTKEYS : S_VIDEO_OWN_NOTE), GREY, true);
    version();
  };
  list();
  draw();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) draw();  // the help names the keys of what was used
    int was = at, count = choices.size();
    if (k == fabgl::VK_UP)
      at = (at + count - 1) % count;
    else if (k == fabgl::VK_DOWN)
      at = (at + 1) % count;
    else if (k == fabgl::VK_LEFT || k == fabgl::VK_RIGHT) {
      const int all = VIDEO_EMULATORS + 1;
      who = (who + 1 + (k == fabgl::VK_LEFT ? all - 1 : 1)) % all - 1;
      list();
      draw();
      continue;
    } else if (k == fabgl::VK_ESCAPE)
      return -1;
    else if ((k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) && who < 0)
      return choices[at];
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) {
      // kept by who called; its lines again, as the one in green changes
      own = own || c.emulatorVideo[who] != choices[at];
      c.emulatorVideo[who] = choices[at];
      for (int n = 0; n < count; ++n) line(n);
      continue;
    } else if (who < 0 &&
               (k == fabgl::VK_a || k == fabgl::VK_A || k == fabgl::VK_SPACE || k == fabgl::VK_O)) {  // O: START
      videoSync = !videoSync;
      sync();
    }
    if (was != at) {
      line(was);
      line(at);
    }
  }
}
