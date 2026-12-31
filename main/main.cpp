// Entry point of the loader: starts the board, finds a video mode, reads the card and runs the menu
// until a version of an emulator boots. The WiFi mode (net/net_main.cpp) is the same app, started
// again by a restart (restart.h).
//
// Video mode at power on: 1, 2 or 3 held with Q (VGA 60 Hz), W (VGA 50 Hz) or E (CRT 15 kHz), or 4+W
// (VGA 720x576 50 Hz), as in CPCESP. V alone, the first start or video=auto try the modes in turn.
// Keys of the menu: arrows, PgUp/PgDn and Home/End choose, ENTER boots, F filter, V video mode,
// O options, W WiFi mode, B Bluetooth, R the custom ROMs of ESPectrum, S the slots of the flash,
// I the board, X the diagnosis panel, C thanks, F1 help, DEL deletes the settings of the version,
// CTRL+ALT+DEL or F12 restart. The files on the card are described in catalog.h.
#include <algorithm>
#include <stdio.h>

#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "fabgl.h"
#include "nvsopen.h"

#include "bigstack.h"
#include "board.h"
#include "bt.h"
#include "catalog.h"
#include "config.h"
#include "customrom.h"
#include "expand.h"
#include "fault.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "hidden.h"
#include "input.h"
#include "logger.h"
#include "menu.h"
#include "netmem.h"
#include "network.h"
#include "presets.h"
#include "restart.h"
#include "room.h"
#include "sdcard.h"
#include "serialctl.h"
#ifdef LOADER_TEST_MEMORY
#include "../tools/test_memory.h"
#endif
#include "stats.h"
#include "swap.h"
#include "ui.h"
#include "vddsdio.h"
#include "zxkeyboard.h"

static constexpr int SAFE_CARD_KHZ = 19000;     // the SD clock ESPectrum uses on these boards
static constexpr int BOOT_KEYS_MS = 1500;       // how long the keys held at power on are read
static constexpr int SCAN_VIDEO = -2;           // bootKeys(): V alone, look for a mode
static constexpr int SCROLL_STEP_MS = 20;       // the computers on the selected card, and a long name
static constexpr int STATS_MS = 500;            // the diagnosis panel is updated twice a second
static constexpr int ARROW_LIT_MS = 150;        // an arrow of the version box lit after a key
static constexpr int SLOTS_ANSWER_MS = 20000;   // the question about the slots, with the auto boot on
static constexpr int MAX_WAIT_MS = 5000;        // longest wait for a key in the menu loop
static constexpr int WIFI_LOOK_MS = 300;        // the same, with the servers of the WiFi mode behind the menu
static constexpr int WIFI_START_MS = 1500;      // without a key, before they start: it takes a moment
static constexpr int BOOT_ERROR_MS = 10000;     // a failure of a boot asked by the web page stays on screen
static constexpr int RADIO_RESTART_MS = 20000;  // after a failed boot that stopped Bluetooth

static fabgl::PS2Controller PS2;
static Ui ui;
static Config config;
// The picture goes on from the WiFi mode (Screen::resume): the bar of the menu is there from the beginning
static bool resumed = false;

RTC_NOINIT_ATTR uint32_t loaderMode;
RTC_NOINIT_ATTR Starts starts;      // starts.h
void (*beforeRestart)() = nullptr;  // restart.h
static BoardInfo board;

static int64_t nowMs() { return esp_timer_get_time() / 1000; }

// What the menu shows and works on.
struct MenuState {
  std::vector<Emulator> list;
  std::vector<int> ver;  // the version shown of each emulator
  // the emulators with every version hidden, out of the menu, and the version each would show
  std::vector<Emulator> away;
  std::vector<int> awayVer;
  int sel = 0;               // the emulator selected
  std::string loaded;        // id of the version in the emulator slot; empty if none
  int countdown = 0;         // seconds left before the auto boot; 0 when off
  bool preselected = false;  // the loaded version or default= was found: auto boot allowed
  BootKeys keys;             // the boot keys the selected version is booted with
  int slot = -1;             // the slot chosen for it, -1 none
  bool asked = false;        // chosen by its number: it boots though the filter hides it
  bool cut = false;          // the card has more images than fit, and nobody was told yet
  std::string preset;        // the preset the selected version is booted with (presets.h); empty: none

  bool empty() const { return list.empty(); }  // no emulator images on the card
  Version const & selected() const { return list[sel].versions[ver[sel]]; }
  // full: the whole screen; otherwise only what changed
  void draw(bool full = true) const { ui.menu(list, ver, sel, loaded, countdown, full); }
};

// ---- what the commands of the serial port ask the menu (serialctl.h)
static MenuState * serialMenu = nullptr;

static void serialInfo(void (*put)(std::string const & line)) {
  put(std::string("board=") + (boardShortName(board) ? boardShortName(board) : ""));
  put("psram_kb=" + std::to_string(board.psramKB));
  put(std::string("video=") + VIDEO_INFO[config.video].key);
  put(std::string("language=") + LANG_CODE[config.lang]);
}

static void serialList(void (*put)(std::string const & line)) {
  if (!serialMenu) return;
  for (auto const * list : { &serialMenu->list, &serialMenu->away })
    for (auto const & e : *list)
      for (auto const & v : e.versions)
        put(v.id + "\t" + v.shown() + "\t" + (v.id == serialMenu->loaded ? "loaded" : "-") + "\t" +
            (v.hidden ? "hidden" : "-"));
}

static bool serialHas(std::string const & id) {
  if (!serialMenu) return false;
  for (auto const * list : { &serialMenu->list, &serialMenu->away })
    for (auto const & e : *list)
      for (auto const & v : e.versions)
        if (v.id == id) return true;
  return false;
}

// loader.ini, shared with the servers of the WiFi mode when they go on behind the menu
static bool saveSettings() {
  cardLock();
  bool ok = config.save();
  cardUnlock();
  networkSettings(config);
  return ok;
}

// A save nobody was told about: the menu says it, once for all of them
static bool notSavedDue = false, notSavedTold = false;
static void settingsSaved(bool ok) {
  if (ok || config.notText) return;  // that loader.ini is not a text has its own notice
  LOG("loader.ini not saved%s", Config::readOnly() ? ": it is read-only" : "");
  notSavedDue = notSavedDue || !notSavedTold;
  notSavedTold = true;
}

// ---- Keyboard ----

static void waitKey() {
  bool down = false;
  PS2.keyboard()->emptyVirtualKeyQueue();
  do waitKeyOf(PS2.keyboard(), &down, -1);
  while (!down);
}

// Waits for a key pressed, at most `ms` (-1: no limit); false if none came.
static bool waitKeyFor(int ms) {
  bool down = false;
  for (int64_t until = nowMs() + ms; ms < 0 || nowMs() < until;)
    if (waitKeyOf(PS2.keyboard(), &down, 200) != fabgl::VK_NONE && down) return true;
  return false;
}

static bool ctrlAltDown() {
  auto kb = PS2.keyboard();
  return (kb->isVKDown(fabgl::VK_LCTRL) || kb->isVKDown(fabgl::VK_RCTRL)) &&
         (kb->isVKDown(fabgl::VK_LALT) || kb->isVKDown(fabgl::VK_RALT));
}

static bool shiftDown() {
  auto kb = PS2.keyboard();
  return kb->isVKDown(fabgl::VK_LSHIFT) || kb->isVKDown(fabgl::VK_RSHIFT);
}

static bool isUpKey(fabgl::VirtualKey k) {
  return k == fabgl::VK_UP || k == fabgl::VK_PAGEUP || k == fabgl::VK_KP_PAGEUP || k == fabgl::VK_HOME ||
         k == fabgl::VK_KP_HOME;
}

static bool isDownKey(fabgl::VirtualKey k) {
  return k == fabgl::VK_DOWN || k == fabgl::VK_PAGEDOWN || k == fabgl::VK_KP_PAGEDOWN || k == fabgl::VK_END ||
         k == fabgl::VK_KP_END;
}

// ---- Start-up ----

// After the last key, before asking for the space of the card: it may take some seconds
static const int SPACE_WAIT_MS = 1000;

static bool mountCard() { return sdMount(SAFE_CARD_KHZ); }

// Remounts the card with the clock of loader.ini, or back to the safe one if the card does not answer.
static void setCardClock(int kHz) {
  if (kHz != SAFE_CARD_KHZ) {
    sdUnmount();
    if (!sdMount(kHz)) {
      LOG("SD clock %d kHz failed, using %d", kHz, SAFE_CARD_KHZ);
      if (!mountCard()) restartToMenu();
    }
  }
  LOG("SD clock %d kHz", sdClockKHz());
}

// The video mode is only set once per boot: switching it while running proved unreliable, so the
// loader restarts into itself instead.
static void startVideo(VideoMode mode) {
  int64_t t = nowMs();
  ui.begin(&PS2, mode, config.centerX, config.centerY);
  LOG("video mode %d ready in %d ms, %u bytes free", mode, (int)(nowMs() - t), (unsigned)esp_get_free_heap_size());
}

// Without a card the settings are unknown: the message in VGA until a card answers, then a restart.
static void mountCardOrWait() {
  if (mountCard()) return;
  if (!resumed) startVideo(VIDEO_VGA);
  ui.message(S_INSERT_SD);
  do vTaskDelay(pdMS_TO_TICKS(1000));
  while (!mountCard());
  restartToMenu();
}

// The board, the keyboards and joysticks, and the card. Returns when the keyboard started to be read;
// netFreed: the static memory of the WiFi code given to the heap (the menu does not use it).
static int64_t startBoard(size_t & netFreed) {
  // not where the WiFi mode is a screen of the menu: it is used then
  netFreed = bigStacksInPsram() ? 0 : netMemoryRelease();
  if ((resumed = ui.resume(&PS2))) ui.opening();
  board = detectBoard();   // before PS/2: it uses GPIO 26 and 27 for a moment
  inputBegin(PS2, board);  // keyboard and joysticks (DB9 adapter)
  if (board.zxKeyboard || board.mcpKeyboard)
    zxStart(PS2.keyboard(), board.zxKeyboard ? ZX_SHIFT_REGISTER : ZX_MCP23017);  // into the same queue
  int64_t keyboardStart = nowMs();
  mountCardOrWait();
  replaceRecover();  // before anything of the card is read
  return keyboardStart;
}

static bool iniNotText = false;   // the user has to know, and was not told yet
static bool iniUnusable = false;  // the same, told or not: the WiFi mode does not open without its settings

static void showSettings() {
  ui.lang = config.lang;
  setTheme(config.theme);
  ui.layout = config.menu;
  ui.filter = config.filter;
  ui.videoSync = config.videoSync;
  ui.verify = config.verify;
  logToCard(config.log);
}

// loader.ini, and what the board found, given to the screens and to the rest of the loader.
static void applySettings(size_t netFreed) {
  config.load();
  // the card answers, but not with the settings: tried again from its start. If they cannot be read at all, the
  // default ones are used and never saved
  for (int i = 0; config.unread && !config.notText && i < 5; ++i) {
    sdUnmount();
    mountCardOrWait();
    config.load();
  }
  iniNotText = iniUnusable = config.notText;
  if (!config.unread && !config.created && !config.videoAuto)
    starts.picture(config.video, config.centerX, config.centerY, config.compositeSync, config.lang);
  config.movePasswords();
  showSettings();
  setCardClock(config.sdKHz);
  // reset reason (esp_system.h): 1 power on, 3 software, 4 panic, 5-7 watchdogs, 9 brownout
  esp_reset_reason_t reason = esp_reset_reason();
  LOG("version %s, autoboot %d s, video %d, try %d, reset reason %d", esp_ota_get_app_description()->version,
      config.autoboot, config.video, config.videoTry, (int)reason);
  if (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_BROWNOUT)
    LOG("the loader was restarted by a fault (reason %d)", (int)reason);
  else if (reason == ESP_RST_WDT)  // seen on the TTGO VGA32 each time it is switched on
    LOG("restarted by the RTC watchdog: usual after switching on with a card in, a fault only if it was running");
  if (resumed) LOG("back from the WiFi mode: %d ms without a picture", Screen::blackMs());
  faultAtStart("menu");  // the fault that restarted it, to the log and to the card (faultlog.h)
  LOG("memory: %u bytes of the WiFi code given to the heap, %u free", (unsigned)netFreed,
      (unsigned)esp_get_free_heap_size());
  board.sdMiso = sdMisoPin();
  classifyBoard(board);
  if (config.ps2Port2) inputStartPort1(board);  // the second PS/2 port, unless ps2_port2=off
  ui.board = boardShortName(board) ? boardShortName(board) : "";
  ui.membrane = board.zxKeyboard || board.mcpKeyboard;
  ui.keyboard = inputKeyboard();  // port 0 answered its reset (port 1 may tell later)
  LOG("PS/2 keyboard %s", ui.keyboard ? "found" : "not found yet");
  hostBoard.psramKB = board.psramKB;
  dbStart();  // the list of known images of the card, when newer than the one built in
  hostBoard.board = board.board;
  hostBoard.espectrumPlus = board.board == BOARD_ESPECTRUM_PLUS;
  hostBoard.zxBoard = board.zxKeyboard || board.mcpKeyboard;
  LOG("%s", boardSummary(board).c_str());
}

// ---- Video mode ----

// Keys held at power on, as in the emulators: 1, 2 or 3 and Q, W or E, or 4+W. Returns the mode,
// -1 if none, or SCAN_VIDEO for V alone.
static int bootKeys(int64_t until) {
  auto kb = PS2.keyboard();
  int digit = 0;
  char letter = 0;
  std::string seen;  // for the log: what the keyboard sent
  do {
    bool down = false;
    fabgl::VirtualKey k;
    while ((k = kb->getNextVirtualKey(&down, 0)) != fabgl::VK_NONE) {
      if (!down) continue;
      if (seen.size() < 60) seen += std::to_string((int)k) + " ";
      switch (k) {
      case fabgl::VK_1: digit = 1; break;
      case fabgl::VK_2: digit = 2; break;
      case fabgl::VK_3: digit = 3; break;
      case fabgl::VK_4: digit = 4; break;
      case fabgl::VK_q:
      case fabgl::VK_Q: letter = 'Q'; break;
      case fabgl::VK_w:
      case fabgl::VK_W: letter = 'W'; break;
      case fabgl::VK_e:
      case fabgl::VK_E: letter = 'E'; break;
      case fabgl::VK_v:
      case fabgl::VK_V: letter = 'V'; break;
      default: break;
      }
    }
    // a digit already down before the keyboard started sends no key: read its state too
    static const fabgl::VirtualKey DIGITS[] = { fabgl::VK_1, fabgl::VK_2, fabgl::VK_3, fabgl::VK_4 };
    for (int i = 0; i < 4; ++i)
      if (kb->isVKDown(DIGITS[i])) digit = i + 1;
    if (digit && letter && letter != 'V') {
      LOG("boot keys: %d+%c (keys %s)", digit, letter, seen.c_str());
      return videoFromKeys(digit, letter);
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    // a PS/2 keyboard next to one of the board answers later (inputBegin): its keys count too
    if (inputPort0At()) until = std::max(until, inputPort0At() + BOOT_KEYS_MS);
  } while (nowMs() < until);
  LOG("boot keys: none complete, keyboard %s, keys seen: %s", kb->isKeyboardAvailable() ? "ok" : "not answering",
      seen.empty() ? "none" : seen.c_str());
  return letter == 'V' || kb->isVKDown(fabgl::VK_v) || kb->isVKDown(fabgl::VK_V) ? SCAN_VIDEO : -1;
}

// Tries the modes one by one (VideoScan) until a key is pressed: any key or button, as the fire button of a joystick
// of one button is not ENTER, and whoever sees the picture keeps it. False if nobody pressed one: the mode left on the
// screen, the first one, was chosen by nobody.
static bool scanVideo(VideoMode & mode) {
  VideoScan scan;
  mode = scan.mode();
  ui.begin(&PS2, mode, config.centerX, config.centerY);
  ui.loadImages({});
  PS2.keyboard()->emptyVirtualKeyQueue();
  for (;;) {
    LOG("video scan: %s", VIDEO_INFO[mode].key);
    int64_t end = nowMs() + config.scanSeconds * 1000;
    for (int shown = -1;;) {
      int left = (int)((end - nowMs() + 999) / 1000);
      if (left <= 0) break;
      if (left != shown) ui.scanScreen(shown = left);
      bool down = false;
      auto k = waitKeyOf(PS2.keyboard(), &down, 100);
      if (down && k != fabgl::VK_NONE) return true;
    }
    bool more = scan.next();
    mode = scan.mode();
    ui.setMode(mode, config.centerX, config.centerY);
    if (!more) return false;
  }
}

// The search ended without an answer: it is not done again when the loader restarts by itself (from the WiFi mode, a
// version chosen on the page...), only after the board is switched on or reset. In RTC memory, as loaderMode
static constexpr uint32_t NOBODY_CHOSE = 0x4E564944;
static RTC_NOINIT_ATTR uint32_t videoUnanswered;

static void saveVideoMode(VideoMode mode) {
  config.video = mode;
  config.videoAuto = false;
  videoUnanswered = 0;
  sdFindFree();
  settingsSaved(config.save());
}

// Saves `mode` in loader.ini to be tried, and restarts to show it. The one on the screen after a search nobody
// answered is there to be seen: chosen now.
static void tryVideoMode(int mode) {
  if (mode >= 0 && config.videoAuto && mode == ui.shown()) {
    saveVideoMode((VideoMode)mode);
    return;
  }
  if (mode < 0 || mode == ui.shown() || (mode == V_CRT384 && ui.shown() == V_CRT384_2E)) return;
  config.videoTry = mode;
  if (config.save()) restartToMenu();
  config.videoTry = -1;
  ui.notSaved(config);  // and not tried
}

// Starts the video mode of this boot: the keys held at power on (they win over everything and need
// no confirmation: they are the way back to a picture), a mode being tried after the V key, a search
// of the modes, or the one of loader.ini. trying: the mode must be confirmed in the menu.
static VideoMode startVideoMode(int64_t keyboardStart, bool & trying) {
  trying = false;
  if (resumed) {  // the picture is there, and nobody holds keys to choose another
    if (config.video == ui.shown() && !config.videoAuto && config.videoTry < 0 && !config.created) return config.video;
    restartToMenu();
  }
  int forced = bootKeys(keyboardStart + BOOT_KEYS_MS);
  if (forced >= 0) {
    LOG("video mode %s forced with %s", VIDEO_INFO[forced].key, VIDEO_INFO[forced].keys);
    config.videoTry = -1;
    saveVideoMode((VideoMode)forced);
  }
  trying = config.videoTry >= 0;
  VideoMode mode = trying ? (VideoMode)config.videoTry : config.video;
  if (trying) {
    // forgotten before it is shown: a reset or a power cut goes back to the old mode
    config.videoTry = -1;
    if (!config.save()) {
      // it could not be forgotten: it would be shown at every start, with a restart after each one
      LOG("video mode %s not tried: loader.ini cannot be saved", VIDEO_INFO[mode].key);
      settingsSaved(false);
      trying = false;
      mode = config.video;
    }
  }
  if (videoUnanswered == NOBODY_CHOSE && esp_reset_reason() != ESP_RST_SW) videoUnanswered = 0;
  bool search = config.created || (config.videoAuto && videoUnanswered != NOBODY_CHOSE);
  if (forced == SCAN_VIDEO || (forced < 0 && !trying && search)) {
    bool chosen = scanVideo(mode);
    ui.keepMode();
    if (chosen) {
      LOG("video mode %s chosen in the search", VIDEO_INFO[mode].key);
      saveVideoMode(mode);
    } else {
      // video= stays as it was, auto or the one the user had: this mode is only for now
      LOG("video search without an answer: %s until one is chosen", VIDEO_INFO[mode].key);
      if (config.videoAuto) {
        config.video = mode;
        videoUnanswered = NOBODY_CHOSE;
      }
    }
  } else
    startVideo(mode);
  if (config.created) {
    // the first start: the language, by its flag (then in the options, O)
    ui.loadImages({});
    ui.firstLanguage(config);
    ui.lang = config.lang;
    LOG("language %s chosen at the first start", LANG_CODE[config.lang]);
    settingsSaved(config.save());
  }
  return mode;
}

// ---- Catalogue ----

// The emulators with every version hidden leave the menu (m.away), and come back when one is shown again; the
// selected one stays so if it is still there. To be called when what is hidden or shown changes
static void arrange(MenuState & m) {
  std::string key = m.empty() ? "" : m.list[m.sel].key;
  bool moved = false;
  for (auto const & e : m.list) moved = moved || !emulatorShown(e);
  for (auto const & e : m.away) moved = moved || emulatorShown(e);
  ui.allHidden = false;
  if (moved) {
    std::vector<std::pair<Emulator, int>> all;
    for (size_t i = 0; i < m.list.size(); ++i) all.push_back({ std::move(m.list[i]), m.ver[i] });
    for (size_t i = 0; i < m.away.size(); ++i) all.push_back({ std::move(m.away[i]), m.awayVer[i] });
    std::stable_sort(all.begin(), all.end(),
                     [](std::pair<Emulator, int> const & a, std::pair<Emulator, int> const & b) {
                       return emulatorBefore(a.first, b.first);
                     });
    m.list.clear(), m.ver.clear(), m.away.clear(), m.awayVer.clear();
    for (auto & e : all) {
      bool shown = emulatorShown(e.first);
      (shown ? m.ver : m.awayVer).push_back(e.second);
      (shown ? m.list : m.away).push_back(std::move(e.first));
    }
    ui.loadImages(m.list);
  }
  ui.allHidden = m.list.empty() && !m.away.empty();
  m.sel = std::max(0, std::min(m.sel, (int)m.list.size() - 1));
  for (int i = 0; i < (int)m.list.size(); ++i)
    if (m.list[i].key == key) m.sel = i;
}

// The hidden version kept in view (hiddenKeep) goes once it is not the selected one. True if it went
static bool dropKept(MenuState & m) {
  if (hiddenKept().empty() || (!m.empty() && m.selected().id == hiddenKept())) return false;
  hiddenKeep("");
  arrange(m);
  return true;
}

// Selects a version by its id, also of an emulator out of the menu, which comes back for it. False if it is not there
static bool selectId(MenuState & m, std::string const & id) {
  for (int i = 0; i < (int)m.away.size(); ++i)
    for (auto const & v : m.away[i].versions)
      if (v.id == id) {
        hiddenKeep(id);
        arrange(m);
        i = m.away.size();
        break;
      }
  for (int i = 0; i < (int)m.list.size(); ++i)
    for (int j = 0; j < (int)m.list[i].versions.size(); ++j)
      if (m.list[i].versions[j].id == id) {
        m.sel = i;
        m.ver[i] = j;
        return true;
      }
  return false;
}

// Moves the selected version to one the filter shows.
static void applyFilter(MenuState & m) {
  if (m.empty()) return;
  m.ver[m.sel] = snapVersion(visibleVersions(m.list[m.sel], ui.filter, m.loaded, ui.pinned), m.ver[m.sel]);
  saveCompatCache(m.list);
}

// The menu again after a version that did not boot: one chosen by its number may be hidden by the filter
static void backToMenu(MenuState & m) {
  m.asked = false;
  if (!hiddenKept().empty()) {  // chosen by its number, of an emulator out of the menu
    hiddenKeep("");
    arrange(m);
  }
  applyFilter(m);
  m.draw();
}

// What is in the flash now: the version loaded and, on a board with slots, the others flashed.
static void readFlash(MenuState & m) {
  m.loaded = loadedId();
  ui.flashed = flashedIds();
}

// The emulators with at least one image, one card each, with the fingerprints, what each image needs and the
// dates that put the versions in order: before any version is chosen by its place
static void listCard(MenuState & m) {
  int64_t t = nowMs();
  createFolders();
  catalogKeepFree(ROOM_MENU);
  m.list = scanCatalog();
  m.away.clear();
  m.awayVer.clear();
  int hidden = markHidden(m.list);
  if (hidden) LOG("%d versions hidden", hidden);
  m.cut = catalogCut();
  if (m.cut) LOG("too many images on the card: only the newest ones are listed");
  int64_t scanned = nowMs();
  loadFingerprints(m.list);
  LOG("%d emulators found in %d ms, fingerprints in %d ms", (int)m.list.size(), (int)(scanned - t),
      (int)(nowMs() - scanned));
}

// The emulators on the card, in the selection of the menu. Only its bar is on the screen meanwhile.
// quiet: not even that, for a change of the card while the menu is on it. listed: m.list is there
static void readCard(MenuState & m, bool quiet = false, bool listed = false) {
  if (!quiet) ui.opening();
  int64_t t = nowMs();
  if (!listed) listCard(m);
  // the version shown first: the loaded one, else the last booted or the default of each emulator;
  // default= in loader.ini wins over both
  readFlash(m);
  m.ver.assign(m.list.size(), 0);
  for (int i = 0; i < (int)m.list.size(); ++i) {
    int last = rememberedVersion(m.list[i]);
    m.ver[i] = last >= 0 ? last : defaultVersion(m.list[i]);
    for (int j = 0; j < (int)m.list[i].versions.size(); ++j)
      if (m.list[i].versions[j].id == m.loaded) {
        m.sel = i;
        m.ver[i] = j;
        m.preselected = true;
      }
  }
  if (!config.defaultBoot.empty()) {
    int e, v;
    if (findVersion(m.list, config.defaultBoot, e, v)) {
      m.sel = e;
      if (v >= 0) m.ver[e] = v;
      ui.pinned = m.list[e].versions[m.ver[e]].id;
      m.preselected = true;
    } else
      LOG("default=%s not found", config.defaultBoot.c_str());
  }
  // a hidden version that boots by itself is seen meanwhile; an emulator with all of them hidden is not in the menu
  hiddenKeep(!m.empty() && m.preselected && config.autoboot && m.selected().hidden ? m.selected().id : "");
  arrange(m);
  ui.loadImages(m.list);
  applyFilter(m);
  LOG("card read in %d ms, loaded: %s", (int)(nowMs() - t), m.loaded.empty() ? "none" : m.loaded.c_str());
}

// ---- Booting ----

// reset_button_off is taken by the first emulator booted that has the setting (read in its image).
// It is saved as off before booting, since the emulator starts at once, and given back if the boot
// fails.
static bool takeResetButtonOff(Version const & v) {
  if (!config.resetButtonOff || v.features < 0 || !(v.features & FEATURE_RST_BUTTON)) return false;
  config.resetButtonOff = false;
  settingsSaved(config.save());
  return true;
}

static void giveBackResetButtonOff(bool taken) {
  if (!taken) return;
  config.resetButtonOff = true;
  settingsSaved(config.save());
}

// The answers of the menu while it flashes a version asked for on the web page: nobody may be at the
// board, so the questions answer themselves (the settings of another version are copied; damaged
// settings or images are not used, and the flashing stops).
struct WebAnswers : SwapUi {
  void step(Str s, std::string const & detail) override { ui.step(s, detail); }
  const char * translate(Str s) override { return ui.translate(s); }
  Lang language() override { return ui.lang; }
  void progress(int percent) override { ui.progress(percent); }
  bool confirmCopy(std::string const & fromId) override {
    LOG("web: settings of %s copied", fromId.c_str());
    return true;
  }
  bool confirmReplace(std::vector<std::string> const & names) override {
    for (auto const & name : names) LOG("web: %s gives its slot", name.c_str());
    return true;
  }
  bool confirm(Str question) override {
    LOG("web: question %d answered no", (int)question);
    return false;
  }
  void notice(Str s) override { ui.notice(s); }
};

// Flashes the version `v` and, if `boot`, starts it (then it does not return); otherwise returns after
// flashing. slot: the one chosen by hand, or -1. reset_button_off goes to it when it has the setting.
static Failure launchVersion(Version const & v, SwapUi & answers, bool shareBluetooth, bool boot, int slot = -1,
                             BootKeys keys = {}, void (*quiet)() = nullptr, std::string const & preset = "") {
  LaunchSettings s;
  s.slot = slot;
  s.preset = preset;
  s.quiet = quiet;
  if (quiet) s.quietSoon = bluetoothStopSoon;
  // the mode of its own of the emulator, always; else the one of the menu, if asked for (video_sync): one chosen by
  // nobody (video=auto) is not given to the emulator, which has its own
  const int own = config.videoOf(emulatorKey(v.id));
  s.videoMode = own >= 0 ? own : config.videoSync && !config.videoAuto ? config.video : -1;
  s.keys = keys;
  // composite sync goes with a CRT mode: the one of the emulator, or the one of the menu
  s.compositeSync =
      (own >= 0 || config.videoSync) && isCrtMode(own >= 0 ? own : (int)config.video) ? config.compositeSync : -1;
  if (own >= 0) LOG("%s starts in its own video mode, %s", v.id.c_str(), VIDEO_INFO[own].key);
  s.joystick = config.joystickSync;
  s.bluetooth = shareBluetooth;
  s.resetButtonOff = takeResetButtonOff(v);
  s.easterEggs = config.easterEggs;
  s.boardSync = config.boardSync;
  s.startMsgOff = config.boardSync && config.startMsgOff;
  s.audioIn = config.audioIn;
  s.audioOn = config.audioOn;
  bool resetOff = s.resetButtonOff;
  Failure failure = launch(v, answers, s, boot);
  if (failed(failure)) giveBackResetButtonOff(resetOff);
  return failure;
}

// The WiFi mode: the same app, started again with all the memory for WiFi. Its page is not drawn here: seen
// before the moment without a picture and again after it, it seemed to come twice.
[[noreturn]] static void toNetwork() {
  ui.wifiFor(config);
  ui.keep(config);
  restartToNetwork();
}

// A version chosen on the web page of the WiFi mode (/api/boot) or over the serial port: "<id>" boots it, "<id>\tflash"
// flashes it and goes back to the WiFi mode. After it, "\t<slot>" if one was chosen, and "\tpreset=<name>" at the end
// when the menu left it for after a restart with a preset.
static void webRequest(MenuState & m) {
  FILE * f = fopen(BOOT_REQUEST, "rb");
  if (!f) return;
  char line[160] = "";
  if (!fgets(line, sizeof(line), f)) line[0] = 0;
  fclose(f);
  remove(BOOT_REQUEST);
  std::string request = line, id = request.substr(0, request.find('\t')), preset;
  while (!request.empty() && (request.back() == '\n' || request.back() == '\r')) request.pop_back();
  size_t named = request.find("\tpreset=");
  if (named != std::string::npos) {
    preset = request.substr(named + 8);
    request.erase(named);
  }
  bool stay = request.find("\tflash") != std::string::npos;
  size_t last = request.rfind('\t');
  int slot = last != std::string::npos && isdigit((uint8_t)request[last + 1]) ? atoi(&request[last + 1]) : -1;
  Version const * version = nullptr;
  // also of an emulator that is out of the menu with all its versions hidden: who asks knows its id
  for (auto const * list : { &m.list, &m.away })
    for (auto const & e : *list)
      for (auto const & v : e.versions)
        if (v.id == id) version = &v;
  LOG("web: %s %s%s", stay ? "flash" : "boot", id.c_str(), version ? "" : " (not found)");
  if (!version) {
    if (stay) toNetwork();
    return;
  }
  m.draw();
  WebAnswers answers;
  Failure failure =
      launchVersion(*version, answers, config.bluetoothShare && config.bluetooth, !stay, slot, {}, nullptr, preset);
  if (failed(failure)) {
    ui.error(failure);
    waitKeyFor(BOOT_ERROR_MS);
  }
  if (stay) toNetwork();  // flashed (or not, as the screen and the log say): back to the page
  readFlash(m);
}

// A new version of the loader left on the card by the WiFi mode (or the second step of its
// installation). Only returns when there is nothing to install, or on failure.
static void installLoaderUpdate(MenuState & m) {
  // nothing to do, as nearly always: the menu is drawn once, when everything is ready
  if (!loaderUpdatePending() && !restoreAfterUpdatePending()) return;
  m.draw();
  Failure f = updateLoader(ui);
  if (!failed(f)) f = restoreAfterUpdate(ui, LaunchSettings());
  if (failed(f)) {
    ui.error(f);
    waitKey();
  }
  readFlash(m);  // none after the first step of an update that failed later
  m.draw();
}

// The checks before booting the selected version; false if it must not boot now.
static bool readyToBoot(MenuState & m, FingerprintWorker & fingerprints) {
  if (m.empty()) return false;
  Version const & v = m.selected();
  // none of the kind, unless it was chosen in its slot or by its number
  bool inSlot = m.asked || std::find(ui.flashed.begin(), ui.flashed.end(), v.id) != ui.flashed.end();
  if (!inSlot && visibleVersions(m.list[m.sel], ui.filter, m.loaded, ui.pinned).empty()) return false;
  if (v.app()) {
    // an update file (.upg) is only known by its fingerprint: computed now if it is not yet, and one
    // the database does not know is only flashed if the user says so
    if (v.check == CHECK_PENDING) {
      ui.step(S_WAIT, v.shown());
      while (v.check == CHECK_PENDING && !fingerprints.skips(v) && !fingerprints.idle(m.list))
        fingerprints.step(m.list, &v, 65536);
    }
    LOG("update file %s: fingerprint %d, version %s", v.id.c_str(), v.check, v.shown().c_str());
    if (v.check != CHECK_OFFICIAL && v.check != CHECK_KNOWN && !ui.confirm(S_Q_FORCE)) return false;
  } else if (config.verify && v.check == CHECK_MISMATCH && !ui.confirm(S_Q_MISMATCH))
    return false;
  return true;
}

// The pads are let go and the radio stops: the flash is written with nothing else running. launch()
// calls it when its questions are answered (a Bluetooth pad answers them too).
static bool radioStopped = false;
static void stopRadio() {
  if (!bluetoothStop()) return;
  radioStopped = true;
  LOG("Bluetooth stopped");
}

// Flashes and boots the selected version; on failure says why and comes back to the menu.
static void bootSelected(MenuState & m, FingerprintWorker & fingerprints, int slot = -1) {
  fingerprints.stop();  // the card is needed for flashing
  if (networkRunning()) {
    if (networkBusy()) {  // chosen with its number, or in its slot
      ui.notice(S_NET_BUSY);
      backToMenu(m);
      return;
    }
    ui.step(S_WAIT, m.selected().shown());
    networkStop();  // all the memory, and the card at its clock
    ui.wifiMark = 0;
  }
  rememberVersion(m.selected().id);
  BtStatus bt = bluetoothStatus();
  bool radio = bt == BT_ON || bt == BT_STARTING;
  radioStopped = false;
  // Without PSRAM the memory Bluetooth took does not come back, and unzipping an image needs 47 KB of
  // the 47 left: the menu starts again and flashes it before Bluetooth, as a version chosen on the page
  // (not the one already in the emulator slot, which starts without opening its file)
  Version const & chosen = m.selected();
  if (radio && hostBoard.psramKB <= 0 && !chosen.entry.empty() && !inEmulatorSlot(chosen)) {
    FILE * f = fopen(BOOT_REQUEST, "wb");
    if (f) {
      fprintf(f, slot < 0 ? "%s\tboot" : "%s\tboot\t%d", chosen.id.c_str(), slot);
      if (!m.preset.empty()) fprintf(f, "\tpreset=%s", m.preset.c_str());
      fputc('\n', f);
      fclose(f);
      stopRadio();
      LOG("%s is in a zip: flashed after a restart, without Bluetooth", chosen.id.c_str());
      ui.step(S_WAIT);
      restartToMenu();
    }
  }
  ui.error(launchVersion(m.selected(), ui, config.bluetoothShare && radio, true, slot, m.keys, stopRadio, m.preset));
  // Bluetooth only comes back with a restart: after a key, or by itself (a pad cannot press one now)
  if (radioStopped) {
    waitKeyFor(RADIO_RESTART_MS);
    restartToMenu();
  }
  waitKey();
  readFlash(m);
  PS2.keyboard()->emptyVirtualKeyQueue();
  backToMenu(m);
}

// ---- Menu loop ----

// What changes by itself while the menu waits for keys, logged and shown at the foot of the menu.
struct Watch {
  int btRevision = -1, btState = -1;
  bool btKeyboardPaired = false;

  // A keyboard the emulators read besides the membrane: a PS/2 one, or a Bluetooth one they get. With it
  // an emulator that does not read the membrane (MSPX) is not warned about (catalog.h, otherKeyboard).
  void otherKeyboard(MenuState const & m) {
    bool other =
        inputKeyboard() || (btKeyboardPaired && config.bluetooth && config.bluetoothShare && hostBoard.psramKB != 0);
    if (other == hostBoard.otherKeyboard) return;
    hostBoard.otherKeyboard = other;
    if (hostBoard.zxBoard) LOG("a keyboard besides the membrane: %s", other ? "yes" : "no");
    m.draw();
  }

  // Bluetooth pads connected or paired: logged, and the mark at the foot of the menu.
  void bluetooth(MenuState const & m) {
    if (bluetoothRevision() == btRevision) return;
    btRevision = bluetoothRevision();
    BtPad pads[BT_PADS_MAX];
    int count = bluetoothPads(pads), connected = 0;
    for (int i = 0; i < count; ++i) connected += pads[i].seat >= 0;
    BtStatus status = bluetoothStatus();
    int mark = status == BT_ON || status == BT_STARTING ? (bluetoothPairingLeft() > 0 ? 2 : 1) : 0;
    int state = (int)status * 10000 + mark * 1000 + count * 10 + connected;  // what the log says
    if (state != btState) {
      btState = state;
      for (int i = 0; i < count; ++i)
        if (pads[i].seat >= 0)
          LOG("Bluetooth %s %s: %s", pads[i].keyboard ? "keyboard" : "pad",
              pads[i].keyboard ? "" : std::to_string(pads[i].seat + 1).c_str(), pads[i].name);
      LOG("Bluetooth status %d%s, %d paired, %d connected, %u bytes free, largest block %u", (int)status,
          mark == 2 ? " (pairing)" : "", count, connected, (unsigned)esp_get_free_heap_size(),
          (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
    bool keyboard = false;
    btKeyboardPaired = false;
    for (int i = 0; i < count; ++i) {
      keyboard = keyboard || (pads[i].keyboard && pads[i].seat >= 0);
      btKeyboardPaired = btKeyboardPaired || pads[i].keyboard;
    }
    otherKeyboard(m);
    if (mark != ui.btMark || connected != ui.btConnected || keyboard != ui.btKeyboard) {
      ui.btMark = mark;
      ui.btConnected = connected;
      ui.btKeyboard = keyboard;
      m.draw();
    }
  }

  // A joystick shows itself with its first button: logged and marked at the foot of the menu, whose
  // texts name the keys of what was used last, joystick or keyboard.
  void inputs(MenuState const & m) {
    if (ui.followSpace()) ui.foot();
    bool mouse = inputMousePorts() != 0;
    if (inputPads() == ui.pads && inputPadTypes() == ui.padTypes && inputPadLast() == ui.pad &&
        inputPadKind() == ui.padKind && inputKeyboard() == ui.keyboard && mouse == ui.ps2Mouse)
      return;
    for (int p = 0; p < 2; ++p) {
      int type = inputPadTypes() >> (4 * p) & 15;
      if (type != (ui.padTypes >> (4 * p) & 15))
        LOG("joystick %d: %s", p + 1,
            type == PADTYPE_MEGADRIVE   ? "Mega Drive pad (DB9 adapter)"
            : type == PADTYPE_BLUETOOTH ? "Bluetooth pad"
                                        : "joystick (DB9 adapter)");
    }
    ui.pads = inputPads();
    ui.padTypes = inputPadTypes();
    ui.ps2Mouse = mouse;
    ui.pad = inputPadLast();
    ui.padKind = inputPadKind();
    if (inputKeyboard() && !ui.keyboard) LOG("PS/2 keyboard found");
    ui.keyboard = inputKeyboard();
    otherKeyboard(m);
    m.draw();
  }
};

static void showOptions() {
  ui.options(config);
  // saved and applied at once
  ui.lang = config.lang;
  ui.layout = config.menu;
  ui.verify = config.verify;
  ui.videoSync = config.videoSync;
  ui.filter = config.filter;
  logToCard(config.log);
  if (!saveSettings()) ui.notSaved(config);
  LOG("options: language %s, verify %d, video sync %d, csync %d, joystick sync %d, board sync %d, start message off "
      "%d, audio input %d, on %d, "
      "log %d, loader offer %d, update check %d, prereleases %d, autoboot %d, screen saver %d min, scan %d s, center "
      "%d %d",
      LANG_CODE[config.lang], config.verify, config.videoSync, config.compositeSync, config.joystickSync,
      config.boardSync, config.startMsgOff, config.audioIn, config.audioOn, config.log, config.loaderOffer,
      config.updateCheck, config.updatePrereleases, config.autoboot, config.screensaver, config.scanSeconds,
      config.centerX, config.centerY);
}

// The slots of the flash (S, or the options). True to boot the selected version. A board with more flash
// and no slots yet is asked about them again: after a restart, with nothing else running.
static bool openSlots(MenuState & m) {
  networkStop();  // the flash is written; the menu starts it again
  if (canExpand()) {
    askSlots();
    restartToMenu();
  }
  std::string id;
  bool any = !m.empty() && !visibleVersions(m.list[m.sel], ui.filter, m.loaded, ui.pinned).empty();
  bool boot = ui.slots(m.list, any ? &m.selected() : nullptr, id, m.slot);
  readFlash(m);
  if (boot) selectId(m, id);
  return boot;
}

// DEL deletes the settings saved for the selected version, after asking; CTRL+ALT+DEL restarts the
// loader, as ESPectrum does with the ESP32.
static void deleteSettings(MenuState & m) {
  if (ctrlAltDown()) restartToMenu();
  if (m.empty() || !ui.confirm(S_Q_RESET)) return;
  Failure f = resetSettings(m.selected());
  if (failed(f)) {
    ui.error(f);
    waitKey();
  } else
    ui.notice(S_RESET_DONE);
}

// The video modes (V, or the options): the one chosen is tried after a restart
static void openVideo() {
  bool own = false;  // the mode of an emulator was changed
  int chosen = ui.chooseVideo(config, own);
  if (own)
    LOG("video modes of the emulators (-1: as the menu): %d %d %d", config.emulatorVideo[0], config.emulatorVideo[1],
        config.emulatorVideo[2]);
  if (ui.videoSync != config.videoSync || own) {
    config.videoSync = ui.videoSync;
    if (!saveSettings()) {
      ui.notSaved(config);
      return;
    }
  }
  tryVideoMode(chosen);
}

static void openInfo(MenuState const & m) {
  int versions = 0;
  for (auto const & e : m.list) versions += e.versions.size();
  ui.info(board, m.list.size(), versions);
}

// What the number keys start (N, or the options)
static void openNumbers(MenuState const & m) {
  if (ui.numberKeys(m.list, m.loaded, config) && !saveSettings()) ui.notSaved(config);
}

// The card read again with the version selected kept
static void readAgain(MenuState & m, bool quiet) {
  std::string shown = m.empty() ? "" : m.selected().id;
  m.sel = 0;
  readCard(m, quiet);
  for (int i = 0; i < (int)m.list.size(); ++i)
    for (int j = 0; j < (int)m.list[i].versions.size(); ++j)
      if (m.list[i].versions[j].id == shown) {
        m.sel = i;
        m.ver[i] = j;
      }
  dropKept(m);
  applyFilter(m);
}

// loader.ini read again after the web page may have changed it. True if something needs a restart: it is only
// looked at when the loader starts
static bool readSettingsAgain() {
  Config was = config;
  cardLock();  // the servers use the list of emulators it gives
  config = Config();
  config.load();
  iniNotText = iniUnusable = config.notText;
  if (config.unread) config = was;
  cardUnlock();
  if (config.centerX != was.centerX || config.centerY != was.centerY) ui.setOrigin(config.centerX, config.centerY);
  showSettings();
  networkSettings(config);
  return config.video != was.video || config.videoAuto != was.videoAuto || config.videoTry != was.videoTry ||
         config.compositeSync != was.compositeSync || config.bluetooth != was.bluetooth ||
         config.bluetoothShare != was.bluetoothShare || config.ps2Port2 != was.ps2Port2 || config.sdKHz != was.sdKHz;
}

// With the servers behind the menu a restart would leave the page without an answer: when the WiFi mode is left
static bool restartDue = false;

// The WiFi mode as one more screen, and what it may have changed: the settings and the card
static void openNetwork(MenuState & m) {
  while (networkPage(ui, board)) {}
  if (readSettingsAgain() || restartDue) {
    LOG("settings changed in the WiFi mode that need a restart");
    restartToMenu();
  }
  readAgain(m, false);
}

// A key pressed in the menu. Returns true if the selected version must boot; partial: only what
// changed has to be drawn again.
// A digit and a letter held together: the boot keys of the emulators (see BootKeys). Either can come
// last, but W alone opens the WiFi mode, so the digit first is the safe way.
static BootKeys bootKeysOf(fabgl::VirtualKey k) {
  static const char LETTERS[] = "QWEZ";
  static const fabgl::VirtualKey UPPER[] = { fabgl::VK_Q, fabgl::VK_W, fabgl::VK_E, fabgl::VK_Z };
  static const fabgl::VirtualKey LOWER[] = { fabgl::VK_q, fabgl::VK_w, fabgl::VK_e, fabgl::VK_z };
  static const fabgl::VirtualKey DIGITS[] = { fabgl::VK_1, fabgl::VK_2, fabgl::VK_3, fabgl::VK_4 };
  auto kb = PS2.keyboard();
  BootKeys keys;
  for (int i = 0; i < 4; ++i) {
    if (k == UPPER[i] || k == LOWER[i] || kb->isVKDown(UPPER[i]) || kb->isVKDown(LOWER[i])) keys.letter = LETTERS[i];
    if (k == DIGITS[i] || kb->isVKDown(DIGITS[i])) keys.digit = i + 1;
  }
  bool isDigit = std::find(std::begin(DIGITS), std::end(DIGITS), k) != std::end(DIGITS);
  bool isLetter = std::find(std::begin(UPPER), std::end(UPPER), k) != std::end(UPPER) ||
                  std::find(std::begin(LOWER), std::end(LOWER), k) != std::end(LOWER);
  return keys && (isDigit || isLetter) ? keys : BootKeys{};
}

// 1-9 for a digit of the top row or the keypad, 0 for any other key.
static int digitOf(fabgl::VirtualKey k) {
  if (k >= fabgl::VK_1 && k <= fabgl::VK_9) return k - fabgl::VK_1 + 1;
  if (k >= fabgl::VK_KP_1 && k <= fabgl::VK_KP_9) return k - fabgl::VK_KP_1 + 1;
  return 0;
}

// The digit down now, 0 if none.
static int digitHeld() {
  auto kb = PS2.keyboard();
  for (int i = 0; i < 9; ++i)
    if (kb->isVKDown((fabgl::VirtualKey)(fabgl::VK_1 + i)) || kb->isVKDown((fabgl::VirtualKey)(fabgl::VK_KP_1 + i)))
      return i + 1;
  return 0;
}

// A number key with a version of its own (loader.ini, N): selects it, also with a filter that hides it. False, with a
// notice, if it is no longer on the card.
static bool selectNumber(MenuState & m, int digit) {
  int e, v;
  std::string const & spec = config.numberBoot[digit - 1];
  // of an emulator out of the menu, with all its versions hidden: it comes back for this
  if (numberVersion(m.away, spec, m.loaded, ui.pinned, e, v)) selectId(m, std::string(m.away[e].versions[v].id));
  if (!numberVersion(m.list, spec, m.loaded, ui.pinned, e, v)) {
    LOG("number key %d: %s is not on the card", digit, config.numberBoot[digit - 1].c_str());
    ui.notice(S_NUM_GONE);
    m.draw();
    return false;
  }
  // with its preset, which has to be one of that version still
  std::string const & preset = config.numberPreset[digit - 1];
  if (!preset.empty()) {
    Version const & version = m.list[e].versions[v];
    bool found = false;
    for (auto const & p : presetsFor(emulatorKey(version.id), version.version)) found = found || p.name == preset;
    if (!found) {
      LOG("number key %d: the preset %s is not one of %s", digit, preset.c_str(), version.id.c_str());
      ui.notice(S_PRESET_GONE);
      m.draw();
      return false;
    }
  }
  m.sel = e;
  m.ver[e] = v;
  m.keys = BootKeys{};
  m.slot = -1;
  m.asked = true;
  m.preset = preset;
  LOG("number key %d: %s%s%s", digit, m.selected().id.c_str(), preset.empty() ? "" : ", preset ", preset.c_str());
  return true;
}

// A number key: selects what it has, or its emulator (numberEmulator) with the version it boots. False without either.
static bool selectByNumber(MenuState & m, int digit) {
  m.preset.clear();
  if (!config.numberBoot[digit - 1].empty()) return selectNumber(m, digit);
  int e = numberEmulator(m.list, digit - 1);
  if (e < 0) return false;
  m.sel = e;
  m.ver[m.sel] = quickVersion(m.list[m.sel], ui.filter, m.loaded, ui.pinned);
  m.keys = BootKeys{};
  m.slot = -1;
  LOG("number key %d: %s", digit, m.selected().id.c_str());
  return true;
}

// The presets of the selected version (P, or Shift+Enter): true to boot it with the one chosen
static bool choosePreset(MenuState & m, bool & partial) {
  partial = false;
  if (m.empty()) return false;
  Version const & v = m.selected();
  int bad = 0;
  cardLock();
  std::vector<Preset> list = presetsFor(emulatorKey(v.id), v.version, &bad);
  cardUnlock();
  if (bad || list.empty()) ui.notice(bad ? S_PRESET_BAD : S_PRESET_NONE);
  if (list.empty() || !ui.choosePreset(list, m.list[m.sel].title + " " + v.shown(), m.preset)) return false;
  LOG("preset chosen for %s: %s", v.id.c_str(), m.preset.c_str());
  return true;
}

// nothing: the key does nothing here (the screen stays as it is).
static bool handleKey(MenuState & m, fabgl::VirtualKey k, FingerprintWorker & fingerprints, bool & partial,
                      bool & nothing) {
  // a digit held and a letter: the selected version boots with them (W is then not the WiFi mode)
  m.keys = bootKeysOf(k);
  m.slot = -1;
  m.asked = false;
  m.preset.clear();
  if (m.keys) {
    LOG("boot keys in the menu: %d+%c", m.keys.digit, m.keys.letter);
    return !m.empty();
  }
  int count = m.list.size();
  std::vector<int> visible;
  if (count > 0) visible = visibleVersions(m.list[m.sel], ui.filter, m.loaded, ui.pinned);
  auto move = [&](int delta, bool wrap) {
    if (count > 0) m.ver[m.sel] = stepVersion(visible, m.ver[m.sel], delta, wrap);
  };
  // up to three cards, all on the screen, go round; a longer row that scrolls stops at its ends
  auto jump = [&](int to) {
    if (count == 0) return;
    m.sel = std::max(0, std::min(count - 1, to));
    applyFilter(m);
  };
  auto change = [&](int delta) { jump(count > 3 || count == 0 ? m.sel + delta : (m.sel + count + delta) % count); };
  // the list: Left and Right go to the other column, and the other arrows and keys move in it
  bool columns = ui.layout == MENU_LIST;
  if (visible.empty()) ui.onVersions = false;
  // what ends in a restart or writes the flash waits for a file on its way
  bool closes = k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_F12 || k == fabgl::VK_v ||
                k == fabgl::VK_V || ((k == fabgl::VK_DELETE || k == fabgl::VK_KP_DELETE) && ctrlAltDown());
  if (closes && networkBusy()) {
    ui.notice(S_NET_BUSY);
    partial = false;
    return false;
  }
  bool emulators = columns && !ui.onVersions;
  partial = true;
  switch (k) {
  case fabgl::VK_LEFT:
    if (columns)
      ui.onVersions = false;
    else
      change(-1);
    break;
  case fabgl::VK_RIGHT:
    if (columns)
      ui.onVersions = !visible.empty();
    else
      change(1);
    break;
  case fabgl::VK_UP: emulators ? change(-1) : move(-1, true); break;
  case fabgl::VK_DOWN: emulators ? change(1) : move(1, true); break;
  case fabgl::VK_PAGEUP:
  case fabgl::VK_KP_PAGEUP: emulators ? jump(m.sel - 3) : move(-10, false); break;
  case fabgl::VK_PAGEDOWN:
  case fabgl::VK_KP_PAGEDOWN: emulators ? jump(m.sel + 3) : move(10, false); break;
  case fabgl::VK_HOME:
  case fabgl::VK_KP_HOME: emulators ? jump(0) : move(-(int)visible.size(), false); break;
  case fabgl::VK_END:
  case fabgl::VK_KP_END: emulators ? jump(count - 1) : move(visible.size(), false); break;
  case fabgl::VK_f:
  case fabgl::VK_F:
    ui.filter = config.filter = (Filter)((ui.filter + 1) % FILTER_COUNT);
    settingsSaved(saveSettings());
    applyFilter(m);
    break;
  case fabgl::VK_h:
  case fabgl::VK_H:
    // H hides the selected version, or shows it again; with Shift, the hidden ones are listed too, or not
    fingerprints.stop();
    if (k == fabgl::VK_H) {
      hiddenView(!hiddenViewAll());
      hiddenKeep("");
      LOG("hidden versions %s", hiddenViewAll() ? "listed" : "out of the menu");
    } else if (visible.empty()) {
      nothing = true;
      break;
    } else {
      Version const & v = m.selected();
      cardLock();
      bool saved = setHidden(v.id, !v.hidden);
      cardUnlock();
      if (!saved) {
        ui.notice(S_ERR_SAVE);
        partial = false;
        break;
      }
      v.hidden = !v.hidden;
      LOG("%s %s", v.id.c_str(), v.hidden ? "hidden" : "shown again");
      if (hiddenKept() == v.id) hiddenKeep("");
    }
    arrange(m);
    applyFilter(m);
    partial = false;
    break;
  case fabgl::VK_F12: restartToMenu();  // ESP32 reset, as in ESPectrum
  case fabgl::VK_v:
  case fabgl::VK_V:
    openVideo();
    partial = false;
    break;
  case fabgl::VK_F1:
    ui.help();  // until a key that is not an arrow
    partial = false;
    break;
  case fabgl::VK_w:
  case fabgl::VK_W:
    fingerprints.stop();
    partial = false;
    if (iniUnusable && !networkRunning()) {
      restartDue = readSettingsAgain() || restartDue;  // it may have been put right since
      if (iniUnusable) {
        iniNotText = false;
        ui.notice(N_INI_NOT_TEXT);
        break;
      }
    }
    LOG("WiFi mode");
    logMemory("leaving the menu");
    if (!bigStacksInPsram()) toNetwork();
    openNetwork(m);
    break;
  case fabgl::VK_b:
  case fabgl::VK_B:
    ui.bluetooth();
    partial = false;
    break;
  case fabgl::VK_i:
  case fabgl::VK_I:
    openInfo(m);
    partial = false;
    break;
  case fabgl::VK_n:
  case fabgl::VK_N:
    openNumbers(m);
    partial = false;
    break;
  case fabgl::VK_r:
  case fabgl::VK_R:
    ui.customRoms();
    partial = false;
    break;
  case fabgl::VK_s:
  case fabgl::VK_S:
    if (!hasSlots() && !canExpand()) {  // a board of 4 MB
      nothing = true;
      break;
    }
    partial = false;
    if (networkBusy()) {
      ui.notice(S_NET_BUSY);
      break;
    }
    return openSlots(m);
  case fabgl::VK_x:
  case fabgl::VK_X:
    ui.statsShown = !ui.statsShown;
    LOG("diagnosis panel %s", ui.statsShown ? "on" : "off");
    partial = ui.statsShown;  // off: the screen is drawn again under it
    break;
  case fabgl::VK_c:
  case fabgl::VK_C:
    ui.credits();
    partial = false;
    break;
  case fabgl::VK_o:
  case fabgl::VK_O:
    partial = false;
    do {  // the information and the numbers go back to the options
      showOptions();
      if (ui.open == Ui::OPEN_INFO) openInfo(m);
      if (ui.open == Ui::OPEN_NUMBERS) openNumbers(m);
    } while (ui.open == Ui::OPEN_INFO || ui.open == Ui::OPEN_NUMBERS);
    applyFilter(m);
    if (!config.wifiStart) networkStop();
    if (ui.open == Ui::OPEN_NOTHING) break;
    if (networkBusy()) {
      ui.notice(S_NET_BUSY);
      break;
    }
    if (ui.open == Ui::OPEN_SLOTS) return openSlots(m);
    openVideo();
    break;
  case fabgl::VK_DELETE:
  case fabgl::VK_KP_DELETE:
  case fabgl::VK_BACKSPACE:  // DELETE on the membrane
    deleteSettings(m);
    partial = false;
    break;
  case fabgl::VK_p:
  case fabgl::VK_P: return choosePreset(m, partial);
  case fabgl::VK_RETURN:
  case fabgl::VK_KP_ENTER: return !shiftDown() || choosePreset(m, partial);
  default: nothing = true; break;
  }
  return false;
}

// Waits for keys and does what they ask until a version boots (which does not return), meanwhile
// computing fingerprints, scrolling the selected card, counting down to the auto boot and running
// the screen saver.
static void runMenu(MenuState & m) {
  int64_t deadline = nowMs() + m.countdown * 1000;
  FingerprintWorker fingerprints;
  Watch watch;
  NumberKeys numbers;
  numbers.ignore(digitHeld());  // held since power on: it chose the video mode
  int64_t arrowUntil = 0;       // an arrow of the version box is lit until then
  int64_t lastKey = nowMs();    // for the screen saver
  int64_t scrollAt = nowMs();
  int64_t statsAt = 0;  // the diagnosis panel is updated then
  const int64_t begun = nowMs();
  bool well = false;       // it started well: the starts that failed before are forgotten
  bool wifiTried = false;  // the servers behind the menu could not start: not again
  bool spaceDue = true;    // the space of the card is asked for once nothing else waits
  for (;;) {
    // fingerprints are computed in small steps while no key is waiting
    bool working = !fingerprints.idle(m.list);
    int wait = working ? 0 : m.countdown > 0 ? 100 : -1;
    if (arrowUntil) wait = std::max<int>(0, std::min<int64_t>(wait < 0 ? 1000 : wait, arrowUntil - nowMs()));
    // the screen saver after screensaver= minutes without a key (not while counting down to a boot)
    int64_t saverAt = config.screensaver && m.countdown <= 0 ? lastKey + config.screensaver * 60000LL : 0;
    if (saverAt) wait = std::max<int>(0, std::min<int64_t>(wait < 0 ? saverAt - nowMs() : wait, saverAt - nowMs()));
    bool wifiWanted = config.wifiStart && bigStacksInPsram() && !networkRunning() && !wifiTried && m.countdown <= 0;
    wait = wait < 0 ? MAX_WAIT_MS : std::min(wait, networkRunning() || wifiWanted ? WIFI_LOOK_MS : MAX_WAIT_MS);
    wait = std::max<int>(0, std::min<int64_t>(wait, scrollAt - nowMs()));
    if (ui.statsShown) wait = std::max<int>(0, std::min<int64_t>(wait, statsAt - nowMs()));

    bool down = false;
    // the buttons of the pads do what they do in the menu while it waits, and answer in what it opens
    inputPadScreen(PADSCREEN_MENU);
    fabgl::VirtualKey k = waitKeyOf(PS2.keyboard(), &down, wait);
    inputPadScreen(PADSCREEN_OTHER);
    if (nowMs() >= scrollAt) {
      ui.scroll();
      scrollAt = nowMs() + SCROLL_STEP_MS;
    }
    watch.bluetooth(m);
    if (!well && nowMs() - begun >= STARTED_MS) {
      well = true;
      starts.well();
    }
    if (k == fabgl::VK_NONE && wifiWanted && nowMs() - lastKey >= WIFI_START_MS) {
      fingerprints.stop();  // the card changes its clock
      wifiTried = !networkStart(ui, config, board);
    }
    if (int news = networkNews(ui.wifiMark)) {
      if (news & NETWORK_PAGE) {
        // a new loader to install, or a version to boot: as in the WiFi mode, which does it
        fingerprints.stop();
        openNetwork(m);
        m.draw();
      } else if (news & (NETWORK_IMAGES | NETWORK_SETTINGS)) {
        fingerprints.stop();
        LOG("changed from the web page or by FTP:%s%s", news & NETWORK_IMAGES ? " images" : "",
            news & NETWORK_SETTINGS ? " settings" : "");
        if (news & NETWORK_SETTINGS) restartDue = readSettingsAgain() || restartDue;
        if (!config.wifiStart) networkStop();
        readAgain(m, true);
        m.draw();
        spaceDue = true;
      } else
        ui.foot();
    }
    if (arrowUntil && nowMs() >= arrowUntil) {
      arrowUntil = 0;
      ui.versionArrows(-1);
    }
    if (k != fabgl::VK_NONE)
      lastKey = nowMs();
    else if (saverAt && nowMs() >= saverAt) {
      LOG("screen saver");
      ui.screensaver(networkAsks);
      lastKey = nowMs();
      numbers.ignore(digitHeld());  // the key that ended it
      m.draw();
      continue;
    }
    if (working && k == fabgl::VK_NONE) {
      Version const & shown = m.selected();
      // small steps: the computers on the selected card keep scrolling meanwhile
      Version const * finished = fingerprints.step(m.list, &shown, 8192);
      if (finished) {
        LOG("fingerprint %s: %d%s%s", finished->id.c_str(), finished->check, finished->dbVersion ? " " : "",
            finished->dbVersion ? finished->dbVersion : "");
        if (finished == &shown) m.draw(false);
      }
    }
    if (spaceDue && !working && k == fabgl::VK_NONE && m.countdown <= 0 && nowMs() - lastKey >= SPACE_WAIT_MS) {
      spaceDue = false;
      int64_t t = nowMs();
      SdSpace s = sdSpace();
      sdFindFree();
      if (nowMs() - t > 200) LOG("space of the card counted in %d ms", (int)(nowMs() - t));
      if (s.total) LOG("SD card: %s free of %s", sizeText(s.free).c_str(), sizeText(s.total).c_str());
    }
    if ((m.cut || iniNotText || notSavedDue) && !working && k == fabgl::VK_NONE && m.countdown <= 0 &&
        nowMs() - lastKey >= SPACE_WAIT_MS) {
      bool & what = iniNotText ? iniNotText : notSavedDue ? notSavedDue : m.cut;
      what = false;  // told once
      if (&what == &notSavedDue)
        ui.notSaved(config);
      else
        ui.notice(&what == &m.cut ? N_TOO_MANY : N_INI_NOT_TEXT);
      m.draw();
    }
    watch.inputs(m);
    if (ui.statsShown && nowMs() >= statsAt) {
      ui.statsPanel();
      statsAt = nowMs() + STATS_MS;
    }

    bool boot = false;
    int number = k == fabgl::VK_NONE ? numbers.idle(digitHeld()) : numbers.key(digitOf(k), down);
    if (number && selectByNumber(m, number)) {
      if (!m.asked) m.draw();  // the filter may hide it
      boot = true;
    } else if (number && !config.numberBoot[number - 1].empty()) {
      numbers.ignore(digitHeld());  // the key that closed the notice
      lastKey = nowMs();
    } else if (k != fabgl::VK_NONE && down) {
      bool counting = m.countdown > 0;  // any key stops the auto boot: its line goes
      m.countdown = 0;
      bool partial = false, nothing = false;
      boot = handleKey(m, k, fingerprints, partial, nothing);
      // a hidden version shown while it was the one to boot: it goes with the first key that leaves it
      if (!boot && dropKept(m)) {
        applyFilter(m);
        partial = false;
      }
      // the time without keys counts from now: a key may have opened a screen (options, help,
      // Bluetooth...) for minutes, after which the screen saver would start at once
      lastKey = nowMs();
      if (!boot && nothing && !counting) {
        // a key that does nothing: nothing is drawn again (the screen blinked)
      } else if (!boot) {
        PS2.keyboard()->emptyVirtualKeyQueue();
        if (!partial) numbers.ignore(digitHeld());  // the key that closed a screen
        spaceDue = spaceDue || !partial;            // something may have been written or deleted
        m.draw(!partial);
        ui.statsFramed = false;  // the panel goes over what was drawn, at once
        statsAt = 0;
        // the arrow of the way the version moved lights up for a moment, so the key is seen
        if (!m.empty() && (isUpKey(k) || isDownKey(k))) {
          ui.versionArrows(isUpKey(k) ? 2 : 3);
          arrowUntil = nowMs() + ARROW_LIT_MS;
        }
      }
    } else if (m.countdown > 0) {
      // measured against the clock, so key releases or slow redraws cannot stall it
      int left = (int)((deadline - nowMs() + 999) / 1000);
      if (left <= 0) {
        m.countdown = 0;
        boot = true;
      } else if (left != m.countdown) {
        m.countdown = left;
        ui.countdown(m.countdown);
      }
    }
    if (boot && !readyToBoot(m, fingerprints)) {
      boot = false;
      numbers.ignore(digitHeld());
      backToMenu(m);
    }
    if (boot) {
      bootSelected(m, fingerprints, m.slot);
      m.slot = -1;
      spaceDue = true;
      numbers.ignore(digitHeld());  // it failed: the key that closed the message
    }
  }
}

// The last starts did not get to the menu, and were restarted by a fault: most likely something on the card, which
// would do it again for ever. Nothing of it is read now (settings, images, lists): only a new version of the loader
// left there (UPDATE_BIN) is looked for, as it may be the loader that is wrong. If this fails too, the next time
// without the card at all, and then in the mode every monitor has.
[[noreturn]] static void startFailed(int times) {
  config.unread = true;  // the default settings, never to be saved
  FaultInfo fault;
  bool there = faultTake("menu", fault);
  std::string why = "reset " + std::to_string((int)esp_reset_reason());
  if (there) why += ", " + fault.trace;
  LOG("%d starts in a row failed (%s): the card is not read", times, why.c_str());
  if (!bigStacksInPsram()) netMemoryRelease();
  board = detectBoard();
  inputBegin(PS2, board);
  if (board.zxKeyboard || board.mcpKeyboard)
    zxStart(PS2.keyboard(), board.zxKeyboard ? ZX_SHIFT_REGISTER : ZX_MCP23017);
  int64_t keyboardStart = nowMs();
  VideoMode mode = VIDEO_VGA;
  if (starts.lang >= 0 && starts.lang < LANG_COUNT) ui.lang = config.lang = (Lang)starts.lang;
  if (starts.video >= 0 && starts.video < VIDEO_COUNT && times < STARTS_FAILED + 2) {
    mode = (VideoMode)starts.video;
    config.centerX = starts.centerX;
    config.centerY = starts.centerY;
    videoCompositeSync(starts.sync);
  }
  int forced = bootKeys(keyboardStart + BOOT_KEYS_MS);  // the way to a picture, as in any start
  if (forced == SCAN_VIDEO)
    scanVideo(mode);
  else
    startVideo(forced >= 0 ? (VideoMode)forced : mode);
  smallToPsram();
  hostBoard.psramKB = board.psramKB;
  ui.membrane = board.zxKeyboard || board.mcpKeyboard;
  ui.startFailed(why);
  if (times == STARTS_FAILED && mountCard()) {
    if (there) faultKeep(fault);
    if (loaderUpdatePending()) {
      ui.clear();
      Failure f = updateLoader(ui);  // restarts when it goes on
      if (failed(f)) {
        ui.error(f);
        waitKey();
      }
      ui.startFailed(why);
    }
    sdUnmount();
  }
  waitKey();
  restartToMenu(true);
}

extern "C" void app_main() {
#ifdef LOADER_TEST_MEMORY
  testMemoryStart();
#endif
  fixFlashVoltage();                        // vddsdio.h: back to 3.3 V if the reset button left the PSRAM out
  audioQuiet(GPIO_NUM_25, LEDC_CHANNEL_7);  // board.h: the speaker silent
  int failedStarts = starts.begin(esp_reset_reason() == ESP_RST_POWERON);
  // a new loader being installed is not counted here: the bootloader does it, and goes back to the one before
  if ((REG_READ(RTC_CNTL_STORE0_REG) & 0xFFFFFF00u) == LOADER_UPDATE_MAGIC) {
    starts.well();
    failedStarts = 0;
  }
  if (loaderMode == LOADER_MODE_NETWORK) {
    loaderMode = 0;  // a reset from there comes back to the menu
    networkMain();
  }
  bool openPage = loaderMode == LOADER_MODE_PAGE;
  loaderMode = 0;
  // from here on, not only in the menu: a fault while the card is read or Bluetooth starts went to the emulator
  // at every power on, with no way to the loader
  restartsComeBack();
  if (failedStarts >= STARTS_FAILED) startFailed(failedStarts);

  size_t netFreed = 0;
  int64_t keyboardStart = startBoard(netFreed);
  applySettings(netFreed);
  bool trying = false;
  videoCompositeSync(config.compositeSync);
  MenuState m;
  if (config.serialControl) {
    serialMenu = &m;
    SerialHost host;
    host.info = serialInfo;
    host.list = serialList;
    host.has = serialHas;
    serialStart(host, board.zxKeyboard);
  }
  // with memory for it, the card is read while the keys held at power on are waited for: they stay in the
  // queue of the keyboard
  bool listed = board.psramKB > 0 && !resumed;
  if (listed) {
    smallToPsram();
    listCard(m);
  }
  VideoMode mode;
  {
    SmallInternal hold;  // the drivers of the picture
    mode = startVideoMode(keyboardStart, trying);
  }
  if (inputCheckMouse()) LOG("PS/2 mouse on port 0");
  logMemoryStep("picture and keyboard");
  smallToPsram();

  // a loader update goes on at once, on a black screen: reading the card and the menu are for later
  if (loaderUpdatePending()) {
    ui.clear();
    Failure f = updateLoader(ui);  // restarts when it goes on
    if (failed(f)) {
      ui.error(f);
      waitKey();
    }
  }

  if (offerExpand()) {
    ui.clear();
    // a board that starts an emulator by itself waits once: without an answer it is no
    if (config.autoboot) ui.answerWithin = SLOTS_ANSWER_MS;
    Failure f = offerSlots(ui);  // restarts when it is done
    ui.answerWithin = 0;
    if (failed(f)) {
      ui.error(f);
      waitKey();
    }
  }

  readCard(m, false, listed);
  logMemory("card read");
  installLoaderUpdate(m);
#ifdef LOADER_TEST_BLUETOOTH
  // test builds (tools/build_nopsram.sh): Bluetooth before the request of the page, so its memory is
  // measured from the WiFi mode (flash and stay), nobody at the board
  bluetoothBegin(true, nullptr, "");
  vTaskDelay(pdMS_TO_TICKS(8000));
  logMemory("test, Bluetooth on");
#endif
  webRequest(m);

  // Bluetooth pads, or their memory back to the heap; after the update above, which writes the flash
  // and restarts
#ifndef LOADER_TEST_BLUETOOTH
  // Without PSRAM an image inside a zip cannot be unzipped next to Bluetooth: the new ones get their
  // fingerprint, and what they need, now (once: the card keeps them)
  if (config.bluetooth && board.psramKB <= 0) {
    FingerprintWorker zips;
    bool told = false;
    for (auto const & e : m.list)
      for (auto const & v : e.versions) {
        if (v.entry.empty()) continue;
        if (!told && (v.check == CHECK_PENDING || v.features < 0)) {
          ui.message(S_STEP_FINGERPRINTS);  // it may take some seconds for each one
          told = true;
        }
        while ((v.check == CHECK_PENDING || v.features < 0) && !zips.skips(v) && !zips.idle(m.list))
          zips.step(m.list, &v, 65536);
      }
  }
  {
    NvsOpen open;  // the pairings may come from the settings of the emulator
    bluetoothBegin(config.bluetooth, config.bluetoothShare ? emulatorSpace(m.loaded) : nullptr, m.loaded);
  }
  // with PSRAM the menu comes at once, and its icon tells when it is on; without it the menu waits
  // (half a second; 3 at most), as the menu needs the memory it leaves
  for (int i = 0; board.psramKB <= 0 && i < 60 && bluetoothStatus() == BT_STARTING; ++i) vTaskDelay(pdMS_TO_TICKS(50));
#endif

  if (trying) {
    m.draw();
    PS2.keyboard()->emptyVirtualKeyQueue();
    if (!ui.confirmVideoMode()) restartToMenu();
    saveVideoMode(mode);
  }
  // auto boot only if something is loaded or default= is set, and not right after changing the video mode
  m.countdown = m.preselected && !trying ? config.autoboot : 0;
  m.draw();
  PS2.keyboard()->emptyVirtualKeyQueue();  // keys pressed while the screen was busy do nothing
  logMemory("menu");
  if (openPage) {  // a test
    openNetwork(m);
    m.draw();
  }
  runMenu(m);
}
