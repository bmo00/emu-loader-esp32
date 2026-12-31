// What the number keys of the menu start: the nine keys, and the emulator and the version of one.
#include <algorithm>

#include "charset.h"
#include "emulators.h"
#include "input.h"
#include "layout.h"
#include "menu.h"
#include "ui.h"

// The digit of a key, from 0; -1 for any other key
static int digitKey(fabgl::VirtualKey k) {
  if (k >= fabgl::VK_1 && k <= fabgl::VK_9) return k - fabgl::VK_1;
  if (k >= fabgl::VK_KP_1 && k <= fabgl::VK_KP_9) return k - fabgl::VK_KP_1;
  return -1;
}

bool Ui::numberKeys(std::vector<Emulator> const & list, std::string const & loaded, Config & c) {
  const int TOP = 46, STEP = 18;
  int sel = 0;
  bool changed = false;
  auto row = [&](int i) {
    int y = TOP + i * STEP, e, v;
    bool on = i == sel, set = !c.numberBoot[i].empty();
    box(8, y - 5, 304, 18, on ? DARK : BLACK, on ? SELLINE : BLACK, on ? 1 : 0);
    box(14, y - 3, 15, 14, PANEL, !set ? DIM : on ? SELLINE : CYAN);
    text(19, y - 1, std::to_string(i + 1), set ? WHITE : GREY, true);
    if (!set) {
      int own = numberEmulator(list, i);
      std::string what = own >= 0 ? format(tr(S_NUM_AUTO), list[own].title.c_str()) : tr(S_NUM_NONE);
      text(40, y, utf8(shorten(latin1(what), 44)), on ? SELTEXT : own >= 0 ? GREY : DIM, true);
      return;
    }
    bool there = numberVersion(list, c.numberBoot[i], loaded, pinned, e, v);
    std::string title, name, kind;
    fabgl::RGB888 color = RED;
    if (there) {
      Version const & x = list[e].versions[v];
      title = list[e].title;
      name = x.shown() + (c.numberPreset[i].empty() ? "" : " [" + c.numberPreset[i] + "]");
      int stage = std::max(0, std::min<int>(x.stage, STAGE_RELEASE));
      kind = tr((Str)(S_STAGE_ALPHA + stage));
      color = on ? SELTEXT : stage == STAGE_RELEASE ? RGB888(85, 255, 85) : PURE_AMBER;
    } else {
      std::string key = emulatorKey(c.numberBoot[i]);
      EmulatorInfo const * known = findEmulator(key);
      title = known ? known->title : key;
      name = c.numberBoot[i].find('/') == std::string::npos ? "" : versionOfId(c.numberBoot[i]);
      kind = tr(S_NUM_MISSING);
    }
    int right = 306 - textChars(kind) * 6;
    text(40, y, utf8(shorten(latin1(title), 11)), on ? SELTEXT : there ? CYAN : RED, true);
    text(112, y, utf8(shorten(latin1(name), (right - 118) / 6)), on ? SELTEXT : there ? WHITE : RED, true);
    text(right, y, kind, color, true);
  };
  // DEL is not named to a pad, which has no such button: (none) is in the list of versions for it
  auto foot = [&]() {
    band(214, 26, theme->bar);
    band(214, 1, theme->barLine);
    centered(160, 222, tr(!pad && !c.numberBoot[sel].empty() ? S_ROM_HELP : S_BT_HELP), GREY, true);
  };
  auto draw = [&]() {
    clear();
    header(tr(S_H_NUMBERS), WHITE);
    centered(160, 27, tr(S_NUM_WHAT), GREY, true);
    for (int i = 0; i < NUMBER_KEYS; ++i) row(i);
    foot();
  };
  draw();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) foot();
    int was = sel;
    if (k == fabgl::VK_UP)
      sel = (sel + NUMBER_KEYS - 1) % NUMBER_KEYS;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % NUMBER_KEYS;
    else if (digitKey(k) >= 0)
      sel = digitKey(k);
    else if (k == fabgl::VK_ESCAPE || k == fabgl::VK_n || k == fabgl::VK_N)
      return changed;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE) {
      if (list.empty()) continue;  // nothing to choose
      if (chooseNumber(list, loaded, sel, c.numberBoot[sel])) {
        c.numberPreset[sel].clear();  // the one of the version there was
        changed = true;
      }
      draw();
    } else if ((k == fabgl::VK_DELETE || k == fabgl::VK_KP_DELETE || k == fabgl::VK_BACKSPACE) &&
               !c.numberBoot[sel].empty()) {
      c.numberBoot[sel].clear();
      c.numberPreset[sel].clear();
      changed = true;
      row(sel);
      foot();
    }
    if (was != sel) {
      row(was);
      row(sel);
      foot();
    }
  }
}

// The emulators on the left, the versions of the one selected on the right, with "(none)" before them. All of them,
// whatever the filter of the menu says
bool Ui::chooseNumber(std::vector<Emulator> const & list, std::string const & loaded, int number, std::string & spec) {
  const int TOP = 50, STEP = 16, ROWS = 10;
  int emulator = 0, version = -1, count = list.size();
  bool there = numberVersion(list, spec, loaded, pinned, emulator, version);
  int at = there ? version + 1 : 1;  // in the list of versions, where 0 is "(none)"
  bool right = there;                // the arrows are on the versions
  auto total = [&]() { return (int)list[emulator].versions.size() + 1; };
  auto firstOf = [&](int sel, int n) { return std::max(0, std::min(sel - ROWS / 2, n - ROWS)); };
  auto emulators = [&]() {
    int first = firstOf(emulator, count);
    for (int r = 0; r < ROWS; ++r) {
      int i = first + r, y = TOP + r * STEP;
      bool on = i == emulator && i < count, lit = on && !right;
      box(6, y - 3, 92, 15, lit ? DARK : BLACK, lit ? SELLINE : on ? DIM : BLACK, on ? 1 : 0);
      if (i >= count) continue;
      std::string n = std::to_string(list[i].versions.size());
      text(12, y, utf8(shorten(latin1(list[i].title), 11)), lit ? SELTEXT : on ? WHITE : GREY, true);
      text(94 - (int)n.size() * 6, y, n, lit ? SELTEXT : on ? CYAN : GREY, true);
    }
    if (count > ROWS) scrollBar(101, TOP - 3, ROWS * STEP - 1, ROWS, emulator, count);
  };
  auto versions = [&]() {
    int first = firstOf(at, total());
    for (int r = 0; r < ROWS; ++r) {
      int i = first + r, y = TOP + r * STEP;
      bool on = i == at && i < total();
      if (i > 0 && i < total()) {
        Version const & v = list[emulator].versions[i - 1];
        versionRow(110, y, 196, v, on, held(v, loaded), false, right);
        continue;
      }
      box(110, y - 3, 196, 15, on && right ? DARK : PANEL, !on ? PANEL : right ? SELLINE : DIM, on ? 1 : 0);
      if (i == 0) text(116, y, tr(S_ROM_NONE), on && right ? SELTEXT : GREY, true);
    }
    if (total() > ROWS)
      scrollBar(310, TOP - 3, ROWS * STEP - 1, ROWS, at, total());
    else
      box(310, TOP - 3, 2, ROWS * STEP - 1, BLACK, BLACK, 0);
  };
  clear();
  header(format(tr(S_NUM_KEY), number + 1), WHITE);
  text(12, 30, tr(S_H_EMULATOR), CYAN, true);
  box(105, 28, 1, 182, DIM, DIM, 0);
  text(116, 30, tr(S_COL_VERSION), CYAN, true);
  text(202, 30, tr(S_COL_TYPE), CYAN, true);
  text(252, 30, tr(S_COL_DATE), CYAN, true);
  box(110, 42, 204, 1, DIM, DIM, 0);
  band(214, 26, theme->bar);
  band(214, 1, theme->barLine);
  emulators();
  versions();
  auto foot = [&]() { centered(160, 222, tr(S_NUM_HELP), GREY, true); };
  foot();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) {
      band(215, 25, theme->bar);
      foot();
    }
    if (k == fabgl::VK_ESCAPE) return false;
    bool enter = k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE;
    if (enter && right) {
      std::string now = at ? list[emulator].versions[at - 1].id : "";
      bool other = now != spec;
      spec = now;
      return other;
    }
    bool side = right;
    if (enter || k == fabgl::VK_RIGHT)
      right = true;
    else if (k == fabgl::VK_LEFT)
      right = false;
    if (side != right) {
      emulators();
      versions();
      continue;
    }
    int n = right ? total() : count, to = right ? at : emulator, from = to;
    if (k == fabgl::VK_UP)
      to = (to + n - 1) % n;
    else if (k == fabgl::VK_DOWN)
      to = (to + 1) % n;
    else if (k == fabgl::VK_PAGEUP || k == fabgl::VK_KP_PAGEUP)
      to = std::max(0, to - ROWS);
    else if (k == fabgl::VK_PAGEDOWN || k == fabgl::VK_KP_PAGEDOWN)
      to = std::min(n - 1, to + ROWS);
    else if (k == fabgl::VK_HOME || k == fabgl::VK_KP_HOME)
      to = 0;
    else if (k == fabgl::VK_END || k == fabgl::VK_KP_END)
      to = n - 1;
    if (to == from) continue;
    if (right)
      at = to;
    else {
      emulator = to;
      at = std::min(1, total() - 1);
      emulators();
    }
    versions();
  }
}
