// The presets a version can start with (P, or Shift+Enter): one is chosen and the version starts with it.
#include <algorithm>

#include "charset.h"
#include "input.h"
#include "presets.h"
#include "ui.h"

bool Ui::choosePreset(std::vector<Preset> const & list, std::string const & forVersion, std::string & name) {
  const int TOP = 50, STEP = 12, ROWS = 13;
  const int count = list.size();
  int sel = 0, first = 0;
  auto row = [&](int i) {
    int y = TOP + (i - first) * STEP;
    bool on = i == sel;
    box(12, y - 2, 296, STEP, on ? DARK : BLACK, on ? SELLINE : BLACK, on ? 1 : 0);
    if (i >= count) return;
    text(26, y, utf8(shorten(latin1(list[i].name), 34)), on ? SELTEXT : WHITE, true);
    std::string n = std::to_string(list[i].edits.size());
    text(300 - (int)n.size() * 6, y, n, GREY, true);
  };
  auto foot = [&]() { centered(160, 222, tr(S_NUM_HELP), GREY, true); };
  clear();
  header(tr(S_PRESETS), WHITE);
  text(14, 32, utf8(shorten(latin1(forVersion), 48)), AMBER, true);
  for (int i = 0; i < ROWS; ++i) row(i);
  band(214, 26, theme->bar);
  band(214, 1, theme->barLine);
  foot();
  version();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) {
      band(215, 25, theme->bar);
      foot();
    }
    if (k == fabgl::VK_ESCAPE) return false;
    if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE) {
      name = list[sel].name;
      return true;
    }
    int was = sel, top = first;
    if (k == fabgl::VK_UP)
      sel = (sel + count - 1) % count;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % count;
    else if (k == fabgl::VK_PAGEUP || k == fabgl::VK_KP_PAGEUP)
      sel = std::max(0, sel - ROWS);
    else if (k == fabgl::VK_PAGEDOWN || k == fabgl::VK_KP_PAGEDOWN)
      sel = std::min(count - 1, sel + ROWS);
    else if (k == fabgl::VK_HOME || k == fabgl::VK_KP_HOME)
      sel = 0;
    else if (k == fabgl::VK_END || k == fabgl::VK_KP_END)
      sel = count - 1;
    if (sel == was) continue;
    first = std::max(std::min(first, sel), sel - ROWS + 1);
    if (first != top)
      for (int i = first; i < first + ROWS; ++i) row(i);
    else {
      row(was);
      row(sel);
    }
  }
}
