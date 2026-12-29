// The slots of the flash: what each one holds and what can be done with it.
#include <algorithm>
#include <string.h>

#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

#include "bt.h"
#include "customrom.h"
#include "expand.h"
#include "input.h"
#include "layout.h"
#include "logos.h"
#include "slotstate.h"
#include "ui.h"

// Two columns of slots, each with the logo of its emulator and, beside it, what it is, the version and
// its size. Under them, the slot pointed at and what can be done with it.
bool Ui::slots(std::vector<Emulator> const & list, Version const * chosen, std::string & id, int & slot) {
  static const Str USE[] = { S_SLOT_FREE, S_SLOT_BEFORE, S_FLASHED, S_LOADED, S_COUNT, S_SLOT_SPARE };
  const RGB888 COLOR[] = { GREY, AMBER, CYAN, GREEN, WHITE, GREY };
  std::vector<SlotInfo> all = slotList();
  int count = all.size();
  if (!count) return false;
  const int ROWS = 4;
  int sel = 0, top = 0;  // top: the first row shown
  for (int i = 0; i < count; ++i)
    if (all[i].use == USE_LOADED) sel = i;
  int chosenEmulator = 0;
  if (chosen)
    while (list[chosenEmulator].key != emulatorKey(chosen->id)) ++chosenEmulator;
  auto emulatorOf = [&](SlotInfo const & s) {
    int at = list.size() - 1;
    while (at >= 0 && list[at].key != emulatorKey(s.id)) --at;
    return s.id.empty() ? -1 : at;
  };
  // the version in a slot, if it is still on the card: only then it can start
  auto versionIn = [&](SlotInfo const & s) -> Version const * {
    int e = emulatorOf(s);
    if (e >= 0)
      for (auto const & v : list[e].versions)
        if (v.id == s.id) return &v;
    return nullptr;
  };
  auto nameOf = [&](SlotInfo const & s) {
    Version const * v = versionIn(s);
    return v ? v->shown() : versionOfId(s.id);
  };
  auto cell = [&](int i) {
    SlotInfo const & s = all[i];
    int x = 4 + i % 2 * 158, y = 28 + (i / 2 - top) * 40, e = emulatorOf(s);
    bool on = i == sel;
    RGB888 back = on ? DARK : s.id.empty() ? BLACK : PANEL;
    box(x, y, 154, 38, back, on ? SELLINE : DIM, on ? 2 : 1);
    if (s.use == USE_LOADER)
      smallLogo(x + 11, y + 5, back, on ? SELTEXT : WHITE);
    else if (s.use == USE_FREE || s.use == USE_SPARE)
      centered(x + 52, y + 15, slotLabel(s.n), DIM);
    else if (e >= 0 && logo(e).data)
      image(x + 4 + (96 - logo(e).w) / 2, y + 3 + (32 - logo(e).h) / 2, logo(e));
    else
      centered(x + 52, y + 15, utf8(shorten(latin1(e >= 0 ? list[e].title : emulatorKey(s.id)), 11)), WHITE);
    auto side = [&](int dy, std::string const & t, RGB888 color) {
      text(x + 103, y + dy, utf8(shorten(latin1(t), 8)), on ? SELTEXT : color, true);
    };
    side(4, s.use == USE_LOADER ? "loader" : tr(USE[s.use]), COLOR[s.use]);
    if (s.use != USE_FREE && s.use != USE_SPARE)
      side(15, s.use == USE_LOADER ? esp_ota_get_app_description()->version : nameOf(s), WHITE);
    side(26, kilobytes(s.size), GREY);
  };
  // what ENTER can do in the slot pointed at
  enum { START, PUT, EMPTY };
  std::vector<int> actions;
  auto actionText = [&](int a) {
    std::string name = chosen ? list[chosenEmulator].title + " " + chosen->shown() : "";
    return a == PUT ? format(tr(S_SLOT_PUT), name.c_str()) : std::string(tr(a == START ? S_SLOT_START : S_SLOT_EMPTY));
  };
  auto foot = [&]() {
    SlotInfo const & s = all[sel];
    actions.clear();
    if (versionIn(s)) actions.push_back(START);
    if (chosen && chosen->id != s.id && slotTakes(s.n, list[chosenEmulator].key)) actions.push_back(PUT);
    if (canFreeSlot(s)) actions.push_back(EMPTY);
    box(0, 188, 320, 34, BLACK, BLACK, 0);
    std::string what = format(tr(S_SLOT_N), slotLabel(s.n).c_str()) + " · " + kilobytes(s.size);
    int e = emulatorOf(s);
    if (!s.id.empty()) what += " · " + (e >= 0 ? list[e].title : emulatorKey(s.id)) + " " + nameOf(s);
    centered(160, 190, utf8(shorten(latin1(what), 47)), WHITE, true);
    if (top > 0) triangle(8, 194, 2, CYAN);  // more slots above or below
    if ((top + ROWS) * 2 < count) triangle(312, 194, 3, CYAN);
    // the only thing ENTER does is said; several are chosen in a menu
    if (actions.size() == 1) centered(160, 201, utf8(shorten(latin1(actionText(actions[0])), 50)), AMBER, true);
    centered(160, 212, tr(S_BT_HELP), GREY, true);
  };
  // the row of the slot pointed at in sight; true if the others moved
  auto follow = [&]() {
    int was = top, row = sel / 2;
    top = std::max(0, std::min(std::max(row - ROWS + 1, std::min(top, row)), (count + 1) / 2 - ROWS));
    return top != was;
  };
  auto cells = [&]() {
    box(0, 28, 320, ROWS * 40, BLACK, BLACK, 0);
    for (int i = top * 2; i < std::min(count, (top + ROWS) * 2); ++i) cell(i);
  };
  auto draw = [&]() {
    follow();
    clear();
    header(tr(S_H_SLOTS), WHITE);
    cells();
    foot();
    version();
  };
  // the menu of a slot with more than one; -1 with ESC
  auto choose = [&]() {
    int at = 0, n = actions.size();
    panel();
    for (;;) {
      for (int i = 0; i < n; ++i) {
        int y = 92 + i * 20;
        box(40, y - 5, 240, 18, i == at ? DARK : PANEL, i == at ? SELLINE : PANEL, i == at ? 1 : 0);
        text(50, y, utf8(shorten(latin1(actionText(actions[i])), 37)), i == at ? SELTEXT : WHITE, true);
      }
      bool down = false;
      auto k = waitKeyOf(ps2->keyboard(), &down, -1);
      if (!down) continue;
      if (k == fabgl::VK_ESCAPE) return -1;
      if (k == fabgl::VK_UP) at = (at + n - 1) % n;
      if (k == fabgl::VK_DOWN) at = (at + 1) % n;
      if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) return actions[at];
    }
  };
  draw();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) foot();
    int was = sel;
    if (k == fabgl::VK_ESCAPE || k == fabgl::VK_s || k == fabgl::VK_S)
      return false;
    else if (k == fabgl::VK_UP)
      sel = sel >= 2 ? sel - 2 : std::min(count - 1, (count - 1) / 2 * 2 + sel);
    else if (k == fabgl::VK_DOWN)
      sel = sel / 2 < (count - 1) / 2 ? std::min(count - 1, sel + 2) : sel % 2;
    else if (k == fabgl::VK_LEFT || k == fabgl::VK_RIGHT)
      sel = std::min(count - 1, sel ^ 1);
    else if ((k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) && !actions.empty()) {
      int action = actions.size() == 1 ? actions[0] : choose();
      if (action == START || action == PUT) {
        id = action == START ? all[sel].id : chosen->id;
        slot = action == START ? -1 : all[sel].n;
        return true;
      }
      if (action == EMPTY) {
        Failure f = freeSlot(all[sel].n, *this);
        if (failed(f)) {
          error(f);
          // a key pressed from now on: the release of the one that emptied the slot does not count
          down = false;
          for (int64_t until = esp_timer_get_time() + 5 * 1000000LL; !down && esp_timer_get_time() < until;)
            if (waitKeyOf(ps2->keyboard(), &down, 200) == fabgl::VK_NONE) down = false;
        }
        all = slotList();  // two halves can be one slot again
        count = all.size();
        sel = std::min(sel, count - 1);
        was = sel;  // the last one may be gone, and draw() shows them all
      }
      draw();
    }
    if (was != sel) {
      if (follow())
        cells();
      else {
        cell(was);
        cell(sel);
      }
      foot();
    }
  }
}
