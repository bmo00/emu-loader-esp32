// The custom ROMs: one per place, chosen on the card.
#include <algorithm>
#include <string.h>

#include "bt.h"
#include "customrom.h"
#include "input.h"
#include "layout.h"
#include "logger.h"
#include "slotstate.h"
#include "ui.h"

void Ui::customRoms() {
  int sel = 0;
  CustomRom roms[ROM_SLOTS];
  auto row = [&](int i) {
    int y = 40 + i * 22;
    if (i == sel) name.text.clear();
    box(12, y - 6, 296, 20, i == sel ? DARK : BLACK, i == sel ? SELLINE : BLACK, i == sel ? 1 : 0);
    CustomRom const & r = roms[i];
    bool set = !r.name.empty(), good = set && romComplete((RomSlot)i, r.size);
    text(26, y, ROM_SLOT[i].title, i == sel ? SELTEXT : CYAN);
    if (!set) {
      text(74, y + 1, tr(S_ROM_NONE), GREY, true);
      return;
    }
    std::string size = r.joined ? "16 KB + BASIC 48" : kilobytes(r.size);
    romName(74, y + 1, r.joined ? 20 : 28, r.name, good ? (i == sel ? SELTEXT : WHITE) : RED, i == sel);
    text(300 - (int)size.size() * 6, y + 1, size, good ? GREEN : RED, true);
  };
  // DEL is not named to a pad, which has no such button: the explorer has (none) for it
  auto foot = [&]() {
    box(0, 210, 320, 12, BLACK, BLACK, 0);
    centered(160, 212, tr(!pad && !roms[sel].name.empty() ? S_ROM_HELP : S_BT_HELP), GREY, true);
  };
  auto draw = [&]() {
    for (int i = 0; i < ROM_SLOTS; ++i) roms[i] = romChosen((RomSlot)i);
    clear();
    header(tr(S_H_ROMS), WHITE);
    for (int i = 0; i < ROM_SLOTS; ++i) row(i);
    wrapped(122, tr(S_ROM_NOTE), GREY, 5, 46);
    foot();
    version();
  };
  draw();
  for (;;) {
    bool down = false;
    auto k = keyWhileScrolling(&down);
    if (!down) continue;
    if (followKeys()) foot();
    int was = sel;
    if (k == fabgl::VK_UP)
      sel = (sel + ROM_SLOTS - 1) % ROM_SLOTS;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % ROM_SLOTS;
    else if (k == fabgl::VK_ESCAPE || k == fabgl::VK_r || k == fabgl::VK_R)
      return;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE) {
      chooseRom(sel);
      draw();
    } else if ((k == fabgl::VK_DELETE || k == fabgl::VK_KP_DELETE || k == fabgl::VK_BACKSPACE) &&
               !roms[sel].name.empty()) {
      if (confirm(S_ROM_Q_REMOVE)) romRemove((RomSlot)sel);
      draw();
    }
    if (was != sel) {
      row(was);
      row(sel);
      foot();
    }
  }
}

void Ui::chooseRom(int slot) {
  const int TOP = 46, STEP = 12, ROWS = 13;
  // before the folders and the ROMs: "(none)", when there is one to take away, and the folder above
  enum { REMOVE, UP, ENTRY };
  bool chosen = !romChosen((RomSlot)slot).name.empty();
  std::string folder = romFolder();
  std::vector<SdEntry> list;
  std::vector<char> heads;
  int sel = 0, first = 0, count = 0;
  auto entryOf = [&](int i) -> SdEntry * { return i < (int)heads.size() ? nullptr : &list[i - heads.size()]; };
  auto row = [&](int i) {
    int y = TOP + (i - first) * STEP;
    bool on = i == sel;
    if (on) name.text.clear();
    box(12, y - 2, 296, STEP, on ? DARK : BLACK, on ? SELLINE : BLACK, on ? 1 : 0);
    if (i >= count) return;
    SdEntry const * e = entryOf(i);
    if (!e) {
      text(26, y, heads[i] == REMOVE ? tr(S_ROM_NONE) : "..", on ? SELTEXT : CYAN, true);
      return;
    }
    if (e->dir) triangle(19, y + 4, 1, on ? SELTEXT : CYAN);
    bool good = e->dir || romSizeFits((RomSlot)slot, e->size);
    romName(26, y, 36, e->name, !good ? DIM : on ? SELTEXT : e->dir ? CYAN : WHITE, on);
    if (e->dir) return;
    std::string size = kilobytes(e->size);
    text(300 - (int)size.size() * 6, y, size, good ? GREEN : DIM, true);
  };
  auto rows = [&]() {
    for (int i = first; i < first + ROWS; ++i) row(i);
    if (list.empty()) centered(160, 110, tr(S_ROM_EMPTY), GREY, true);
  };
  auto draw = [&]() {
    clear();
    header(std::string(tr(S_H_ROMS)) + ": " + ROM_SLOT[slot].title, WHITE);
    std::string path = folder == SD_ROOT ? "/" : folder.substr(sizeof(SD_ROOT) - 1);
    text(14, 30, utf8(shorten(latin1(path), 40)), AMBER, true);
    // how many there are; "+" when the folder has more than fit
    std::string n = std::to_string(list.size()) + (list.size() >= ROM_ENTRIES_MAX ? "+" : "");
    text(306 - (int)n.size() * 6, 30, n, GREY, true);
    rows();
    centered(160, 208, tr(S_ROM_PICK_HELP), GREY, true);
    version();
  };
  // reads the folder; from: the name to select in it, the folder just left
  auto open = [&](std::string const & from) {
    list.clear();
    if (!romEntries(folder, list) && folder != SD_ROOT) {
      folder = SD_ROOT;
      romEntries(folder, list);
    }
    heads.clear();
    if (chosen) heads.push_back(REMOVE);
    if (folder != SD_ROOT) heads.push_back(UP);
    count = heads.size() + list.size();
    sel = std::min<int>(heads.size(), std::max(0, count - 1));
    for (int i = heads.size(); i < count; ++i)
      if (entryOf(i)->name == from) sel = i;
    first = std::max(0, std::min(sel - ROWS / 2, count - ROWS));
    draw();
  };
  auto up = [&]() {
    size_t slash = folder.rfind('/');
    std::string name = folder.substr(slash + 1);
    folder.resize(slash);
    open(name);
  };
  open("");
  for (;;) {
    bool down = false;
    auto k = keyWhileScrolling(&down);
    if (!down) continue;
    if (followKeys()) draw();
    if (k == fabgl::VK_ESCAPE) return;
    if (k == fabgl::VK_BACKSPACE && folder != SD_ROOT) {
      up();
      continue;
    }
    if (!count) continue;
    int was = sel;
    if (k == fabgl::VK_UP)
      sel = (sel + count - 1) % count;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % count;
    else if (k == fabgl::VK_PAGEUP || k == fabgl::VK_KP_PAGEUP || k == fabgl::VK_LEFT)
      sel = std::max(0, sel - ROWS);
    else if (k == fabgl::VK_PAGEDOWN || k == fabgl::VK_KP_PAGEDOWN || k == fabgl::VK_RIGHT)
      sel = std::min(count - 1, sel + ROWS);
    else if (k == fabgl::VK_HOME || k == fabgl::VK_KP_HOME)
      sel = 0;
    else if (k == fabgl::VK_END || k == fabgl::VK_KP_END)
      sel = count - 1;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE) {
      SdEntry const * e = entryOf(sel);
      if (!e) {
        if (heads[sel] == UP) {
          up();
          continue;
        }
        if (confirm(S_ROM_Q_REMOVE)) {
          romRemove((RomSlot)slot);
          return;
        }
        draw();
        continue;
      }
      if (e->dir) {
        folder += "/" + e->name;
        open("");
        continue;
      }
      if (!romSizeFits((RomSlot)slot, e->size)) {
        notice(ROM_SLOT[slot].whole ? S_ROM_SIZE_32 : S_ROM_SIZE_16);
        draw();
        continue;
      }
      std::string name = e->name;
      if (!romComplete((RomSlot)slot, e->size)) step(S_ROM_JOIN, name);
      RomResult result = romChoose((RomSlot)slot, folder + "/" + name);
      if (result == ROM_OK) {
        LOG("custom ROM %s: %s/%s", ROM_SLOT[slot].title, folder.c_str(), name.c_str());
        rememberRomFolder(folder);
        return;
      }
      error({ result == ROM_NO_BASIC ? S_ROM_NO_BASIC : S_ERR_SAVE, name });
      do waitKeyOf(ps2->keyboard(), &down, -1);
      while (!down);
      draw();
      continue;
    }
    if (was == sel) continue;
    if (sel < first || sel >= first + ROWS) {
      first = sel < first ? sel : sel - ROWS + 1;
      rows();
    } else {
      row(was);
      row(sel);
    }
  }
}
