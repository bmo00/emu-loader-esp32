#include "netui.h"

#include <algorithm>

#include "esp_timer.h"

#include "emulators.h"
#include "fingerprint.h"
#include "github.h"
#include "input.h"
#include "qrcodegen.h"

// Next key down; false if the app must restart (a new version of it arrived over the web)
bool NetUi::nextKey(fabgl::VirtualKeyItem & item) {
  for (;;) {
    if (webActivity().restart) return false;
    bool got = ps2->keyboard()->getNextVirtualKey(&item, 200);
    if (followMarks()) footer();  // a joystick that turned out to be a pad: its mark
    if (got && item.down) {
      // the texts drawn next name the keys of what was pressed: a keyboard, a joystick or a pad
      keysChanged = followKeys();
      return true;
    }
  }
}

bool NetUi::inputEnds() { return webActivity().restart; }

void NetUi::footer() {
  footLeft = sumKeys ? 200 : 108;
  foot();
  footLeft = 108;
  if (!sumKeys) return;
  box(0, 214, 200, 26, theme->bar, theme->bar, 0);  // the keys over the board, as in the other screens
  band(214, 1, theme->barLine);
  text(4, 222, t(N_SUM_KEYS), GREY, true);
}

const char * NetUi::t(NStr s) { return keyed(netTextOf(s, lang)); }

void NetUi::frame(std::string const & title) {
  clear();
  header();
  centered(160, 48, title, AMBER);
  foot();
}

void NetUi::message(NStr s, RGB888 color) { message(std::string(t(s)), color); }

void NetUi::message(std::string const & text, RGB888 color) {
  frame(t(N_TITLE));
  messageBar = -1;
  if (latin1(text).size() <= 33)
    fitted(110, text, color);
  else
    wrapped(106, text, color);
}

void NetUi::step(std::string const & title, std::string const & detail) {
  frame(t(N_TITLE));
  messageBar = -1;
  fitted(100, title, WHITE);
  if (latin1(detail).size() <= 33)
    fitted(118, detail, GREY);
  else
    wrapped(118, detail, GREY);  // a long file name
}

// "640 KB", "1.6 MB"
static std::string size(uint32_t n) {
  char b[16];
  if (n < 1000000)
    snprintf(b, sizeof(b), "%u KB", (unsigned)((n + 512) / 1024));
  else
    snprintf(b, sizeof(b), "%u.%u MB", (unsigned)(n / 1048576), (unsigned)(n % 1048576 * 10 / 1048576));
  return b;
}

std::string NetUi::versionsLine(ScanState state, int fresh, bool limited) {
  if (state == SCAN_RUNNING) {
    versionsColor = GREEN;
    // the step running and how far: "Looking for versions: CPCESP (3/5)"
    std::vector<ScanStep> steps = updatesSteps();
    for (size_t i = 0; i < steps.size(); ++i)
      if (steps[i].state == STEP_WORKING) {
        // the clock first: HTTPS needs the time to check the certificates
        if (steps[i].kind == TARGET_CLOCK) return t(N_SCAN_CLOCK_LONG);
        std::string what = steps[i].kind == TARGET_LIST ? t(N_SCAN_LIST) : targetTitle(steps[i].kind);
        return format(t(N_SEARCHING_IN),
                      (what + " (" + std::to_string(i + 1) + "/" + std::to_string(steps.size()) + ")").c_str());
      }
    return t(N_SEARCHING);
  }
  versionsColor = fresh ? GREEN : limited ? AMBER : GREY;
  if (state != SCAN_DONE) return "";
  // once GitHub can be asked again, the search is old: nothing is said of it
  if (!fresh && limited) return githubWait() ? format(t(N_SEARCH_LIMIT), githubWait()) : "";
  return fresh ? format(t(N_FOUND_NEW), fresh) : std::string(t(N_NONE_NEW));
}

bool NetUi::askLoader(std::string const & version) {
  auto draw = [&]() {
    frame(t(N_TITLE));
    messageBar = -1;
    fitted(88, t(N_LOADER_NEW), GREEN);
    fitted(106, version, CYAN);
    fitted(132, t(N_LOADER_ASK), GREY);
  };
  draw();
  fabgl::VirtualKeyItem item;
  for (;;) {
    if (!nextKey(item)) return false;
    if (keysChanged) draw();
    if (item.vk == fabgl::VK_RETURN || item.vk == fabgl::VK_KP_ENTER) return true;
    if (item.vk == fabgl::VK_ESCAPE) return false;
  }
}

bool NetUi::askFirstInstall(std::vector<std::string> const & list) {
  auto draw = [&]() {
    frame(t(N_TITLE));
    messageBar = -1;
    wrapped(84, t(N_FIRST_EMPTY), GREEN);
    for (size_t i = 0; i < list.size() && i < 4; ++i) fitted(112 + (int)i * 12, list[i], WHITE);
    fitted(170, t(N_FIRST_ASK), GREY);
  };
  draw();
  fabgl::VirtualKeyItem item;
  for (;;) {
    if (!nextKey(item)) return false;
    if (keysChanged) draw();
    if (item.vk == fabgl::VK_RETURN || item.vk == fabgl::VK_KP_ENTER) return true;
    if (item.vk == fabgl::VK_ESCAPE) return false;
  }
}

int NetUi::chooseOffer(ScanResult const & r, int sel) {
  // by Fit (fingerprint.h): what is the matter with a version on this board, in two lines
  static const NStr WHY[][2] = { { N_COUNT, N_COUNT },
                                 { N_FIT_WHY_UNKNOWN, N_FIT_WHY_UNKNOWN2 },
                                 { N_FIT_WHY_PSRAM, N_FIT_WHY_PSRAM2 },
                                 { N_FIT_WHY_KEYBOARD, N_FIT_WHY_KEYBOARD2 },
                                 { N_FIT_WHY_LAYOUT, N_FIT_WHY_LAYOUT2 } };
  auto tint = [](int fit) { return fit == FIT_UNKNOWN ? AMBER : RED; };
  // only what the board does not have: the new ones, and under them the older versions of the emulators, which do not
  // count. `sel` comes and goes as an index of r.offers. Over them all, with two new ones or more, getting them all
  const int ALL = -1;
  std::vector<int> fresh;
  int at = 0, all = 0;
  for (auto const & o : r.offers)
    if (o.target != TARGET_LOADER && o.state == OFFER_NEW && o.fit == FIT_OK) ++all;
  if (all > 1) fresh.push_back(ALL);
  for (int older = 0; older < 2; ++older)
    for (int i = 0; i < (int)r.offers.size(); ++i) {
      Offer const & o = r.offers[i];
      if (older ? o.target == TARGET_LOADER || o.state != OFFER_OLDER : o.state != OFFER_NEW) continue;
      if (i == sel) at = fresh.size();
      fresh.push_back(i);
    }
  int count = fresh.size();
  const int ROWS = 8;  // under them, what is the matter with the one chosen
  sel = std::max(0, std::min(at, count - 1));
  for (;;) {
    clear();
    header(t(N_VERSIONS), WHITE);
    if (!count) centered(160, 60, t(N_VERSIONS_EMPTY), GREY, true);
    for (size_t e = 0; e < r.errors.size() && e < 2; ++e) {
      std::string const & what = r.errors[e];
      centered(160, 25 + e * 10,
               what == ERROR_SEARCH_MEMORY  ? t(N_SEARCH_MEMORY)
               : what == ERROR_SEARCH_CLOCK ? t(N_SEARCH_CLOCK)
               : what == ERROR_SEARCH_LIMIT ? format(t(N_SEARCH_LIMIT), std::max(1, githubWait()))
                                            : what.substr(0, 52),
               RED, true);
    }
    int first = std::max(0, std::min(sel - ROWS / 2, count - ROWS));
    for (int row = 0; row < ROWS && first + row < count; ++row) {
      int i = first + row, y = 46 + row * 15;
      bool on = i == sel;
      if (on) box(8, y - 3, 304, 14, DARK, SELLINE);
      if (fresh[i] == ALL) {
        text(14, y, format(t(N_UPDATE_ALL), all), on ? WHITE : GREEN, true);
        continue;
      }
      Offer const & o = r.offers[fresh[i]];
      text(14, y, targetTitle(o.target).substr(0, 10), on ? WHITE : GREY, true);
      // amber: not known to work on this board; red: known not to
      std::string v = (o.version + (o.prerelease ? " pre" : "")).substr(0, 24);
      text(80, y, v, o.fit ? tint(o.fit) : on ? WHITE : GREY, true);
      if (o.fit || o.state == OFFER_OLDER) {  // said in words too
        std::string label = t(!o.fit ? N_OLDER : o.fit == FIT_UNKNOWN ? N_FIT_UNKNOWN : N_FIT_NO);
        text(306 - (int)latin1(label).size() * 6, y, label, o.fit ? tint(o.fit) : GREY, true);
      }
    }
    if (first > 0) triangle(160, 39, 2, WHITE);
    if (first + ROWS < count) triangle(160, 166, 3, WHITE);
    int fit = count && fresh[sel] != ALL ? r.offers[fresh[sel]].fit : 0;
    if (fit) {
      box(8, 171, 304, 28, BLACK, tint(fit));
      centered(160, 175, t(WHY[fit][0]), tint(fit), true);
      centered(160, 186, t(WHY[fit][1]), GREY, true);
    }
    centered(160, 204, t(N_VERSIONS_HELP), GREY, true);
    foot();
    fabgl::VirtualKeyItem item;
    if (!nextKey(item)) return -1;
    auto k = item.vk;
    if (k == fabgl::VK_UP && count)
      sel = (sel + count - 1) % count;
    else if (k == fabgl::VK_DOWN && count)
      sel = (sel + 1) % count;
    else if (k == fabgl::VK_PAGEUP)
      sel = std::max(0, sel - ROWS);
    else if (k == fabgl::VK_PAGEDOWN && count)
      sel = std::min(count - 1, sel + ROWS);
    else if (k == fabgl::VK_r || k == fabgl::VK_R || k == fabgl::VK_O)  // R, or START of a pad
      return CHOOSE_SCAN;
    else if (k == fabgl::VK_ESCAPE)
      return -1;
    else if ((k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) && count) {
      if (fresh[sel] == ALL) return CHOOSE_ALL;
      if (!fit) return fresh[sel];
      // not without saying so: it is downloaded all the same when that is what is wanted
      box(16, 84, 288, 64, BLACK, tint(fit), 2);
      centered(160, 92, t(WHY[fit][0]), tint(fit), true);
      centered(160, 108, t(N_FIT_ASK), WHITE, true);
      centered(160, 128, t(N_FIT_KEYS), CYAN, true);
      for (;;) {
        if (!nextKey(item)) return -1;
        if (keysChanged) {
          box(20, 124, 280, 12, BLACK, BLACK, 0);
          centered(160, 128, t(N_FIT_KEYS), CYAN, true);
        }
        if (item.vk == fabgl::VK_RETURN || item.vk == fabgl::VK_KP_ENTER) return fresh[sel];
        if (item.vk == fabgl::VK_ESCAPE) break;
      }
    }
  }
}

void NetUi::status(WifiStatus const & w, std::string const & apPassword, std::string const & hostname,
                   Activity const & a, bool full, std::string const & versions) {
  if (full) {
    statusBar = -1;
    qrShown.clear();
    clear();
    header(t(N_TITLE), WHITE);
    foot();
    keysRow(keysOf(t(N_HELP)));
  }
  const int CHARS = 53;  // small font, whole width
  std::string first, second, state;
  RGB888 color = WHITE;
  switch (w.state) {
  case WIFI_ACCESS_POINT:
    first = format(t(N_OWN_NETWORK), w.ssid.c_str());
    second = format(t(N_PASSWORD), apPassword.c_str());
    break;
  case WIFI_CONNECTING:
    state = w.lost ? t(N_RECONNECTING) : format(t(N_CONNECTING), w.ssid.c_str());
    color = YELLOW;
    break;
  case WIFI_CONNECTED:
    state = format(t(N_CONNECTED), w.ssid.c_str());
    color = GREEN;
    break;
  case WIFI_FAILED:
    state = format(t(N_FAILED), w.ssid.c_str());
    color = RED;
    break;
  case WIFI_OFF:
    state = t(N_NO_NETWORK);
    color = AMBER;
    break;
  }
  // on the left a QR code: the own network to join it (its name and password), or the page
  bool reachable = !w.ip.empty();
  std::string code;
  if (w.state == WIFI_ACCESS_POINT) {
    auto esc = [](std::string const & s) {
      std::string o;
      for (char ch : s) {
        if (ch == '\\' || ch == ';' || ch == ',' || ch == ':' || ch == '"') o += '\\';
        o += ch;
      }
      return o;
    };
    code = "WIFI:T:WPA;S:" + esc(w.ssid) + ";P:" + esc(apPassword) + ";;";
  } else if (reachable)
    code = "http://" + w.ip + "/";
  if (code != qrShown) {
    qrShown = code;
    qr(code);
  }
  // on the right, lines of 29 small characters
  const int RX = 140, RCHARS = 29;
  auto right = [&](int y, std::string const & s, RGB888 c) {
    std::string l = latin1(s);
    if (l.size() > (size_t)RCHARS) l = l.substr(0, RCHARS - 1) + "~";
    box(RX, y, RCHARS * 6, 10, BLACK, BLACK, 0);
    text(RX, y, utf8(l), c, true);
  };
  if (w.state == WIFI_ACCESS_POINT) {
    right(36, first, WHITE);
    right(48, second, YELLOW);
  } else {
    right(36, state, color);
    right(48, "", WHITE);
  }
  // the addresses under what they are, two characters in; a long name goes without its http://
  auto address = [&](int y, const char * scheme, std::string const & host, RGB888 c) {
    std::string l = std::string("  ") + scheme + host;
    right(y, !reachable ? "" : l.size() > (size_t)RCHARS ? "  " + host : l, c);
  };
  right(68, reachable ? "Web:" : "", GREY);
  address(80, "http://", hostname + ".local", CYAN);
  address(92, "http://", w.ip, WHITE);
  bool client = ftp == FTP_CONNECTED;
  right(112, !reachable || ftp == FTP_OFF ? "" : client ? t(N_FTP_CLIENT) : "FTP:", client ? GREEN : GREY);
  if (ftp != FTP_OFF)
    address(124, "ftp://", w.ip, CYAN);
  else
    right(124, "", CYAN);

  // transfer in progress and the last things done
  bool busy = a.doing != N_COUNT;
  if (busy) {
    line(0, 150, CHARS, format(t(a.doing), a.name.c_str()), a.doing == N_UPDATING ? YELLOW : WHITE, true);
    int pc = a.total ? (int)((uint64_t)a.done * 100 / a.total) : 0;
    bar(40, 163, 240, 8, pc, statusBar);
    // under the bar, in the place of the oldest thing done: how much and how fast
    std::string s;
    if (a.doing != N_REWRITING && a.doing != N_UPDATING && a.doing != N_CHECKING) {  // a percentage, or nothing
      s = size(a.done) + (a.total ? " / " + size(a.total) : "");
      int64_t ms = esp_timer_get_time() / 1000 - a.startedMs;
      if (ms > 500) s += "   " + std::to_string((unsigned)((uint64_t)a.done * 1000 / ms / 1024)) + " KB/s";
    }
    line(0, 172, CHARS, s, GREY, true);
  } else {
    line(0, 150, CHARS, versions, versionsColor, true);
    if (statusBar >= 0 || full) {
      box(40, 163, 240, 8, BLACK, BLACK, 0);
      statusBar = -1;
    }
  }
  for (int i = busy ? 1 : 0; i < 3; ++i) {
    int k = (int)a.events.size() - 3 + i;
    std::string s;
    RGB888 c = GREY;
    if (k >= 0) {
      s = format(t(a.events[k].what), a.events[k].name.c_str());
      if (a.events[k].what == N_REJECTED || a.events[k].what == N_LOADER_FAILED)
        c = RED;
      else if (k == (int)a.events.size() - 1)
        c = GREEN;
    }
    line(0, 172 + i * 10, CHARS, s, c, true);
  }
}

// A QR code in the panel on the left (x 8, y 30, up to 104 pixels): the biggest square for each
// module that fits, a white border of one module; empty: the panel alone
void NetUi::qr(std::string const & data) {
  box(8, 30, 120, 112, BLACK, BLACK, 0);
  if (data.empty()) return;
  uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  if (!qrcodegen_encodeText(data.c_str(), tmp, code, qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true)) return;
  int n = qrcodegen_getSize(code), scale = std::max(1, 108 / (n + 2));
  int size = (n + 2) * scale, x0 = 8 + (120 - size) / 2, y0 = 30 + (112 - size) / 2;
  // the code is black on white whatever the theme: phones read it so
  box(x0, y0, size, size, PURE_WHITE, PURE_WHITE, 0);
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n;) {
      if (!qrcodegen_getModule(code, x, y)) {
        ++x;
        continue;
      }
      int run = 1;
      while (x + run < n && qrcodegen_getModule(code, x + run, y)) ++run;
      box(x0 + (x + 1) * scale, y0 + (y + 1) * scale, run * scale, scale, INK, INK, 0);
      x += run;
    }
}

void NetUi::progress(int percent) { bar(40, 140, 240, 12, percent, messageBar); }

void NetUi::transfer(uint32_t done, uint32_t total, int ms) {
  progress(total ? (int)((uint64_t)done * 100 / total) : 0);
  std::string s = size(done) + (total ? " / " + size(total) : "");
  if (ms > 500) s += "   " + std::to_string((unsigned)((uint64_t)done * 1000 / ms / 1024)) + " KB/s";
  line(40, 158, 30, s, GREY, false);
}

// The steps of a search in groups: one for each emulator (its GitHub and its web page), the loader,
// the firmware database and the clock, in the order they come
struct SearchGroup {
  Target kind;
  std::vector<const ScanStep *> steps;
  StepState state;  // stepsTogether
  uint32_t bytes = 0;
  int offers = 0, fresh = 0;
  bool limited = false;  // GitHub takes no more questions for a while
};

static std::vector<SearchGroup> searchGroups(std::vector<ScanStep> const & steps) {
  std::vector<SearchGroup> groups;
  for (auto const & st : steps) {
    SearchGroup * g = nullptr;
    for (auto & x : groups)
      if (x.kind == st.kind) g = &x;
    if (!g) {
      groups.emplace_back();
      g = &groups.back();
      g->kind = st.kind;
      g->state = STEP_DONE;
    }
    g->steps.push_back(&st);
  }
  for (auto & g : groups) {
    bool has[4] = {};
    for (auto const * st : g.steps) {
      has[st->state] = true;
      if (st->state == STEP_WORKING) g.bytes += st->bytes;
      g.offers += st->offers;
      g.fresh += st->fresh;
      g.limited = g.limited || st->limited;
    }
    g.state = stepsTogether(has, g.fresh > 0);
  }
  return groups;
}

// What the search says of a source that failed, up to 19 letters
std::string NetUi::failedText(bool limited) {
  int minutes = limited ? githubWait() : 0;
  return minutes ? format(t(N_SCAN_LIMIT), minutes) : std::string(t(N_SCAN_ERROR));
}

std::string NetUi::groupTitle(int kind) {
  return kind == TARGET_CLOCK ? t(N_SCAN_CLOCK) : kind == TARGET_LIST ? t(N_SCAN_LIST) : targetTitle((Target)kind);
}

void NetUi::searching(std::vector<ScanStep> const & steps, bool full) {
  std::vector<SearchGroup> groups = searchGroups(steps);
  bool marks = followMarks();
  const int ROWS = 7, TOP = 51, STEP = 22;
  if (full) {
    clear();
    header(t(N_SEARCHING), WHITE);
    foot();
    box(4, 44, 312, 164, PANEL, DIM);
    searchRows.assign(ROWS, std::string());
  } else if (marks)
    foot();
  // how far it is: the groups ended, and a bar
  int ended = 0, at = 0;
  for (size_t i = 0; i < groups.size(); ++i) {
    if (groups[i].state == STEP_DONE || groups[i].state == STEP_FAILED) ++ended;
    if (groups[i].state == STEP_WORKING) at = i;
  }
  char head[48];
  snprintf(head, sizeof(head), t(N_SCAN_OF), ended, (int)groups.size());
  box(4, 28, 112, 12, BLACK, BLACK, 0);
  text(8, 30, head, WHITE, true);
  int drawn = -1;
  bar(120, 29, 192, 10, groups.empty() ? 0 : ended * 100 / (int)groups.size(), drawn);
  // seven at a time, the one under way among them
  int first = std::max(0, std::min(at - ROWS / 2, (int)groups.size() - ROWS));
  for (int row = 0; row < ROWS; ++row) {
    int i = first + row, y = TOP + row * STEP;
    std::string key, state;
    RGB888 color = GREY;
    if (i < (int)groups.size()) {
      SearchGroup const & g = groups[i];
      switch (g.state) {
      case STEP_WAITING: state = t(N_SCAN_WAITING); break;
      case STEP_WORKING:
        state = g.bytes ? format(t(N_SCAN_RECEIVING), size(g.bytes).c_str()) : std::string(t(N_SCAN_CONNECTING));
        color = YELLOW;
        break;
      case STEP_DONE:
        if (g.kind == TARGET_CLOCK)
          state = "OK";
        else {
          char b[64];
          snprintf(b, sizeof(b), t(N_SCAN_FOUND), g.fresh, g.offers);
          state = b;
        }
        color = GREEN;
        break;
      case STEP_FAILED:
        state = failedText(g.limited);
        color = RED;
        break;
      }
      key = std::to_string(g.kind) + "|" + std::to_string(g.state) + "|" + state;
      for (auto const * st : g.steps) key += "|" + std::to_string(st->state);
    }
    if (!full && searchRows[row] == key) continue;
    searchRows[row] = key;
    bool on = i < (int)groups.size() && groups[i].state == STEP_WORKING;
    box(6, y - 4, 300, 20, on ? DARK : PANEL, on ? SELLINE : PANEL, on ? 1 : 0);
    if (i >= (int)groups.size()) continue;
    SearchGroup const & g = groups[i];
    stateMark(12, y + 2, g.state);
    std::string title = groupTitle(g.kind);
    text(26, y, title, on ? SELTEXT : g.state == STEP_WAITING ? GREY : WHITE);
    // the sources of an emulator, as tags lit as they go: GitHub, its web page
    if (g.kind != TARGET_CLOCK && g.kind != TARGET_LIST && g.kind != TARGET_LOADER) {
      int x = 26 + (int)latin1(title).size() * 8 + 8;
      for (auto const * st : g.steps) {
        const char * name = st->repo.find("://") != std::string::npos ? "Web" : "GitHub";
        int w = (int)strlen(name) * 6 + 5;
        RGB888 fill = st->state == STEP_DONE      ? RGB888(0, 85, 0)
                      : st->state == STEP_WORKING ? RGB888(85, 85, 0)
                      : st->state == STEP_FAILED  ? RGB888(85, 0, 0)
                                                  : PANEL;
        box(x, y + 1, w, 11, fill, DIM);
        text(x + 3, y + 2, name, on ? SELTEXT : GREY, true);
        x += w + 3;
      }
    }
    text(300 - (int)latin1(state).size() * 6, y + 2, state, color, true);
  }
  // the part of the list shown
  if ((int)groups.size() > ROWS) {
    int h = ROWS * STEP, thumb = std::max(8, h * ROWS / (int)groups.size());
    box(310, TOP - 4, 2, h, DIM, DIM, 0);
    box(310, TOP - 4 + (h - thumb) * first / ((int)groups.size() - ROWS), 2, thumb, CYAN, CYAN, 0);
  }
}

bool NetUi::searchSummary(std::vector<ScanStep> const & steps) {
  std::vector<SearchGroup> groups = searchGroups(steps);
  clear();
  header(t(N_SEARCHING), WHITE);
  followKeys();
  sumKeys = true;
  footer();
  centered(160, 28, t(N_SUM_TITLE), GREEN);
  // one line a group, eight at most (the clock and what is left over go first)
  int skip = std::max(0, (int)groups.size() - 8);
  box(4, 46, 312, 164, PANEL, DIM);
  int y = 52;
  for (auto const & g : groups) {
    if (skip && g.kind == TARGET_CLOCK) {
      --skip;
      continue;
    }
    if (y > 192) break;
    std::string what;
    RGB888 color = GREY;
    if (g.state == STEP_FAILED) {
      what = failedText(g.limited);
      color = RED;
    } else if (g.kind == TARGET_CLOCK)
      what = "OK";
    else if (g.fresh) {
      what = g.fresh == 1 ? std::string(t(N_SUM_NEW_ONE)) : format(t(N_SUM_NEW), g.fresh);
      color = GREEN;
    } else
      what = t(N_SUM_NONE);
    stateMark(12, y + 2, g.state);
    text(26, y, groupTitle(g.kind), WHITE);
    text(306 - (int)latin1(what).size() * 6, y + 2, what, color, true);
    box(10, y + 16, 298, 1, DIM, DIM, 0);
    y += 20;
  }
  bool versions = false;
  fabgl::VirtualKeyItem item;
  while (nextKey(item)) {  // false: the app has to restart
    if (keysChanged) footer();
    versions = item.vk == fabgl::VK_RETURN || item.vk == fabgl::VK_KP_ENTER || item.vk == fabgl::VK_SPACE;
    if (versions || item.vk == fabgl::VK_ESCAPE) break;
  }
  sumKeys = false;
  return versions;
}

// Signal strength as four bars
static int bars(int rssi) { return rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1; }

int NetUi::chooseNetwork(std::vector<Network> const & list, std::string const & current) {
  int count = list.size() + 2, sel = 0;
  for (int i = 0; i < (int)list.size(); ++i)
    if (list[i].ssid == current) sel = i;
  const int ROWS = 9;
  for (;;) {
    clear();
    header(t(N_NETWORKS), WHITE);
    if (list.empty()) centered(160, 30, t(N_NONE_FOUND), GREY, true);
    int first = std::max(0, std::min(sel - ROWS / 2, count - ROWS));
    for (int r = 0; r < ROWS && first + r < count; ++r) {
      int i = first + r, y = 46 + r * 16;
      bool on = i == sel;
      if (on) box(12, y - 3, 296, 15, DARK, SELLINE);
      if (i < (int)list.size()) {
        Network const & n = list[i];
        text(24, y, n.ssid.substr(0, 34), n.ssid == current ? GREEN : on ? WHITE : GREY, true);
        for (int b = 0; b < 4; ++b)
          box(268 + b * 5, y + 8 - b * 2, 3, 2 + b * 2, b < bars(n.rssi) ? WHITE : DIM, b < bars(n.rssi) ? WHITE : DIM,
              0);
        if (!n.open) {  // padlock
          box(254, y + 3, 7, 6, AMBER, AMBER, 0);
          box(255, y, 5, 4, on ? DARK : BLACK, AMBER, 1);
        }
      } else
        text(24, y, t(i == (int)list.size() ? N_HIDDEN : N_ACCESS_POINT), CYAN, true);
    }
    if (first > 0) triangle(160, 38, 2, WHITE);
    if (first + ROWS < count) triangle(160, 192, 3, WHITE);
    centered(160, 204, t(N_LIST_HELP), GREY, true);
    foot();
    fabgl::VirtualKeyItem item;
    if (!nextKey(item)) return -1;
    auto k = item.vk;
    if (k == fabgl::VK_UP)
      sel = (sel + count - 1) % count;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % count;
    else if (k == fabgl::VK_PAGEUP)
      sel = std::max(0, sel - ROWS);
    else if (k == fabgl::VK_PAGEDOWN)
      sel = std::min(count - 1, sel + ROWS);
    else if (k == fabgl::VK_r || k == fabgl::VK_R || k == fabgl::VK_O)  // R, or START of a pad
      return CHOOSE_SCAN;
    else if (k == fabgl::VK_ESCAPE)
      return -1;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER)
      return sel < (int)list.size() ? sel : sel == (int)list.size() ? CHOOSE_HIDDEN : CHOOSE_OWN;
  }
}
