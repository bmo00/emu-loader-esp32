// WiFi mode of the loader: firmware files over WiFi, without taking the card out, and versions
// from GitHub. With PSRAM and a chip of revision 3 (bigstack.h) the menu opens it as one more screen, with
// Bluetooth going on, and closes it with the WiFi off (networkPage). The other boards have not the memory: the
// same app starts again for it (networkMain, restart.h), without Bluetooth, and ESC restarts into the menu; so
// it is on every board after an update. It never touches the NVS partition, which holds the emulator settings.
#include <stdio.h>

#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "fabgl.h"

#include "bigstack.h"
#include "board.h"
#include "bt.h"
#include "capture.h"
#include "catalog.h"
#include "config.h"
#include "emulators.h"
#include "fault.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "ftpserver.h"
#include "github.h"
#include "input.h"
#include "logger.h"
#include "netmem.h"
#include "netui.h"
#include "network.h"
#include "restart.h"
#include "sdcard.h"
#include "stats.h"
#include "swap.h"
#include "update.h"
#include "updates.h"
#include "web.h"
#include "wifi.h"
#include "zxkeyboard.h"

// Clock of the card while WiFi is on. On a TTGO VGA32 the card gives read errors at 19 MHz, and at
// 6-10 MHz while WiFi sends (measured with /api/readtest and downloads); 4 MHz had none.
static constexpr int CARD_KHZ = 4000;

static fabgl::PS2Controller PS2;
// The screen and settings of the WiFi mode, made when it starts: in the menu (the same app) they take
// no memory
struct NetState {
  NetUi ui;
  Config config;
};
static NetState * net;
static int keyboard = 0;
static int menuKHz = 0;             // the clock of the card in the menu
static SemaphoreHandle_t menuCard;  // held by the menu while it may be using the card (behind the menu only)

// The steps of the menu's work (swap.h) on the screen of the WiFi mode; nobody needs to answer
struct NetSteps : SwapUi {
  void step(Str s, std::string const & detail) override { net->ui.step(translate(s), detail); }
  const char * translate(Str s) override { return textOf(s, net->config.lang); }
  Lang language() override { return net->config.lang; }
  void progress(int percent) override { net->ui.progress(percent); }
  bool confirmCopy(std::string const &) override { return true; }
  bool confirmReplace(std::vector<std::string> const &) override { return true; }
  bool confirm(Str) override { return false; }
  void notice(Str s) override {
    net->ui.message(translate(s), AMBER);
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
};

// The flash work of the menu also runs here when there is PSRAM: without it, the WiFi mode has not
// the memory for it and leaves it to the menu
static bool flashWorkHere() { return heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0; }

static void waitKey() {
  bool down = false;
  PS2.keyboard()->emptyVirtualKeyQueue();
  do PS2.keyboard()->getNextVirtualKey(&down, 200);
  while (!down && !webActivity().restart);
}

static bool save() {
  cardLock();
  net->config.keepPasswords();
  bool ok = net->config.save();
  cardUnlock();
  if (!ok) {
    net->ui.message(N_ERR_SAVE, RED);
    waitKey();
  }
  return ok;
}

static void startAccessPoint() {
  if (net->config.apPassword.size() < 8 || net->config.apPassword.size() > 63) {
    // no characters that look alike
    static const char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";
    net->config.apPassword.clear();
    for (int i = 0; i < 10; ++i) net->config.apPassword += ALPHABET[esp_random() % (sizeof(ALPHABET) - 1)];
    save();
  }
  wifiAccessPoint(net->config.apPassword);
}

// Network list and password; false if nothing changed
static bool chooseNetwork() {
  for (;;) {
    net->ui.message(N_SCANNING);
    std::vector<Network> found = wifiScan();
    int c = net->ui.chooseNetwork(found, net->config.wifiAccessPoint ? "" : net->config.wifiSsid);
    if (webActivity().restart) return false;  // a new version of this app arrived: install it
    if (c == NetUi::CHOOSE_SCAN) continue;
    if (c < 0) return false;
    if (c == NetUi::CHOOSE_OWN) {
      net->config.wifiAccessPoint = true;
      save();
      startAccessPoint();
      return true;
    }
    std::string ssid, password;
    bool open = false;
    if (c == NetUi::CHOOSE_HIDDEN) {
      if (!net->ui.input(netTextOf(N_NAME_PROMPT, net->ui.lang), ssid, 32, false, keyboard) || ssid.empty()) continue;
    } else {
      ssid = found[c].ssid;
      if (!iniTextOk(ssid)) {  // it would write other settings in loader.ini
        net->ui.message(N_NAME_LINES, RED);
        waitKey();
        continue;
      }
      open = found[c].open;
    }
    if (ssid == net->config.wifiSsid) password = net->config.wifiPassword;
    if (!open &&
        !net->ui.input(format(netTextOf(N_PASS_PROMPT, net->ui.lang), ssid.c_str()), password, 64, true, keyboard))
      continue;
    net->config.wifiSsid = ssid;
    net->config.wifiPassword = open ? "" : password;
    net->config.wifiAccessPoint = false;
    net->config.keyboard = KEYBOARDS[keyboard].code;
    save();
    wifiJoin(net->config.wifiSsid, net->config.wifiPassword);
    return true;
  }
}

[[noreturn]] static void backToMenu();

// U key: the versions on GitHub, and getting the one chosen
// Downloads offer c of the last search; a loader goes to the menu, which installs it. `of`: one of several ("2/5"),
// and then ESC stops it and what fails is not told here: true if it is on the card, with `stopped` if it was stopped
static bool getOffer(int c, const char * of = nullptr, bool * stopped = nullptr) {
  Offer o;
  if (!updatesOffer(c, o)) return false;
  std::string title = format(netTextOf(N_DOWNLOADING, net->ui.lang), o.file.c_str());
  if (of) title = format(netTextOf(N_ALL_ONE, net->ui.lang), of) + " " + o.file;
  net->ui.message(title);
  std::string err;
  uint64_t missing = 0;
  int64_t start = esp_timer_get_time() / 1000, shown = 0;
  GetResult got = updatesGet(
      c,
      [&](uint32_t done, uint32_t total) {
        // ESC, or B of a pad, when it is one of several
        fabgl::VirtualKeyItem item;
        while (of && PS2.keyboard()->virtualKeyAvailable())
          if (PS2.keyboard()->getNextVirtualKey(&item, 0) && item.down && item.vk == fabgl::VK_ESCAPE) updatesGetStop();
        int64_t now = esp_timer_get_time() / 1000;
        if (now - shown < 250 && done < total) return;  // four times a second is enough
        shown = now;
        net->ui.transfer(done, total, (int)(now - start));
        if (of) net->ui.note(netTextOf(N_ALL_STOP, net->ui.lang));
      },
      err, [&](NStr s) { net->ui.message(format(netTextOf(s, net->ui.lang), o.file.c_str())); }, &missing);
  if (got == GET_UPDATE_SAVED) backToMenu();  // the menu installs it and comes back here
  if (of) {
    if (stopped) *stopped = got == GET_FAILED && err == "stopped";
    return got == GET_SAVED;
  }
  if (got == GET_FAILED && err == "ftp") {
    net->ui.message(N_FTP_BUSY, AMBER);
    vTaskDelay(pdMS_TO_TICKS(3000));
  } else if (got == GET_FAILED && err == "space") {
    net->ui.message(format(netTextOf(N_NO_SPACE, net->ui.lang), sizeText(missing).c_str()), RED);
    vTaskDelay(pdMS_TO_TICKS(4000));
  } else if (got == GET_FAILED) {
    net->ui.message(format(netTextOf(N_GET_FAILED, net->ui.lang), (o.file + " (" + err + ")").c_str()), RED);
    vTaskDelay(pdMS_TO_TICKS(3000));
  }
  return got == GET_SAVED;
}

// All the new versions of the emulators, one after another. One that fails does not stop the others, and the end says
// which; ESC stops, and the one half done is not left on the card
static void getAll() {
  uint64_t bytes = 0, missing = 0;
  std::vector<size_t> picks = updatesNew(&bytes);
  if (picks.empty()) return;
  cardLock();
  bool room = sdFits(bytes);
  uint64_t left = sdSpaceKnown().free;
  cardUnlock();
  if (!room) {
    missing = bytes > left ? bytes - left : 0;
    net->ui.message(format(netTextOf(N_NO_SPACE, net->ui.lang), sizeText(missing).c_str()), RED);
    vTaskDelay(pdMS_TO_TICKS(4000));
    return;
  }
  LOG("WiFi mode: getting the %d new versions, %u KB", (int)picks.size(), (unsigned)(bytes / 1024));
  int done = 0;
  bool stopped = false;
  std::string failed;
  for (size_t k = 0; k < picks.size() && !stopped && !webActivity().restart; ++k) {
    Offer o;
    if (!updatesOffer(picks[k], o)) continue;
    std::string of = std::to_string(k + 1) + "/" + std::to_string(picks.size());
    if (getOffer(picks[k], of.c_str(), &stopped))
      ++done;
    else if (!stopped)
      failed += (failed.empty() ? "" : ", ") + targetTitle(o.target) + " " + o.version;
  }
  LOG("WiFi mode: %d of %d downloaded%s%s", done, (int)picks.size(), stopped ? ", stopped" : "",
      failed.empty() ? "" : (", failed: " + failed).c_str());
  net->ui.message(format(netTextOf(N_ALL_DONE, net->ui.lang), done), failed.empty() && !stopped ? GREEN : AMBER);
  if (!failed.empty()) net->ui.note(format(netTextOf(N_ALL_FAILED, net->ui.lang), failed.c_str()), RED);
  waitKey();
}

// A card without emulators: the latest version of each built-in one, once, if wanted
static void firstInstall() {
  std::vector<size_t> picks = updatesFirstInstall();
  if (picks.empty()) return;
  std::vector<std::string> list;
  for (size_t i : picks) {
    Offer o;
    if (updatesOffer(i, o)) list.push_back(targetTitle(o.target) + " " + o.version);
  }
  LOG("WiFi mode: empty card, %d emulators offered", (int)picks.size());
  if (!net->ui.askFirstInstall(list)) return;
  std::string done;
  for (size_t k = 0; k < picks.size(); ++k) {
    getOffer(picks[k]);
    done += (done.empty() ? "" : ", ") + list[k];
  }
  net->ui.message(format(netTextOf(N_FIRST_DONE, net->ui.lang), done.c_str()), GREEN);
  vTaskDelay(pdMS_TO_TICKS(3000));
}

static void versionsScreen() {
  if (wifiStatus().state != WIFI_CONNECTED) {
    net->ui.message(N_NO_INTERNET, AMBER);
    vTaskDelay(pdMS_TO_TICKS(2500));
    return;
  }
  bool search = updatesState() != SCAN_DONE || updatesPartial();
  int sel = 0;
  for (;;) {
    if (search) {
      if (!updatesScan()) {
        net->ui.message(N_FTP_BUSY, AMBER);
        vTaskDelay(pdMS_TO_TICKS(2500));
        return;
      }
      bool full = true;
      while (updatesState() == SCAN_RUNNING) {
        net->ui.searching(updatesSteps(), full);
        full = false;
        vTaskDelay(pdMS_TO_TICKS(200));
      }
      net->ui.searching(updatesSteps(), full);  // how it ended, a moment
      vTaskDelay(pdMS_TO_TICKS(500));
      search = false;
      // what it found, until ENTER (the versions) or ESC
      if (!net->ui.searchSummary(updatesSteps())) return;
    }
    PS2.keyboard()->emptyVirtualKeyQueue();
    int c = net->ui.chooseOffer(updatesResult(), sel);
    if (c < 0 || webActivity().restart) return;
    if (c == NetUi::CHOOSE_SCAN) {
      search = true;
      continue;
    }
    if (c == NetUi::CHOOSE_ALL) {
      getAll();
      sel = 0;
      continue;
    }
    sel = c;
    getOffer(c);
  }
}

// Bluetooth pads and keyboards that connect or leave, logged and for the foot of the screen; true if it changed
static bool followBluetooth() {
  static int revision = -1;
  bool first = net->ui.btMark < 0;
  if (!first && bluetoothRevision() == revision) return false;
  revision = bluetoothRevision();
  BtPad pads[BT_PADS_MAX];
  int count = bluetoothPads(pads), connected = 0;
  bool keyboardOn = false;
  for (int i = 0; i < count; ++i) {
    connected += pads[i].seat >= 0;
    keyboardOn = keyboardOn || (pads[i].keyboard && pads[i].seat >= 0);
  }
  int mark = bluetoothStatus() == BT_ON;
  if (mark == net->ui.btMark && connected == net->ui.btConnected && keyboardOn == net->ui.btKeyboard) return false;
  net->ui.btMark = mark;
  net->ui.btConnected = connected;
  net->ui.btKeyboard = keyboardOn;
  for (int i = 0; i < count; ++i)
    if (pads[i].seat >= 0)
      LOG("WiFi mode: Bluetooth %s %d: %s", pads[i].keyboard ? "keyboard" : "pad", pads[i].seat + 1, pads[i].name);
  LOG("WiFi mode: Bluetooth %s, %d paired, %d connected", mark ? "on" : "off", count, connected);
  return true;
}

// The card with the clock of the WiFi mode or of the menu, while the other tasks are kept off it
static bool cardClock(int kHz) {
  cardLock();
  ftpCardGone();
  sdUnmount();
  bool ok = sdMount(kHz);
  cardUnlock();
  return ok;
}

[[noreturn]] static void backToMenu() {
  net->ui.message(N_BACK);
  LOG("WiFi mode: back to the menu with a restart");
  ftpStop();
  webStop();  // waits for a transfer in progress
  // nothing may write the log while the card is unmounted: WiFi events would, from their own task
  logToCard(false);
  wifiEnd();
  cardLock();
  sdUnmount();
  zxStop();
  fabgl::PS2Controller::end();
  net->ui.keep(net->config);  // the menu goes on with the picture
  restartToMenu();
}

// Closes the WiFi mode without a restart; a search that does not end in time needs one
static void closeNetwork() {
  if (!updatesCancel(9000)) backToMenu();
  LOG("WiFi mode closed");
  ftpStop();
  webStop();  // waits for a transfer in progress
  wifiEnd();
  wifiRelease();
  if (!cardClock(menuKHz)) restartToMenu();
  delete net;
  net = nullptr;
  logMemory("WiFi mode closed");
}

static bool run(BoardInfo const & board, bool running = false);

// The WiFi mode as an app of its own
void networkMain() {
  bool radios = bigStacksInPsram();  // Bluetooth too
  // no Bluetooth: its memory back to the heap, before anything asks for some
  if (!radios) bluetoothBegin(false, nullptr, "");
  net = new NetState;  // never freed: it ends with a restart
  // the page of the start, before anything that takes time
  bool resumed = net->ui.resume(&PS2);
  if (resumed) {
    net->ui.wifi.state[Screen::WifiSteps::CARD] = STEP_WORKING;
    net->ui.wifiPage(true);
  }
  BoardInfo board = detectBoard();  // before PS/2: it uses GPIO 26 and 27 for a moment
  inputBegin(PS2, board);           // keyboard and joysticks (DB9 adapter)
  if (board.zxKeyboard || board.mcpKeyboard)
    zxStart(PS2.keyboard(), board.zxKeyboard ? ZX_SHIFT_REGISTER : ZX_MCP23017);
  if (!sdMount(CARD_KHZ)) restartToMenu();  // the loader asks for the card
  replaceRecover();
  net->config.load();
  if (net->config.unread) restartToMenu();
  net->config.movePasswords();
  net->config.readPasswords();
  logToCard(net->config.log);
  board.sdMiso = sdMisoPin();
  classifyBoard(board);
  if (net->config.ps2Port2) inputStartPort1(board);  // second PS/2 port, unless ps2_port2=off
  net->ui.membrane = board.zxKeyboard || board.mcpKeyboard;
  net->ui.board = boardShortName(board) ? boardShortName(board) : "";
  net->ui.keyboard = inputKeyboard();
  net->ui.lang = net->config.lang;
  setTheme(net->config.theme);
  if (!net->config.videoAuto)
    starts.picture(net->config.video, net->config.centerX, net->config.centerY, net->config.compositeSync,
                   net->config.lang);
  net->ui.wifiFor(net->config);
  net->ui.wifi.state[Screen::WifiSteps::CARD] = STEP_WORKING;
  if (!resumed) {
    videoCompositeSync(net->config.compositeSync);
    net->ui.begin(&PS2, net->config.video, net->config.centerX, net->config.centerY);
    net->ui.wifiPage(true);
  }
  if (inputCheckMouse()) LOG("PS/2 mouse on port 0");  // no boot keys here: at once
  // reset reason (esp_system.h): 1 power on, 3 software, 4 panic, 5-7 watchdogs, 9 brownout
  LOG("WiFi mode %s, %u bytes free, reset reason %d", esp_ota_get_app_description()->version,
      (unsigned)esp_get_free_heap_size(), (int)esp_reset_reason());
  if (resumed) LOG("from the menu: %d ms without a picture", Screen::blackMs());
  faultAtStart("wifi");  // the fault that restarted it, to the log and to the card (faultlog.h)
  LOG("%s", boardSummary(board).c_str());
  logMemoryStep("picture, keyboard and card");
  smallToPsram();
  hostBoard.psramKB = board.psramKB;  // for the versions found: whether each one suits this board
  dbStart();                          // the list of known images of the card, when newer
  hostBoard.board = board.board;
  hostBoard.espectrumPlus = board.board == BOARD_ESPECTRUM_PLUS;
  hostBoard.zxBoard = board.zxKeyboard || board.mcpKeyboard;
  remove(LOADER_DIR "/update" UPLOAD_SUFFIX);
  // after an update: the emulator that was loaded goes back to its place (the menu does it without PSRAM)
  if (flashWorkHere() && restoreAfterUpdatePending()) {
    NetSteps steps;
    Failure f = restoreAfterUpdate(steps, LaunchSettings());
    if (failed(f)) {
      net->ui.message(std::string(steps.translate(f.message)) + " " + f.detail, RED);
      vTaskDelay(pdMS_TO_TICKS(4000));
    }
    net->ui.wifiPage(true);  // the steps of that were over it
  }
  if (radios) {
    bluetoothBegin(net->config.bluetooth, nullptr, "");
    for (int i = 0; i < 60 && bluetoothStatus() == BT_STARTING; ++i) vTaskDelay(pdMS_TO_TICKS(50));
    logMemoryStep("Bluetooth");
  }
  if (run(board)) loaderMode = LOADER_MODE_PAGE;
  backToMenu();
}

// ---- behind the menu

// The menu lets go of the card while it waits for a key: only then it can be mounted again (webHoldMenu). What
// else the menu and the servers do at once with the card, FatFs puts in order
static void menuWaits(bool waiting) {
  if (!waiting) {
    xSemaphoreTake(menuCard, portMAX_DELAY);
    return;
  }
  static int64_t spaceAt = 0;
  int64_t now = esp_timer_get_time() / 1000;
  ftpPoll();
  if (now >= spaceAt) {
    logMemoryPeak("WiFi behind the menu");
    webCardSpace();
    spaceAt = now + 2000;
  }
  xSemaphoreGive(menuCard);
}

static bool holdMenu(bool hold) {
  if (hold) return xSemaphoreTake(menuCard, pdMS_TO_TICKS(10000)) == pdTRUE;
  xSemaphoreGive(menuCard);
  return true;
}

// A restart with the servers on: no file half written, and nothing in the log with the card gone
static void quit() {
  beforeRestart = nullptr;
  if (!net) return;
  keyWaitHook = nullptr;
  webHoldMenu(nullptr);
  ftpStop();
  webStop();
  logToCard(false);
  wifiEnd();
}

static void behindMenu(bool on) {
  if (on == (keyWaitHook != nullptr)) return;
  if (!menuCard) menuCard = xSemaphoreCreateMutex();
  if (on) xSemaphoreTake(menuCard, portMAX_DELAY);
  webHoldMenu(on ? holdMenu : nullptr);
  keyWaitHook = on ? menuWaits : nullptr;
  beforeRestart = on ? quit : nullptr;
  if (!on) xSemaphoreGive(menuCard);
}

static bool start(BoardInfo const & board, bool screen);

bool networkRunning() { return net != nullptr; }

bool networkStart(Screen const & menu, Config const & config, BoardInfo const & board) {
  if (net) return true;
  if (config.wifiSsid.empty() && !config.wifiAccessPoint) return false;
  int64_t t = esp_timer_get_time();
  net = new NetState;
  static_cast<Screen &>(net->ui) = menu;
  net->config = config;
  net->config.readPasswords();
  menuKHz = sdClockKHz();
  webShareCard();
  if (!cardClock(CARD_KHZ)) restartToMenu();
  if (!start(board, false)) {
    LOG("WiFi behind the menu: no memory for it");
    closeNetwork();
    return false;
  }
  behindMenu(true);
  LOG("WiFi behind the menu, started in %d ms", (int)((esp_timer_get_time() - t) / 1000));
  logMemory("WiFi behind the menu");
  return true;
}

void networkStop() {
  if (!net) return;
  behindMenu(false);
  closeNetwork();
}

bool networkBusy() {
  if (!net) return false;
  Activity a = webActivity();
  return a.restart || (a.doing != N_COUNT && a.doing != N_SENDING);
}

void networkSettings(Config const & config) {
  if (!net) return;
  cardLock();
  net->config = config;
  net->config.readPasswords();
  net->config.readFtpPassword();
  cardUnlock();
  ftpConfigure(FtpSettings(net->config.ftp, net->config.ftpUser, net->config.ftpPassword));
}

// What the menu has seen of Activity::images and settings
static uint32_t images = 0, settings = 0;
static NetState * of = nullptr;

bool networkAsks() {
  if (!net) return false;
  Activity a = webActivity();
  return a.restart || a.again;
}

int networkNews(int & mark) {
  static int64_t changedAt = 0;
  int news = 0, m = 0;
  if (net) {
    Activity a = webActivity();
    if (of != net) images = settings = 0;  // of this start (webStart)
    int64_t now = esp_timer_get_time() / 1000;
    WifiState w = wifiStatus().state;
    m = w == WIFI_CONNECTED || w == WIFI_ACCESS_POINT ? 2 : 1;
    if (a.restart || a.again) news |= NETWORK_PAGE;
    // several files one after another: once, when they end
    if (a.images == images && a.settings == settings)
      changedAt = 0;
    else if (!changedAt || a.doing != N_COUNT)
      changedAt = now;
    else if (now - changedAt >= 1500) {
      if (a.images != images) news |= NETWORK_IMAGES;
      if (a.settings != settings) news |= NETWORK_SETTINGS;
      images = a.images;
      settings = a.settings;
    }
  }
  of = net;
  if (m != mark) news |= NETWORK_MARK;
  mark = m;
  return news;
}

// ---- as a screen of the menu

// The picture, keyboard and Bluetooth of the menu go on
bool networkPage(Screen const & menu, BoardInfo const & board) {
  bool running = net != nullptr;
  if (!running) {
    net = new NetState;
    menuKHz = sdClockKHz();
  }
  static_cast<Screen &>(net->ui) = menu;
  if (running)
    behindMenu(false);
  else {
    webShareCard();
    net->config.load();
    if (net->config.unread) {
      // a card left alone for hours did not answer: started again, it does
      if (!cardClock(CARD_KHZ)) restartToMenu();
      net->config = Config();
      net->config.load();
      if (net->config.unread) restartToMenu();
    }
    net->config.readPasswords();
    net->ui.wifiFor(net->config);
    net->ui.wifi.state[Screen::WifiSteps::CARD] = STEP_WORKING;
    net->ui.wifiPage(true);
    logMemory("WiFi mode opened from the menu");
    if (!cardClock(CARD_KHZ)) restartToMenu();
  }
  fabgl::KeyboardLayout const * layout = PS2.keyboard()->getLayout();
  bool again = run(board, running);
  PS2.keyboard()->setLayout(layout);
  PS2.keyboard()->emptyVirtualKeyQueue();
  // it goes on behind the menu, if so set and there is a network for it
  bool stays = net->config.wifiStart && (net->config.wifiAccessPoint || !net->config.wifiSsid.empty());
  if (!again && stays) {
    behindMenu(true);
    Activity a = webActivity();  // the menu reads the card and the settings again now
    images = a.images;
    settings = a.settings;
    of = net;
    return false;
  }
  net->ui.message(N_BACK);
  closeNetwork();
  return again;
}

// The servers and the network; false if there is no memory for them. screen: with its steps on it
static bool start(BoardInfo const & board, bool screen) {
  auto step = [screen](int row, StepState state) {
    if (screen) net->ui.wifiStep(row, state);
  };
  webSetBoard(boardName(board) ? boardName(board) : "");
  webSetPsram(board.psramKB);
  webSetConfig(&net->config);
  UpdateSettings us;
  us.loaderRepo = net->config.updateRepo;
  for (int i = 0; i < (int)emulators().size(); ++i) {
    bool extra = emulators()[i].extra;
    us.emulatorRepo.push_back(extra ? emulators()[i].repo : net->config.emulatorRepo[i]);
    us.emulatorWeb.push_back(extra ? emulators()[i].web : net->config.emulatorWeb[i]);
  }
  us.prereleases = net->config.updatePrereleases;
  us.dbUpdate = net->config.dbUpdate;
  {
    std::string const & repo = net->config.updateRepo;  // the web installer of the loader publishes the list
    size_t slash = repo.find('/');
    if (slash != std::string::npos && slash > 0 && slash + 1 < repo.size())
      us.listUrl = "https://" + repo.substr(0, slash) + ".github.io/" + repo.substr(slash + 1) + "/";
  }
  updatesConfigure(us);
  ftpStart();
  ftpConfigure(FtpSettings(net->config.ftp, net->config.ftpUser, net->config.ftpPassword));
  captureLock(cardLock, cardUnlock);  // screenshots share the card with the web server
  keyboard = keyboardFor(net->config.keyboard, net->config.lang);
  PS2.keyboard()->setLayout(KEYBOARDS[keyboard].layout);
  static bool cleaned = false;  // once: a transfer that does not end takes its file away (webfiles.cpp)
  if (!cleaned) {               // left by a transfer that a power cut interrupted
    for (auto const & e : emulators()) removePartial(e.key);
    removeNotedUploads();
  }
  cleaned = true;
  step(Screen::WifiSteps::CARD, STEP_DONE);
  githubReserve();
  logMemoryStep("settings");
  step(Screen::WifiSteps::RADIO, STEP_WORKING);
  bool started = wifiBegin(net->config.hostname);
  if (started) {
    step(Screen::WifiSteps::RADIO, STEP_DONE);
    step(Screen::WifiSteps::WEB, STEP_WORKING);
    started = webStart(net->config.lang, CARD_KHZ);
    logMemoryStep("web server");
  }
  if (!started) {
    LOG("WiFi mode: wifi or web server failed, %u bytes free, internal %u", (unsigned)esp_get_free_heap_size(),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return false;
  }
  step(Screen::WifiSteps::WEB, STEP_DONE);
  step(Screen::WifiSteps::NETWORK, STEP_WORKING);
  if (net->config.wifiAccessPoint)
    startAccessPoint();
  else if (!net->config.wifiSsid.empty())
    wifiJoin(net->config.wifiSsid, net->config.wifiPassword);
  return true;
}

// The screen of the WiFi mode, until it is left; true to open it again (a test). running: its servers are on
static bool run(BoardInfo const & board, bool running) {
  if (!running && !start(board, true)) {
    net->ui.message(N_NO_MEMORY, RED);
    waitKey();
    backToMenu();
  }
  if (running) {
    PS2.keyboard()->setLayout(KEYBOARDS[keyboard].layout);
  } else if (!net->config.wifiAccessPoint && net->config.wifiSsid.empty())
    chooseNetwork();
  LOG("WiFi mode ready, %u bytes free", (unsigned)esp_get_free_heap_size());
  restartsComeBack();
  logMemory("WiFi mode");

  // the page of the start stays until the network is joined, or cannot be
  bool starting = !running;
  bool full = running;
  if (starting) {
    net->ui.keysOn = PADSCREEN_WIFI;
    net->ui.wifiPage(false, true);
    net->ui.keysOn = PADSCREEN_OTHER;
  }
  uint32_t serial = ~0u;
  WifiStatus last;
  int64_t redraw = 0, statsAt = 0, spaceAt = 0;
  int64_t wellAt = esp_timer_get_time() / 1000 + STARTED_MS;  // starts.h
  PS2.keyboard()->emptyVirtualKeyQueue();
  for (;;) {
    WifiStatus w = wifiStatus();
    Activity a = webActivity();
    if (esp_timer_get_time() / 1000 >= spaceAt) {
      logMemoryPeak("WiFi mode running");
      webCardSpace();
      spaceAt = esp_timer_get_time() / 1000 + 2000;
    }
    if (wellAt && esp_timer_get_time() / 1000 >= wellAt) {
      starts.well();
      wellAt = 0;
    }
    bool reading = webFingerprints();
    if (followBluetooth()) full = true;
    if (net->ui.followMarks()) full = true;
    if (inputPadLast() != net->ui.pad || inputPadKind() != net->ui.padKind) {
      net->ui.pad = inputPadLast();
      net->ui.padKind = inputPadKind();
      full = true;
    }  // key names of what was used
    ftpPoll();
    if (ftpState() != net->ui.ftp) {
      net->ui.ftp = ftpState();
      full = true;
    }
    int64_t now = esp_timer_get_time() / 1000;
    bool changed = w.state != last.state || w.ip != last.ip || w.ssid != last.ssid || w.lost != last.lost;
    // once the network is joined: everything with update_check, else the loader alone with
    // loader_offer (quick). Without a network nothing is looked for.
    static bool searched = false, offered = false;
    if (updatesState() == SCAN_NONE) searched = false;  // or it was left before it ended
    if (changed && w.state == WIFI_CONNECTED) logMemoryStep("network joined");
    static int emptyCard = -1;  // no emulator images: the first search is of everything, to offer them
    if (emptyCard < 0) emptyCard = catalogEmpty();
    static int failures = 0;  // of this search: the network is lost now and then, or the clock does not answer
    static int64_t searchAt = 0;
    if (!searched && now >= searchAt && (net->config.updateCheck || net->config.loaderOffer || emptyCard) &&
        w.state == WIFI_CONNECTED) {
      searched = updatesScan(!net->config.updateCheck && !emptyCard);  // not yet: a file goes over FTP
    }
    ScanState vs = updatesState();
    if (!offered && searched && vs == SCAN_DONE && failures < 2) {
      bool failed = false, limited = false;
      updatesVisit([&](ScanResult const & r) {
        failed = !r.loaderRead && (r.partial || net->config.updateCheck || emptyCard);
        limited = r.limited;
      });
      if (failed && limited) {
        failures = 2;  // in 10 s GitHub would say the same
        LOG("WiFi mode: GitHub takes no more questions for %d minutes", githubWait());
      } else if (failed) {
        ++failures;
        searched = false;
        searchAt = now + 10000;
        LOG("WiFi mode: the search for a new loader failed, again in 10 s");
      }
    }
    // a newer loader found: asked once, on the screen (the web page shows it too)
    if (!offered && searched && emptyCard == 1 && vs == SCAN_DONE) {
      emptyCard = 0;
      firstInstall();
      full = true;
    }
    if (!offered && searched && net->config.loaderOffer && vs == SCAN_DONE) {
      int loader = -1;
      std::string version;
      updatesVisit([&](ScanResult const & r) {
        offered = r.loaderRead;  // not after a search that failed
        for (size_t i = 0; i < r.offers.size() && loader < 0; ++i)
          if (r.offers[i].target == TARGET_LOADER && r.offers[i].state == OFFER_NEW) {
            loader = i;
            version = r.offers[i].version;
          }
      });
      if (loader >= 0) {
        LOG("WiFi mode: loader %s offered", version.c_str());
        if (net->ui.askLoader(version)) getOffer(loader);
        full = true;
      }
    }
    uint32_t rserial;
    int fresh;
    bool limited;
    updatesSummary(rserial, fresh, limited);
    uint32_t vserial = rserial * 4 + vs;
    static uint32_t shownVersions = ~0u;
    static int shownWait = 0;  // the minutes GitHub wants, on the screen
    int wait = limited ? githubWait() : 0;
    if (vserial != shownVersions || wait != shownWait) {
      shownVersions = vserial;
      shownWait = wait;
      changed = true;
    }
    if (starting) {
      if (ftpState() != FTP_OFF) net->ui.wifi.state[Screen::WifiSteps::FTP] = STEP_DONE;
      if (w.state == WIFI_CONNECTING) {
        net->ui.keysOn = PADSCREEN_WIFI;
        net->ui.wifiPage(full, full);
        net->ui.keysOn = PADSCREEN_OTHER;
        if (full) {
          net->ui.statsFramed = false;
          statsAt = 0;
        }
        full = false;
      } else
        starting = false, full = true;
    }
    if (!starting && (full || changed || (a.serial != serial && now >= redraw))) {
      net->ui.keysOn = PADSCREEN_WIFI;  // its texts name the buttons of this screen (U is A, N is MODE)
      net->ui.status(w, net->config.apPassword, net->config.hostname, a, full,
                     updatesPartial() ? "" : net->ui.versionsLine(vs, fresh, limited));
      net->ui.keysOn = PADSCREEN_OTHER;
      full = false;
      last = w;
      serial = a.serial;
      redraw = now + 200;           // progress at most five times a second
      net->ui.statsFramed = false;  // the diagnosis panel goes over it again
      statsAt = 0;
    }
    if (net->ui.statsShown && now >= statsAt) {
      net->ui.statsPanel();
      statsAt = now + 500;
    }
    if (a.again) return true;
    if (a.leave) {
      webLeft();
      return false;
    }
    if (a.restart) {
      bluetoothStop();                  // the flash is written with nothing else running
      vTaskDelay(pdMS_TO_TICKS(1500));  // the page gets its answer
      // nor a search, which uses the card too; one that does not end leaves the update to the menu
      if (flashWorkHere() && (!loaderUpdatePending() || updatesCancel(9000))) {
        // step 1 of the update here, without going through the menu: it restarts into the new
        // loader, or comes back on failure
        ftpStop();
        webStop();
        NetSteps steps;
        Failure f = updateLoader(steps);
        if (failed(f)) {
          LOG("WiFi mode: update failed");
          net->ui.message(std::string(steps.translate(f.message)) + " " + f.detail, RED);
          vTaskDelay(pdMS_TO_TICKS(4000));
        }
      }
      backToMenu();
    }
    bool down = false;
    // the buttons of the pads do what they do on this screen while it waits (A versions, MODE networks)
    inputPadScreen(PADSCREEN_WIFI);
    auto k = PS2.keyboard()->getNextVirtualKey(&down, reading ? 5 : 100);
    inputPadScreen(PADSCREEN_OTHER);
    if (k == fabgl::VK_NONE || !down) continue;
    auto kb = PS2.keyboard();
    bool ctrlAlt = (kb->isVKDown(fabgl::VK_LCTRL) || kb->isVKDown(fabgl::VK_RCTRL)) &&
                   (kb->isVKDown(fabgl::VK_LALT) || kb->isVKDown(fabgl::VK_RALT));
    bool leaves =
        k == fabgl::VK_ESCAPE || k == fabgl::VK_F12 || (ctrlAlt && (k == fabgl::VK_DELETE || k == fabgl::VK_KP_DELETE));
    bool other = k == fabgl::VK_u || k == fabgl::VK_U || k == fabgl::VK_n || k == fabgl::VK_N;
    // while a file comes in, is written to the card or a new loader is installed, the keys that leave
    // this screen do nothing: a restart or the menu there would leave the file or the flash half done
    // (sending a file to the browser only reads the card)
    Activity busy = webActivity();
    if ((leaves || other) && (busy.restart || (busy.doing != N_COUNT && busy.doing != N_SENDING))) {
      LOG("WiFi mode: key ignored while busy (%d)", (int)busy.doing);
      continue;
    }
    if (leaves) return false;
    if (k == fabgl::VK_u || k == fabgl::VK_U) {
      versionsScreen();
      starting = false;
      full = true;
      PS2.keyboard()->emptyVirtualKeyQueue();
    }
    if (k == fabgl::VK_x || k == fabgl::VK_X) {  // the diagnosis panel (stats.h), as in the menu
      net->ui.statsShown = !net->ui.statsShown;
      full = !net->ui.statsShown;  // off: the screen is drawn again under it
    }
    if (k == fabgl::VK_n || k == fabgl::VK_N) {
      chooseNetwork();
      starting = false;
      PS2.keyboard()->setLayout(KEYBOARDS[keyboard].layout);
      full = true;
      PS2.keyboard()->emptyVirtualKeyQueue();
    }
  }
}
