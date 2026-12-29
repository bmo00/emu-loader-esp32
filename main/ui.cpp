#include "ui.h"

#include <algorithm>
#include <new>
#include <stdio.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bigstack.h"
#include "board.h"
#include "bt.h"
#include "customrom.h"
#include "demo.h"
#include "expand.h"
#include "fingerprint.h"
#include "input.h"
#include "layout.h"
#include "logger.h"
#include "logos.h"
#include "menu.h"
#include "restart.h"
#include "slotstate.h"
#include "textinput.h"

void Ui::loadImages(std::vector<Emulator> const & list) {
  if (!flags[0].data)  // may be called first without emulators (video mode search)
    for (int i = 0; i < LANG_COUNT; ++i) flags[i] = loadImage(std::string("flag_") + LANG_CODE[i]);
  art.assign(list.size(), {});
  artRead.clear();
  for (size_t i = 0; i < list.size(); ++i) art[i].key = list[i].key;
}

// The logo of an emulator of the list, to be drawn now. Only the ones of the view are kept (four in the
// list, three cards); the others are read again from the card when they come into view.
Image const & Ui::logo(int n) {
  static const size_t KEPT = 4;
  Art & a = art[n];
  if (a.read) return a.image;
  if (artRead.size() == KEPT) {  // the one farthest in the menu goes: it is out of view
    auto far = std::max_element(artRead.begin(), artRead.end(),
                                [n](int one, int other) { return std::abs(one - n) < std::abs(other - n); });
    Art & old = art[*far];
    old.data = std::string();
    old.image = {};
    old.read = false;
    artRead.erase(far);
  }
  artRead.push_back(n);
  a.read = true;
  a.data = readLogo(a.key);
  if (a.data.empty()) {
    a.image = loadImage(a.key);  // the one built in; a logo on the card goes before it
    return a.image;
  }
  a.image.data = (const uint8_t *)a.data.data();
  a.image.size = a.data.size();
  a.image.w = a.image.data[4] | a.image.data[5] << 8;
  a.image.h = a.image.data[6] | a.image.data[7] << 8;
  return a.image;
}

void Ui::opening() {
  clear();
  header();
}

void Ui::message(Str s) {
  clear();
  header();
  centered(160, 110, tr(s), WHITE, true);
  version();
}

// Where the cards and the version box go: the minimal view has no "Select an emulator" nor keys, so
// its cards and its box are taller
Ui::CardsGeometry Ui::cardsGeometry() const {
  if (layout == MENU_MINIMAL) return { 32, 118, 160, 46, 14, 60, 80, 98, 168, 186 };
  return { 69, 82, 157, 36, 6, 44, 54, 66, 161, 177 };
}

// The computers of the selected card, from right to left: where they are comes from the clock, so a
// late call (the card read meanwhile) jumps ahead instead of slowing down
void Ui::scrollModels() {
  if (modelsX < 0 || models.empty()) return;
  static constexpr int PIXELS_PER_SECOND = 40;
  // the carousel: its big card; the cards: inside the selected one
  bool big = layout == MENU_CAROUSEL;
  int width = big ? 240 : 92, x = big ? modelsX : modelsX + 4,
      y = big ? 86 : cardsGeometry().cardY + cardsGeometry().modelsDy;
  // what does not fit in the card scrolls; what fits stays still, centred
  if (big && (int)latin1(models).size() * 6 <= width) {
    strip(x, y, width, std::string((width / 6 - latin1(models).size()) / 2, ' ') + models + std::string(width / 6, ' '),
          0, SELTEXT, DARK);
    return;
  }
  int shift = (int)((esp_timer_get_time() / 1000 - modelsStart) * PIXELS_PER_SECOND / 1000) - width;
  strip(x, y, width, models + " · ", shift, CYAN, DARK);
}

// A name too long for its line: still for a moment, then once round from right to left, and again
void Ui::scrollName() {
  if (name.text.empty()) return;
  static constexpr int PIXELS_PER_SECOND = 40, STILL_MS = 1500;
  std::string s = name.text + "   ·   ";
  int period = latin1(s).size() * (name.small ? 6 : 8), round = STILL_MS + period * 1000 / PIXELS_PER_SECOND;
  int t = (int)((esp_timer_get_time() / 1000 - nameStart) % round);
  strip(name.x, name.y, name.chars * (name.small ? 6 : 8), s, std::max(0, t - STILL_MS) * PIXELS_PER_SECOND / 1000,
        name.color, name.background, name.small);
}

// The same name drawn again (its fingerprint was found, say) goes on from where it was
void Ui::longName(LongName const & n) {
  if (n.text != name.text || n.x != name.x || n.chars != name.chars) nameStart = esp_timer_get_time() / 1000;
  name = n;
  scrollName();
}

fabgl::VirtualKey Ui::keyWhileScrolling(bool * down) {
  static constexpr int STEP_MS = 20;
  for (;;) {
    auto k = waitKeyOf(ps2->keyboard(), down, name.text.empty() ? -1 : STEP_MS);
    if (k != fabgl::VK_NONE) return k;
    scrollName();
  }
}

void Ui::romName(int x, int y, int chars, std::string const & file, RGB888 color, bool selected) {
  std::string s = latin1(file);
  if (selected && (int)s.size() > chars)
    longName({ utf8(s), x, y, chars, true, color, DARK });
  else
    text(x, y, utf8(shorten(s, chars)), color, true);
}

void Ui::scroll() {
  scrollModels();
  scrollName();
}

void Ui::countdown(int seconds) {
  if (subtitle == seconds) return;
  subtitle = seconds;
  // in the bar at the top, at its right
  box(186, 2, 132, 18, theme->bar, theme->bar, 0);
  if (seconds > 0) {
    std::string t = format(tr(S_BOOT_IN), seconds);
    text(314 - (int)latin1(t).size() * 6, 7, t, AMBER, true);
  }
}

// Where the version shown is among them: a thin bar on the right of the version box, the part lit
// in amber; nothing with one version or none
void Ui::positionBar(int at, int count) {
  CardsGeometry g = cardsGeometry();
  const int X = 307, Y = g.boxY + 4, H = g.boxH - 7;
  if (count < 2) {
    box(X, Y, 3, H, BLACK, BLACK, 0);
    return;
  }
  int thumb = std::max(3, H / count);
  int top = Y + (H - thumb) * at / (count - 1);
  box(X, Y, 3, H, DIM, DIM, 0);
  box(X, top, 3, thumb, AMBER, AMBER, 0);
}

// The arrows of the version box: lit (white) for a moment when the version changes
void Ui::versionArrows(int lit) {
  if (layout != MENU_CARDS && layout != MENU_MINIMAL) return;  // the other views have no version box
  CardsGeometry g = cardsGeometry();
  RGB888 base = arrowsShown ? AMBER : BLACK;
  triangle(14, g.boxY + g.boxH / 2 - 6, 2, lit == 2 ? WHITE : base);
  triangle(14, g.boxY + g.boxH / 2 + 6, 3, lit == 3 ? WHITE : base);
}

void Ui::screensaver(bool (*wake)()) {
  int lw, lh;
  std::vector<uint8_t> px = bigLogo(lw, lh);  // in the colours of the theme
  fabgl::Canvas cv(&vga);
  int w = cv.getWidth(), h = cv.getHeight();
  cv.setBrushColor(ink(BLACK));
  cv.clear();
  cv.waitCompletion(false);
  // whole screen coordinates (pixels() adds the origin of the layout)
  int x = (w - lw) / 2, y = (h - lh) / 2, dx = 1, dy = 1;
  ps2->keyboard()->emptyVirtualKeyQueue();
  for (;;) {
    if (!px.empty()) pixels(x - ox, y - oy, lw, lh, px.data(), true);  // without memory for it, only black
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, 40);
    if ((k != fabgl::VK_NONE && down) || wake()) break;
    // one pixel a step; the opaque logo covers its old place but for the line it leaves
    if (x + dx < 0 || x + dx + lw > w) dx = -dx;
    if (y + dy < 0 || y + dy + lh > h) dy = -dy;
    cv.fillRectangle(dx > 0 ? x : x + lw - 1, y, dx > 0 ? x : x + lw - 1, y + lh - 1);
    cv.fillRectangle(x, dy > 0 ? y : y + lh - 1, x + lw - 1, dy > 0 ? y : y + lh - 1);
    cv.waitCompletion(false);
    x += dx;
    y += dy;
  }
  ps2->keyboard()->emptyVirtualKeyQueue();  // the key up, and anything else pressed
}

// The kind of a version in the column of the menu, the same in every language
static const char * const STAGE_SHORT[STAGE_COUNT] = { "Alpha", "Beta", "Pre", "RC", "Release" };

// The marks of the fingerprint, by Check: their icon (1 tick, 2 cross, 3 dots) and colour
static const int CHECK_ICON[] = { 3, 2, 1, 1, 2 };
static RGB888 checkColor(int c) {
  const RGB888 COLOR[] = { GREY, RED, AMBER, GREEN, RED };
  return COLOR[c];
}

static const int NAME_CHARS = 14;  // of a version in the list

// One version in a row of the menu (list and carousel): its name, where it is published and the
// fingerprint mark (with marks), its kind and its date. x0: the left of the row. Without the marks
// (the list) the name takes their place.
Ui::Held Ui::held(Version const & v, std::string const & loaded) const {
  if (v.id == loaded) return LOADED;
  return std::find(flashed.begin(), flashed.end(), v.id) != flashed.end() ? FLASHED : ON_CARD;
}
static const Str HELD_TEXT[] = { S_COUNT, S_FLASHED, S_LOADED };
static RGB888 heldColor(int held) { return held == 2 ? GREEN : CYAN; }

// lit: the arrows are on the versions; otherwise the selected one only has a line around it
void Ui::versionRow(int x0, int y, int w, Version const & v, bool on, Held where, bool marks, bool lit) {
  box(x0, y - 3, w, 15, on && lit ? DARK : PANEL, !on ? PANEL : lit ? SELLINE : DIM, on ? 1 : 0);
  bool selected = on;
  on = on && lit;
  std::string name = latin1(v.shown());
  size_t room = marks ? 10 : NAME_CHARS;
  text(x0 + 6, y, utf8(shorten(name, room)), on ? SELTEXT : where ? heldColor(where) : selected ? WHITE : GREY, true);
  if (!marks) {
    // nothing else: the kind and the date below
  } else if (v.origin > ORIGIN_NONE && v.origin < ORIGIN_COUNT)
    icon(x0 + 70, y + 1, 10 + v.origin, WHITE);
  if (marks && verify) { icon(x0 + 80, y + 1, CHECK_ICON[(int)v.check], checkColor(v.check)); }
  int stage = v.stage >= 0 && v.stage < STAGE_COUNT ? (int)v.stage : (int)STAGE_RELEASE;
  text(x0 + 92, y, STAGE_SHORT[stage], on ? SELTEXT : stage == STAGE_RELEASE ? RGB888(85, 255, 85) : PURE_AMBER, true);
  if (v.date) {
    char date[12];
    snprintf(date, sizeof(date), "%02u/%02u/%02u", (unsigned)(v.date % 100), (unsigned)(v.date / 100 % 100),
             (unsigned)(v.date / 10000 % 100));
    text(x0 + 142, y, date, on ? SELTEXT : GREY, true);
  }
}

// The line under the versions of the list, each part always in the same place: on the left where the
// version is among them; against the right edge, what keeps it from starting, if something does
void Ui::versionLine(int x0, int y, int chars, Emulator const & e, Version const & v, int at, int count) {
  char pos[40];
  if (count < (int)e.versions.size())
    snprintf(pos, sizeof(pos), "%d/%d (%d)", at + 1, count, (int)e.versions.size());
  else
    snprintf(pos, sizeof(pos), "%d/%d", at + 1, count);
  static const Str PROBLEM_TEXT[] = { S_COUNT, S_OLD_LAYOUT, S_NEEDS_PSRAM, S_NO_ZX_KEYBOARD };
  Problem p = problem(v);
  std::string why = p == PROBLEM_NONE ? "" : tr(PROBLEM_TEXT[p]);
  int width = textChars(why);
  line(x0, y, chars - width, pos, filter == FILTER_ALL ? GREY : AMBER, true);
  if (width) line(x0 + (chars - width) * 6, y, width, why, p == PROBLEM_KEYBOARD ? AMBER : RED, true);
}

// Under the versions: where the selected one is among them, its whole name, and what keeps it from
// starting (or that it is an update file, or loaded)
void Ui::versionDetail(int x, int y, int chars, Emulator const & e, Version const & v, int at, int count,
                       std::string const & loaded) {
  char pos[40];
  if (count < (int)e.versions.size())
    snprintf(pos, sizeof(pos), "%d/%d (%d)", at + 1, count, (int)e.versions.size());
  else
    snprintf(pos, sizeof(pos), "%d/%d", at + 1, count);
  std::string before = std::string(pos) + "  ", d;
  static const Str PROBLEM_TEXT[] = { S_COUNT, S_OLD_LAYOUT, S_NEEDS_PSRAM, S_NO_ZX_KEYBOARD };
  Problem p = problem(v);
  if (p != PROBLEM_NONE)
    d += std::string(" · ") + tr(PROBLEM_TEXT[p]);
  else if (v.app())
    d += " (upg)";
  if (Held where = held(v, loaded)) d += std::string(" · ") + tr(HELD_TEXT[where]);
  int left = before.size(), right = latin1(d).size(), room = chars - left - right;
  if ((int)latin1(v.shown()).size() <= room) {
    name.text.clear();
    line(x, y, chars, before + v.shown() + d, WHITE, true);
    // over its first letters, centred as line() does
    if (filter != FILTER_ALL)
      text(x + (chars - left - right - (int)latin1(v.shown()).size()) / 2 * 6, y, pos, AMBER, true);
    return;
  }
  line(x, y, left, before, filter == FILTER_ALL ? WHITE : AMBER, true);
  line(x + (chars - right) * 6, y, right, d, WHITE, true);
  longName({ v.shown(), x + left * 6, y, room, true, WHITE, BLACK });
}

void Ui::menu(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel, std::string const & loaded,
              int seconds, bool full) {
  if (full) {
    clear();
    header();
    subtitle = -1;  // the countdown, in the bar at the top
    // a filter in use shows in the count of the versions, "1/3 (16)", in amber
    if (layout != MENU_MINIMAL) keysRow(menuKeys(lang, membrane, pad ? padKind : PADKIND_NONE));
    foot();
    for (auto & k : cardKey) k = -1;
    tableKey = -1;
    for (auto & r : rowKey) r = -1;
    cardsFrame = true;
  }
  if (list.empty()) {
    // no images on the card: what to do, where the cards go
    models.clear();
    modelsX = -1;
    name.text.clear();
    if (full) {
      centered(160, 92, tr(S_NO_BIN), AMBER);
      keysOn = PADSCREEN_MENU;  // "W for WiFi": the button of the menu (MODE, SELECT)
      centered(160, 112, tr(S_NO_BIN_HINT), GREY, true);
      keysOn = PADSCREEN_OTHER;
    }
    countdown(seconds);
    return;
  }
  if (layout == MENU_CAROUSEL)
    menuCarousel(list, ver, sel, loaded);
  else if (layout == MENU_CARDS || layout == MENU_MINIMAL)
    menuCards(list, ver, sel, loaded);
  else
    menuList(list, ver, sel, loaded);
  countdown(seconds);
}

// The cards: three emulators side by side (more scroll), and the version in a box under them
void Ui::menuCards(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel,
                   std::string const & loaded) {
  CardsGeometry g = cardsGeometry();
  if (cardsFrame) {
    cardsFrame = false;
    if (layout != MENU_MINIMAL) centered(160, 41, tr(S_SELECT), GREY);
    box(4, g.boxY, 312, g.boxH, BLACK, AMBER);
  }
  // three cards, scrolling if there are more emulators; only the ones that changed are drawn
  int count = list.size();
  int first = std::max(0, std::min(sel - 1, count - 3));
  int shown = std::min(count, 3);
  int x0 = (320 - (shown * 100 + (shown - 1) * 4)) / 2;
  for (int i = 0; i < shown; ++i) {
    int n = first + i, x = x0 + i * 104;
    bool on = n == sel;
    Emulator const & e = list[n];
    int nv = visibleVersions(e, filter, loaded, pinned).size();  // what the filter lets through
    int key = ((n * 2 + on) * FILTER_COUNT + filter) * 1000 + nv;
    if (cardKey[i] == key) continue;
    cardKey[i] = key;
    box(x, g.cardY, 100, g.cardH, on ? DARK : BLACK, on ? SELLINE : DIM, on ? 3 : 1);
    if (logo(n).data)
      image(x + (100 - logo(n).w) / 2, g.cardY + g.artDy + (32 - logo(n).h) / 2, logo(n));
    else
      centered(x + 50, g.cardY + g.artDy + 10, e.title.substr(0, 11), WHITE);
    // the minimal view: the system in the big font when it fits
    bool small = layout != MENU_MINIMAL || latin1(e.system).size() > 11;
    centered(x + 50, g.cardY + g.systemDy + (small ? 1 : 0), e.system, on ? WHITE : GREY, small);
    centered(x + 50, g.cardY + g.countDy, format(tr(nv == 1 ? S_VERSIONS_ONE : S_VERSIONS_MANY), nv), on ? CYAN : GREY,
             true);
    if (on) {
      models = e.models;
      modelsX = x;
      modelsStart = esp_timer_get_time() / 1000;
      scrollModels();
    }
  }
  triangle(1, g.cardY + g.cardH / 2, 0, first > 0 ? WHITE : BLACK);
  triangle(318, g.cardY + g.cardH / 2, 1, first + shown < count ? WHITE : BLACK);

  // version box: its lines are written over the old ones
  Emulator const & e = list[sel];
  Version const & v = e.versions[ver[sel]];
  std::vector<int> visible = visibleVersions(e, filter, loaded, pinned);
  arrowsShown = visible.size() > 1;
  versionArrows(-1);
  const char * kindName = tr((Str)(S_STAGE_ALPHA + STAGE_RELEASE + FILTER_RELEASE - filter));
  if (visible.empty()) {  // nothing of this kind for this emulator
    // two centred lines: what there is not, and the key of the filter, "(F: filter)"
    std::string s = format(tr(S_NO_VERSIONS), kindName);
    size_t cut = s.rfind(" (");
    std::string what = s.substr(0, cut), how = cut == std::string::npos ? "" : s.substr(cut + 1);
    bool fits = (int)latin1(what).size() <= 34;
    name.text.clear();
    line(fits ? 24 : 22, g.line1, fits ? 34 : 47, what, AMBER, !fits);
    line(22, g.line2, 47, how, GREY, true);
    positionBar(0, 0);
    return;
  }
  // first line, centred: where the image is published (fingerprint database), then the version and
  // when it was published, "1.4.15 (01-03-2026)"
  // second line: the position on the left, always in the same place; centred on the same axis as the
  // first line, its kind ("Release"), a problem or (upg), loaded, and the fingerprint mark
  const int CX = 160;  // the axis of both lines
  std::string title = v.shown();
  if (v.date) {
    char date[16];
    snprintf(date, sizeof(date), " (%02u-%02u-%04u)", (unsigned)(v.date % 100), (unsigned)(v.date / 100 % 100),
             (unsigned)(v.date / 10000));
    title += date;
  }
  bool origin = v.origin > ORIGIN_NONE && v.origin < ORIGIN_COUNT;
  {
    // big font (8 px), x 24-296: the icon takes two cells (8 px and a gap)
    const int L0 = 24, CELLS = 34;
    int room = CELLS - (origin ? 2 : 0);
    std::string shown = utf8(latin1(title).substr(0, room));  // cut by letters, not bytes
    int cells = latin1(shown).size() + (origin ? 2 : 0);
    int x = std::max(L0, CX - cells * 4);
    int lead = (x - L0) / 8;
    x = L0 + lead * 8;
    line(L0, g.line1, lead, "", WHITE, false);
    if (origin) {
      line(x, g.line1, 2, "", WHITE, false);
      icon(x, g.line1 + 3, 10 + v.origin, WHITE);
      x += 16;
    }
    int n = latin1(shown).size();
    line(x, g.line1, n, shown, WHITE, false);
    if (n < (int)latin1(title).size())
      longName({ title, x, g.line1, n, false, WHITE, BLACK });
    else
      name.text.clear();
    x += n * 8;
    if (x < L0 + CELLS * 8) line(x, g.line1, (L0 + CELLS * 8 - x) / 8, "", WHITE, false);
  }
  char pos[40];
  int at = std::find(visible.begin(), visible.end(), ver[sel]) - visible.begin();
  positionBar(at, visible.size());
  if (visible.size() < e.versions.size())
    snprintf(pos, sizeof(pos), "%d/%d (%d)", at + 1, (int)visible.size(), (int)e.versions.size());
  else
    snprintf(pos, sizeof(pos), "%d/%d", at + 1, (int)visible.size());
  // icon: 0 none, 1 tick, 2 cross, 3 dots (fingerprint: verified, known, unknown or wrong, pending)
  struct Piece {
    std::string text;
    RGB888 color;
    int icon;
  };
  std::vector<Piece> pieces;
  std::string kind = tr((Str)(S_STAGE_ALPHA + v.stage));
  if (!kind.empty() && kind[0] >= 'a' && kind[0] <= 'z') kind[0] -= 'a' - 'A';
  pieces.push_back({ kind, WHITE, 0 });
  Problem p = problem(v);
  static const Str PROBLEM_TEXT[] = { S_COUNT, S_OLD_LAYOUT, S_NEEDS_PSRAM, S_NO_ZX_KEYBOARD };
  if (p != PROBLEM_NONE) pieces.push_back({ tr(PROBLEM_TEXT[p]), p == PROBLEM_KEYBOARD ? AMBER : RED, 0 });
  // an update file (.upg): its version is the one of its fingerprint
  else if (v.app())
    pieces.push_back({ "(upg)", CYAN, 0 });
  if (Held where = held(v, loaded)) pieces.push_back({ tr(HELD_TEXT[where]), heldColor(where), 0 });
  if (verify) {
    static const int ICON[] = { 3, 2, 1, 1, 2 };  // by Check
    const RGB888 ICON_COLOR[] = { GREY, RED, AMBER, GREEN, RED };
    pieces.push_back({ "  ", ICON_COLOR[(int)v.check], ICON[(int)v.check] });
  }
  // small font (6 px), inside the box and right of the arrows (x 10-18), which it would cover
  const int X0 = 22, CHARS = 47, END = X0 + CHARS * 6;
  int posChars = latin1(pos).size();
  line(X0, g.line2, posChars, pos, filter == FILTER_ALL ? GREY : AMBER, true);
  int x = X0 + posChars * 6;
  // the centred part: " - " between texts (18 px), one space before the mark
  auto gap = [&](size_t i) { return i == 0 ? 0 : pieces[i].icon ? 6 : 18; };
  int width = 0;
  for (size_t i = 0; i < pieces.size(); ++i) width += latin1(pieces[i].text).size() * 6 + gap(i);
  int start = std::max(x + 12, CX - width / 2);
  start = X0 + (start - X0 + 5) / 6 * 6;  // on the grid of the cells
  line(x, g.line2, (start - x) / 6, "", GREY, true);
  x = start;
  // the mark goes last and always whole: a line too long loses text, not the mark
  int markWidth = 0;
  for (auto const & piece : pieces)
    if (piece.icon) markWidth += (2 + 3) * 6;
  for (size_t i = 0; i < pieces.size(); ++i) {
    bool mark = pieces[i].icon != 0;
    int end = mark ? END : END - markWidth;
    if (i) {
      if (x + gap(i) > end) continue;
      line(x, g.line2, gap(i) / 6, mark ? " " : " - ", GREY, true);
      x += gap(i);
    }
    int n = std::min<int>(latin1(pieces[i].text).size(), (end - x) / 6);
    if (n <= 0) continue;
    line(x, g.line2, n, pieces[i].text, pieces[i].color, true);
    if (mark) icon(x + 2, g.line2 + 1, pieces[i].icon, pieces[i].color);
    x += n * 6;
  }
  if (x < END) line(x, g.line2, (END - x) / 6, "", GREY, true);
}

// A thin bar, h high: where the item `at` is among `count`, of which `shown` are on the screen
void Ui::scrollBar(int x, int y, int h, int shown, int at, int count) {
  int thumb = std::min(h, std::max(4, h * shown / count));
  int top = y + (h - thumb) * at / (count - 1);
  if (top > y) box(x, y, 2, top - y, DIM, DIM, 0);
  box(x, top, 2, thumb, CYAN, CYAN, 0);
  if (top + thumb < y + h) box(x, top + thumb, 2, y + h - top - thumb, DIM, DIM, 0);
}

// The list: the emulators in a column on the left, the versions of the selected one in a table
void Ui::menuList(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel,
                  std::string const & loaded) {
  int count = list.size();
  int first = std::max(0, std::min(sel - 1, count - 3));
  int shown = std::min(count, 3);
  // three cards of 51 rows, as high as the table beside them (y 28 to 185)
  for (int i = 0; i < shown; ++i) {
    int n = first + i, y = 28 + i * 53;
    bool on = n == sel;
    Emulator const & e = list[n];
    int nv = visibleVersions(e, filter, loaded, pinned).size();  // what the filter lets through
    bool lit = on && !onVersions;
    int key = ((n * 3 + on + lit) * FILTER_COUNT + filter) * 1000 + nv;
    if (cardKey[i] == key) continue;
    cardKey[i] = key;
    box(2, y, 104, 51, lit ? DARK : PANEL, on ? SELLINE : DIM, lit ? 2 : 1);
    box(6, y + 3, 96, 33, INK, INK, 0);
    if (logo(n).data)
      image(6 + (96 - logo(n).w) / 2, y + 3 + (33 - logo(n).h) / 2, logo(n));
    else
      centered(54, y + 13, e.title.substr(0, 11), PURE_WHITE);
    std::string sys = latin1(e.system);
    std::string num = std::to_string(nv);
    if (sys.size() + num.size() > 15) sys = sys.substr(0, 14 - num.size());
    text(8, y + 38, utf8(sys), lit ? SELTEXT : on ? WHITE : GREY, true);
    text(100 - (int)num.size() * 6, y + 38, num, lit ? SELTEXT : CYAN, true);
  }
  // more than fit: where the selected one is among them, as in the versions
  if (count > 3) scrollBar(108, 28, 157, 3, sel, count);
  models.clear();
  modelsX = -1;

  // the table of versions, eight rows, the selected one in view. Its frame and headings only when
  // the emulator or the filter change; each row only when what it shows changes (no blinking)
  Emulator const & e = list[sel];
  std::vector<int> visible = visibleVersions(e, filter, loaded, pinned);
  const int ROWS = LIST_ROWS;
  int tkey = (sel * FILTER_COUNT + filter) * 1000 + (int)visible.size();
  if (tableKey != tkey) {
    tableKey = tkey;
    for (auto & r : rowKey) r = -1;
    box(112, 28, 204, 157, PANEL, DIM);
    text(118, 32, tr(S_COL_VERSION), CYAN, true);
    text(204, 32, tr(S_COL_TYPE), CYAN, true);
    text(254, 32, tr(S_COL_DATE), CYAN, true);
    box(116, 43, 196, 1, DIM, DIM, 0);
  }
  if (visible.empty()) {
    // what there is not, inside the table, cut between words; the key of the filter under it
    const char * kindName = tr((Str)(S_STAGE_ALPHA + STAGE_RELEASE + FILTER_RELEASE - filter));
    std::string msg = latin1(format(tr(S_NO_VERSIONS), kindName));
    size_t cut = msg.rfind(" (");
    std::string all = msg.substr(0, cut), how = cut == std::string::npos ? "" : msg.substr(cut + 1);
    int y = 84;
    while (!all.empty() && y < 140) {
      size_t n = all.size() <= 31 ? all.size() : all.rfind(' ', 31);
      if (n == std::string::npos || n == 0) n = std::min<size_t>(31, all.size());
      std::string l = all.substr(0, n);
      text(214 - (int)l.size() * 3, y, utf8(l), AMBER, true);
      all = all.substr(n);
      while (!all.empty() && all[0] == ' ') all.erase(0, 1);
      y += 12;
    }
    text(214 - (int)how.size() * 3, y + 4, utf8(how), GREY, true);
    name.text.clear();
    line(112, 188, 34, "", GREY, true);
    return;
  }
  int at = std::find(visible.begin(), visible.end(), ver[sel]) - visible.begin();
  int top = std::max(0, std::min(at - ROWS / 2, (int)visible.size() - ROWS));
  for (int r = 0; r < ROWS && top + r < (int)visible.size(); ++r) {
    Version const & v = e.versions[visible[top + r]];
    bool on = top + r == at;
    Held where = held(v, loaded);
    int key = ((visible[top + r] * 3 + on + (on && onVersions)) * 3 + where) * 8 + (int)v.check;
    if (rowKey[r] == key) continue;
    rowKey[r] = key;
    versionRow(114, 50 + r * 16, 192, v, on, where, false, onVersions);
  }
  // where the version is among them: a thin bar on the right
  if (visible.size() > 1) scrollBar(310, 47, 133, ROWS, at, visible.size());
  // a name too long for its row scrolls in it
  Version const & v = e.versions[ver[sel]];
  if (textChars(v.shown()) > NAME_CHARS) {
    Held where = held(v, loaded);
    longName({ v.shown(), 120, 50 + (at - top) * 16, NAME_CHARS, true,
               onVersions ? SELTEXT
               : where    ? heldColor(where)
                          : WHITE,
               onVersions ? DARK : PANEL });
  } else
    name.text.clear();
  versionLine(112, 188, 34, e, v, at, visible.size());
}

// The carousel: one big card, the ones next to it at the edges, and three versions under it
void Ui::menuCarousel(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel,
                      std::string const & loaded) {
  int count = list.size();
  Emulator const & e = list[sel];
  std::vector<int> visible = visibleVersions(e, filter, loaded, pinned);
  int key = (sel * FILTER_COUNT + filter) * 1000 + (int)visible.size();
  if (cardKey[0] != key) {
    cardKey[0] = key;
    for (auto & r : rowKey) r = -1;  // the card reaches the top of the rows
    box(0, 28, 320, 102, BLACK, BLACK, 0);
    if (sel > 0) box(-1, 36, 22, 76, PANEL, DIM);
    if (sel + 1 < count) box(299, 36, 22, 76, PANEL, DIM);
    triangle(28, 74, 0, sel > 0 ? CYAN : BLACK);
    triangle(291, 74, 1, sel + 1 < count ? CYAN : BLACK);
    box(36, 28, 248, 92, DARK, SELLINE, 2);
    box(110, 33, 100, 31, INK, INK, 0);
    if (logo(sel).data)
      image(110 + (100 - logo(sel).w) / 2, 33 + (31 - logo(sel).h) / 2, logo(sel));
    else
      centered(160, 42, e.title.substr(0, 12), PURE_WHITE);
    centered(160, 67, e.system, SELTEXT);
    centered(160, 104, format(tr(visible.size() == 1 ? S_VERSIONS_ONE : S_VERSIONS_MANY), visible.size()), SELTEXT,
             true);
    // one dot per emulator, the selected one lit
    int dx = std::min(8, 240 / std::max(1, count));
    int x = 160 - count * dx / 2;
    for (int i = 0; i < count; ++i)
      box(x + i * dx + 1, 123, dx - 3, 3, i == sel ? CYAN : DIM, i == sel ? CYAN : DIM, 0);
    models = e.models;
    modelsX = 40;
    modelsStart = esp_timer_get_time() / 1000;
    scrollModels();
  }
  // the three versions: each row only when it changes, an empty one cleared (no blinking); all of it
  // again after the card above, which reaches its top
  const int EMPTY = -2, NOTHING = -3;
  if (visible.empty()) {
    name.text.clear();
    if (rowKey[0] != NOTHING) {
      for (auto & r : rowKey) r = NOTHING;
      box(28, 128, 264, 58, BLACK, BLACK, 0);
      const char * kindName = tr((Str)(S_STAGE_ALPHA + STAGE_RELEASE + FILTER_RELEASE - filter));
      centered(160, 148, format(tr(S_NO_VERSIONS), kindName), AMBER, true);
    }
    return;
  }
  if (rowKey[0] == NOTHING) {
    box(28, 128, 264, 58, BLACK, BLACK, 0);
    for (auto & r : rowKey) r = -1;
  }
  int at = std::find(visible.begin(), visible.end(), ver[sel]) - visible.begin();
  for (int r = -1; r <= 1; ++r) {
    int i = at + r, y = 147 + r * 15;
    if (i < 0 || i >= (int)visible.size()) {
      if (rowKey[r + 1] != EMPTY) box(64, y - 3, 192, 15, BLACK, BLACK, 0);
      rowKey[r + 1] = EMPTY;
      continue;
    }
    Version const & v = e.versions[visible[i]];
    Held where = held(v, loaded);
    int key = ((visible[i] * 2 + (r == 0)) * 3 + where) * 8 + (int)v.check;
    if (rowKey[r + 1] == key) continue;
    rowKey[r + 1] = key;
    versionRow(64, y, 192, v, r == 0, where);
  }
  versionDetail(28, 176, 44, e, e.versions[ver[sel]], at, visible.size(), loaded);
}

// 8x8 marks for the fingerprint: 1 tick, 2 cross, 3 dots
void Ui::icon(int x, int y, int kind, RGB888 color) {
  if (kind > 10) {
    // origin, 8x8, in layers of one colour: GitHub (a git branch), Patreon (its P), the web (the icon of
    // the site: a monitor with an R), private (an envelope)
    const struct {
      int origin;
      RGB888 color;
      uint8_t rows[8];
    } LAYERS[] = {
      { ORIGIN_GITHUB, WHITE, { 0xC3, 0xC3, 0x42, 0x44, 0x48, 0x70, 0xC0, 0xC0 } },
      { ORIGIN_PATREON, RGB888(255, 85, 85), { 0x9C, 0xBE, 0xBE, 0xBE, 0x9C, 0x80, 0x80, 0x80 } },
      { ORIGIN_WEB, INK, { 0x00, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x00, 0x00 } },
      { ORIGIN_WEB, RGB888(0, 255, 255), { 0x7E, 0x81, 0x81, 0x81, 0x81, 0x81, 0x7E, 0x00 } },
      { ORIGIN_WEB, RGB888(0, 85, 255), { 0x00, 0x38, 0x24, 0x38, 0x28, 0x24, 0x00, 0x00 } },
      { ORIGIN_WEB, RGB888(0, 170, 170), { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3C } },
      { ORIGIN_PRIVATE, RGB888(170, 255, 85), { 0x00, 0xFF, 0xC3, 0xA5, 0x99, 0x81, 0xFF, 0x00 } },
    };
    for (auto const & layer : LAYERS)
      if (layer.origin == kind - 10)
        for (int r = 0; r < 8; ++r)
          for (int c = 0; c < 8; ++c)
            if (layer.rows[r] >> (7 - c) & 1) box(x + c, y + r, 1, 1, layer.color, layer.color, 0);
    return;
  }
  if (kind == 1) {
    static const int TICK[][2] = { { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 5 }, { 4, 4 }, { 5, 3 }, { 6, 2 }, { 7, 1 } };
    for (auto const & p : TICK) box(x + p[0], y + p[1], 1, 2, color, color, 0);
  } else if (kind == 2) {
    for (int i = 0; i < 7; ++i) {
      box(x + i, y + i, 2, 1, color, color, 0);
      box(x + 6 - i, y + i, 2, 1, color, color, 0);
    }
  } else
    for (int i = 0; i < 3; ++i) box(x + i * 3, y + 6, 1, 1, color, color, 0);
}

void Ui::scanScreen(int seconds) {
  clear();
  // a frame on the edge of the drawing area shows whether the picture is complete
  box(0, 0, 320, 240, BLACK, WHITE, 2);
  header();
  centered(160, 62, tr(S_SCAN_TITLE), GREY, true);
  centered(160, 100, VIDEO_INFO[mode].name, CYAN);
  centered(160, 120, VIDEO_INFO[mode].keys, GREY, true);
  fitted(150, tr(S_SCAN_PRESS), YELLOW);
  box(40, 186, 240, 12, BLACK, BLACK, 0);
  centered(160, 186, format(tr(S_SCAN_NEXT), seconds), GREY, true);
  version();
}

void Ui::credits() {
  // only allocated while it runs: the menu needs the memory for the screen
  Demo * demo = new (std::nothrow) Demo;
  printf("loader: demo needs %u bytes, %s (largest free block %u)\n", (unsigned)sizeof(Demo),
         demo ? "ok" : "not enough memory", (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  if (!demo) return;
  demo->begin(fabgl::FONT_8x13.data, lang);
  uint8_t lut[64];
  for (int i = 0; i < 64; ++i) {
    RGB888 c = ink(RGB888((i & 3) * 85, (i >> 2 & 3) * 85, (i >> 4 & 3) * 85));
    lut[i] = vga.createRawPixel(RGB222(c.R >> 6, c.G >> 6, c.B >> 6));
  }
  clear();
  ps2->keyboard()->emptyVirtualKeyQueue();
  int lw, lh;
  std::vector<uint8_t> logoPx = bigLogo(lw, lh);  // the name of the loader, in the colours of the theme
  if (logoPx.empty()) {
    delete demo;
    return;
  }
  const uint8_t * logoPixels = logoPx.data();
  int lx = ox + (320 - lw) / 2;
  int64_t start = esp_timer_get_time();
  for (;;) {
    demo->frame((esp_timer_get_time() - start) / 1000);
    // straight into the frame buffer: chunky pixels doubled, the name of the loader on top at full resolution
    for (int y = 0; y < 240; ++y) {
      uint8_t * row = lineAt(y);
      if (!row) break;
      const uint8_t * src = demo->px + (y >> 1) * Demo::W;
      for (int x = 0; x < 320; ++x) row[(ox + x) ^ 2] = lut[src[x >> 1]];
      if (y >= 6 && y < 6 + lh) {
        const uint8_t * l = logoPixels + (y - 6) * lw;
        for (int x = 0; x < lw; ++x)
          if (l[x] >> 6) row[(lx + x) ^ 2] = lut[l[x] & 63];
      }
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, 0);
    if (k != fabgl::VK_NONE && down) break;
    vTaskDelay(1);  // lets the idle task run
  }
  delete demo;
  clear();
}

// Help (F1): the sections as marks in a narrow column on the left, the one in use on the right with
// all the width it needs; arrows go through them, any other key goes back
void Ui::help() {
  enum { KEYS, PADS, ICONS, VERSIONS, SECTIONS };
  static const Str TITLE[SECTIONS] = { S_HS_KEYS, S_HS_PADS, S_HS_ICONS, S_HS_VERSIONS };
  int sel = pad ? PADS : KEYS;
  const int RX = 40, TOP = 28;
  // the mark of each section, in a box of 30 x 26
  auto mark = [&](int i, int x, int y) {
    if (i == KEYS)
      keyboardMark(x + 9, y + 9, membrane ? KB_MEMBRANE : KB_PS2);
    else if (i == PADS)
      megaDriveMark(x + 10, y + 10);
    else if (i == ICONS) {
      mouseMark(x + 6, y + 8, false);
      padMark(x + 17, y + 8);
    } else {
      icon(x + 5, y + 9, 11, WHITE);  // GitHub
      icon(x + 16, y + 9, 1, GREEN);  // verified
    }
  };
  auto keysSection = [&]() {
    // the keys, and on the membrane of the ZX Spectrum (zxkeyboard.cpp): the arrows and DELETE with CAPS SHIFT
    // (CS); the ones it does not have, a dash. What is only in the options is not here
    static const struct {
      const char *key, *zx;
      Str what;
    } ROW[] = { { "", "CS+5 CS+8", S_H_EMULATOR },
                { "", "CS+6 CS+7", S_H_VERSION },
                { "PgUp PgDn", "-", S_H_JUMP },
                { "Home End", "-", S_H_ENDS },
                { "ENTER", "ENTER", S_H_BOOT },
                { "1-9", "1-9", S_H_NUMBER },
                { "1-4+Q/W/E", "1-4+Q/W/E", S_H_BOOT_KEYS },
                { "O", "O", S_H_OPTIONS },
                { "W", "W", S_H_WIFI },
                { "V", "V", S_H_VIDEO },
                { "F", "F", S_H_FILTER },
                { "B", "B", S_H_BLUETOOTH },
                { "R", "R", S_H_ROMS },
                { "S", "S", S_H_SLOTS },
                { "I", "I", S_H_INFO },
                { "X", "X", S_H_STATS },
                { "C", "C", S_H_CREDITS },
                { "DEL", "CS+0", S_H_RESET },
                { "PrtScr", "-", S_H_CAPTURE },
                { "Ctrl+Alt+Del", "-", S_H_RESTART } };
    int i = 0;
    for (auto const & r : ROW) {
      if (r.what == S_H_SLOTS && !hasSlots() && !canExpand()) continue;  // a board of 4 MB
      int y = TOP - 1 + i * 9;
      if (membrane)
        text(RX, y, r.zx, r.zx[0] == '-' ? GREY : CYAN, true);
      else if (i < 2) {
        triangle(RX + 4, y + 5, i == 0 ? 0 : 2, CYAN);
        triangle(RX + 16, y + 5, i == 0 ? 1 : 3, CYAN);
      } else
        text(RX, y, r.key, CYAN, true);
      std::string what = tr(layout == MENU_LIST && i < 4 ? (Str)(S_HL_COLUMN + i) : r.what);
      if (r.what == S_H_ROMS) what += " (ESPectrum)";
      text(RX + 78, y, what, i % 2 ? GREY : WHITE, true);
      ++i;
    }
  };
  auto padsSection = [&]() {
    // what each button does, for each kind of pad: a Mega Drive pad and an Atari joystick on a DB9
    // adapter, a Bluetooth pad
    // (the one in use, by its brand)
    const PadKind KIND[3] = { PADKIND_DB9, PADKIND_ATARI, pad && bluetoothKind(padKind) ? padKind : PADKIND_BLUETOOTH };
    const int COL[3] = { 186, 230, 274 };
    megaDriveMark(COL[0] + 8, TOP + 3);
    padMark(COL[1] + 10, TOP + 1);
    btPadMark(COL[2] + 8, TOP + 3);
    box(RX, TOP + 13, 316 - RX, 1, DIM, DIM, 0);
    static const struct {
      Str label;
      PadKey key;
      PadScreen screen;
    } ROW[] = { { S_H_EMULATOR, PADKEY_LEFT, PADSCREEN_MENU },       { S_H_VERSION, PADKEY_UP, PADSCREEN_MENU },
                { S_H_BOOT, PADKEY_ENTER, PADSCREEN_MENU },          { S_H_VIDEO, PADKEY_VIDEO, PADSCREEN_MENU },
                { S_H_OPTIONS, PADKEY_OPTIONS, PADSCREEN_MENU },     { S_H_WIFI, PADKEY_WIFI, PADSCREEN_MENU },
                { S_H_BLUETOOTH, PADKEY_BLUETOOTH, PADSCREEN_MENU }, { S_H_FILTER, PADKEY_FILTER, PADSCREEN_MENU },
                { S_H_CAPTURE, PADKEY_SCREENSHOT, PADSCREEN_MENU },  { S_HP_ACCEPT, PADKEY_ENTER, PADSCREEN_OTHER },
                { S_HP_BACK, PADKEY_ESCAPE, PADSCREEN_OTHER } };
    int y = TOP + 18;
    for (auto const & r : ROW) {
      bool list = layout == MENU_LIST && (r.key == PADKEY_LEFT || r.key == PADKEY_UP);
      std::string label = latin1(tr(!list ? r.label : r.key == PADKEY_UP ? S_HL_MOVE : S_HL_COLUMN));
      if (label.size() > 23) label = label.substr(0, 22) + "~";
      text(RX, y, utf8(label), WHITE, true);
      for (int k = 0; k < 3; ++k) {
        std::string name;
        bool none = false;
        if (r.key == PADKEY_LEFT)
          name = PAD_ARROW_LEFT PAD_ARROW_RIGHT;
        else if (r.key == PADKEY_UP)
          name = PAD_ARROW_UP PAD_ARROW_DOWN;
        else {
          const char * b = padButtonFor(r.key, KIND[k], r.screen);
          none = !b;
          name = b ? b : "-";
        }
        text(COL[k] + 20 - (int)name.size() * 3, y, name, none ? DIM : AMBER, true);
      }
      y += 15;
    }
  };
  auto iconsSection = [&]() {
    int y = TOP + 2;
    auto row = [&](Str what) {
      text(RX + 30, y + 1, tr(what), WHITE, true);
      y += 16;
    };
    keyboardMark(RX + 6, y + 2, KB_PS2), row(S_HI_PS2);
    keyboardMark(RX + 6, y + 2, KB_MEMBRANE), row(S_HI_MEMBRANE);
    keyboardMark(RX + 6, y + 2, KB_BLUETOOTH), row(S_HI_BTKEYB);
    mouseMark(RX + 8, y, false), row(S_HI_MOUSE);
    mouseMark(RX + 8, y, true), row(S_HI_BTMOUSE);
    padMark(RX + 8, y), row(S_HI_ATARI);
    megaDriveMark(RX + 6, y + 1), row(S_HI_MEGADRIVE);
    btPadMark(RX + 6, y + 1), row(S_HI_BTPAD);
    bluetoothMark(RX + 8, y, GREY), row(S_HI_BT);
    bluetoothMark(RX + 4, y, CYAN), text(RX + 13, y, "2", CYAN, true), row(S_HI_BTCONN);
    batteryMark(RX + 6, y + 2, 60), row(S_HI_BATTERY);
  };
  auto versionsSection = [&]() {
    int y = TOP + 2;
    auto row = [&](Str what) {
      text(RX + 30, y, tr(what), WHITE, true);
      y += 16;
    };
    for (int o = 0; o < 4; ++o) icon(RX + 8, y + 1, 11 + o, WHITE), row((Str)(S_HV_GITHUB + o));
    icon(RX + 8, y + 1, 1, GREEN), row(S_HV_OFFICIAL);
    icon(RX + 8, y + 1, 1, AMBER), row(S_HV_KNOWN);
    icon(RX + 8, y + 1, 2, RED), row(S_HV_UNKNOWN);
    icon(RX + 8, y + 1, 3, GREY), row(S_HV_PENDING);
    text(RX, y, "1.5", GREEN, true), row(S_HV_LOADED);
    text(RX + 30, y, "Release", RGB888(85, 255, 85), true);
    text(RX + 78, y, "RC Pre Beta Alpha", PURE_AMBER, true);
    y += 12;
    text(RX + 30, y, tr(S_HV_KINDS), WHITE, true);
  };
  bool full = true;
  for (;;) {
    if (full) {
      clear();
      header(tr(TITLE[sel]), WHITE);
      box(36, 26, 1, 184, DIM, DIM, 0);
      for (int i = 0; i < SECTIONS; ++i) {
        int y = TOP + i * 30;
        box(4, y, 29, 26, i == sel ? DARK : PANEL, i == sel ? SELLINE : DIM, 1);
        mark(i, 4, y);
      }
      if (sel == KEYS)
        keysSection();
      else if (sel == PADS)
        padsSection();
      else if (sel == ICONS)
        iconsSection();
      else
        versionsSection();
      band(214, 26, theme->bar);
      band(214, 1, theme->barLine);
      text(4, 222, tr(S_HELP_NAV), GREY, true);
      version();
      full = false;
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) full = true;
    if (k == fabgl::VK_UP || k == fabgl::VK_LEFT) {
      sel = (sel + SECTIONS - 1) % SECTIONS;
      full = true;
    } else if (k == fabgl::VK_DOWN || k == fabgl::VK_RIGHT) {
      sel = (sel + 1) % SECTIONS;
      full = true;
    } else if (k != fabgl::VK_NONE)
      return;
  }
}

void Ui::step(Str s, std::string const & detail) {
  panel();
  barDrawn = -1;  // the panel covered it
  fitted(82, tr(s), WHITE);
  if (!detail.empty()) wrapped(98, detail, CYAN);  // two lines, so file names do not leave the panel
}

void Ui::notice(Str s) { noticeText(tr(s)); }
void Ui::notice(NStr s) { noticeText(netTextOf(s, lang)); }

void Ui::notSaved(Config const & c) {
  notice(c.notText ? N_INI_NOT_TEXT : Config::readOnly() ? N_INI_READ_ONLY : N_INI_NOT_SAVED);
}

void Ui::noticeText(const char * text) {
  bool one = latin1(text).size() <= 33;
  panel();
  if (one)
    fitted(118, text, AMBER);
  else
    wrapped(114, text, AMBER);
  vTaskDelay(pdMS_TO_TICKS(one ? 2500 : 4000));  // two lines take longer to read
}

void Ui::startFailed(std::string const & why) {
  clear();
  header();
  wrapped(70, netTextOf(N_START_FAILED, lang), RED);
  wrapped(98, netTextOf(N_START_FAILED_HELP, lang), WHITE, 3);
  wrapped(136, why, GREY, 3);
  centered(160, 176, netTextOf(N_START_AGAIN, lang), AMBER);
  version();
}

void Ui::progress(int percent) {
  bar(40, 124, 240, 18, percent, barDrawn);
  line(136, 150, 6, format("%d%%", percent), WHITE, false, PANEL);  // over its own background: no flicker
}

// The answers of a question in the panel, named as the device used last names them
void Ui::yesNoLine() {
  box(24, 138, 272, 14, PANEL, PANEL, 0);
  centered(160, 142, tr(S_YES_NO), AMBER);
}

bool Ui::yesNo() {
  yesNoLine();
  ps2->keyboard()->emptyVirtualKeyQueue();  // only keys pressed after seeing the question
  int64_t until = esp_timer_get_time() / 1000 + answerWithin;
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, answerWithin ? 100 : -1);
    if (answerWithin && esp_timer_get_time() / 1000 >= until) return false;
    if (!down) continue;
    if (followKeys()) yesNoLine();
    bool yes = k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER;
    if (yes || k == fabgl::VK_ESCAPE) {
      step(S_WAIT);  // answer the key press at once
      return yes;
    }
  }
}

bool Ui::confirmCopy(std::string const & fromId) {
  std::string from = fromId.substr(fromId.find('/') + 1);
  panel();
  wrapped(92, format(tr(S_COPY_Q), from.c_str()), WHITE);
  return yesNo();
}

bool Ui::confirmReplace(std::vector<std::string> const & names) {
  panel();
  wrapped(76, tr(S_Q_REPLACE), WHITE);
  int y = 100;  // a line each, four at most: the halves of the two slots of other emulators
  for (auto const & name : names) {
    wrapped(y, name, CYAN, 1);
    y += 10;
  }
  return yesNo();
}

bool Ui::confirm(Str question) {
  panel();
  if (latin1(tr(question)).size() <= 33)
    fitted(96, tr(question), WHITE);
  else
    wrapped(92, tr(question), WHITE);
  return yesNo();
}

bool Ui::confirmVideoMode() {
  panel();
  centered(160, 92, tr(S_KEEP_MODE), WHITE);
  centered(160, 118, VIDEO_INFO[mode].name, CYAN);
  yesNoLine();
  // measured against the clock, so key releases cannot restart the count
  int64_t deadline = esp_timer_get_time() + 10 * 1000000LL;
  for (int shown = -1;;) {
    int left = (int)((deadline - esp_timer_get_time() + 999999) / 1000000);
    if (left <= 0) return false;
    if (left != shown) {
      shown = left;
      box(140, 162, 40, 12, PANEL, PANEL, 0);
      centered(160, 163, format("%d s", left), GREY, true);
      printf("loader: confirm video mode, %d s left\n", left);
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, 100);
    if (k == fabgl::VK_NONE || !down) continue;
    if (followKeys()) yesNoLine();
    if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER) return true;
    if (k == fabgl::VK_ESCAPE) return false;
  }
}

void Ui::options(Config & c) {
  // the sections on the left; on the right the options of the one in use, of three kinds, and under
  // them what the selected one does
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
    HELP,
    SLOTS,
    VIDEO_MODE,
    VERSIONS,
    INFO,
    CREDITS
  };
  struct Line {
    int section;
    Kind kind;
    Str label, help;  // short, in the list; what it does, in the box below
    Id id;
    bool * flag;  // CHECK: the setting it turns on and off
    Str group;    // the name over it, in a section with groups
    Line(int section, Kind kind, Str label, Str help, Id id, bool * flag, Str group = S_COUNT)
        : section(section), kind(kind), label(label), help(help), id(id), flag(flag), group(group) {}
  };
  static const Str SECTIONS[] = { S_SEC_GENERAL,   S_SEC_LOOK, S_SEC_VIDEO,   S_SEC_INTEGRATIONS,
                                  S_SEC_BLUETOOTH, S_SEC_FTP,  S_SEC_UPDATES, S_SEC_SYSTEM };
  const int SECTION_COUNT = sizeof(SECTIONS) / sizeof(SECTIONS[0]);
  const Line LINES[] = {
    { 0, VALUE, S_OPT_LANGUAGE, S_HELP_LANGUAGE, LANGUAGE, nullptr },
    { 0, VALUE, S_OPT_AUTOBOOT, S_HELP_AUTOBOOT, AUTOBOOT, nullptr },
    { 0, CHECK, S_SHORT_LOG, S_HELP_LOG, NONE, &c.log },
    { 0, LINK, S_OPT_HELP_LINK, S_HELP_HELP_LINK, HELP, nullptr },
    { 1, VALUE, S_OPT_THEME, S_HELP_THEME, THEME, nullptr },
    { 1, VALUE, S_OPT_MENU, S_HELP_MENU, MENU, nullptr },
    { 1, VALUE, S_OPT_VERSIONS, S_HELP_VERSIONS, VERSIONS, nullptr },
    { 1, VALUE, S_OPT_SAVER, S_HELP_SAVER, SAVER, nullptr },
    { 2, VALUE, S_H_VIDEO, S_HELP_VIDEO_MODE, VIDEO_MODE, nullptr },
    { 2, VALUE, S_SHORT_SCAN, S_HELP_SCAN, SCAN, nullptr },
    { 2, CHECK, S_SHORT_CSYNC, S_HELP_CSYNC, CSYNC, &c.compositeSync },
    { 2, VALUE, S_SHORT_CENTER_X, S_HELP_CENTER, CENTER_X, nullptr },
    { 2, VALUE, S_SHORT_CENTER_Y, S_HELP_CENTER, CENTER_Y, nullptr },
    // what the loader sets up in ESPectrum, CPCESP and MSPX: their settings (swap.cpp, writeSettings), and the ROMs
    // that ESPectrum is flashed with. In groups, each one under its name
    { 3, CHECK, S_SHORT_SYNC, S_HELP_SYNC, NONE, &c.videoSync, S_SEC_VIDEO },
    { 3, VALUE, S_SHORT_AUDIO_IN, S_HELP_AUDIO_IN, AUDIO_IN, nullptr, S_GROUP_AUDIO },
    { 3, CHECK, S_SHORT_AUDIO_ON, S_HELP_AUDIO_ON, AUDIO_ON, &c.audioOn, S_GROUP_AUDIO },
    { 3, CHECK, S_SHORT_JOYSYNC, S_HELP_JOYSYNC, NONE, &c.joystickSync, S_GROUP_PADS },
    { 3, CHECK, S_SHORT_BOARD_SYNC, S_HELP_BOARD_SYNC, BOARD_SYNC, &c.boardSync, S_GROUP_BOARD },
    { 3, CHECK, S_SHORT_STARTMSG, S_HELP_STARTMSG, STARTMSG, &c.startMsgOff, S_GROUP_BOARD },
    { 3, CHECK, S_SHORT_RSTOFF, S_HELP_RSTOFF, NONE, &c.resetButtonOff, S_GROUP_BOARD },
    { 3, LINK, S_H_ROMS, S_HELP_ROMS, ROMS, nullptr, S_GROUP_ROMS },
    { 4, CHECK, S_SEC_BLUETOOTH, S_HELP_BT_ON, BT_ON_OFF, &c.bluetooth },
    { 4, CHECK, S_BT_SHARE, S_HELP_BT_SHARE, BT_SHARE, &c.bluetoothShare },
    { 4, LINK, S_H_BLUETOOTH, S_HELP_BLUETOOTH, BT_DEVICES, nullptr },
    { 5, CHECK, S_WIFI_START, S_HELP_WIFI_START, WIFI_START, &c.wifiStart },
    { 5, CHECK, S_SHORT_FTP, S_HELP_FTP, NONE, &c.ftp },
    { 5, VALUE, S_FTP_ACCESS, S_HELP_FTP_ACCESS, FTP_ACCESS, nullptr },
    { 5, VALUE, S_FTP_USER, S_HELP_FTP_USER, FTP_USER, nullptr },
    { 5, VALUE, S_FTP_PASSWORD, S_HELP_FTP_PASSWORD, FTP_PASSWORD, nullptr },
    { 6, CHECK, S_SHORT_LOADER_OFFER, S_HELP_LOADER_OFFER, NONE, &c.loaderOffer },
    { 6, CHECK, S_SHORT_UPDATE_CHECK, S_HELP_UPDATE_CHECK, NONE, &c.updateCheck },
    { 6, CHECK, S_SHORT_PRERELEASES, S_HELP_PRERELEASES, NONE, &c.updatePrereleases },
    { 6, CHECK, S_SHORT_DB_UPDATE, S_HELP_DB_UPDATE, NONE, &c.dbUpdate },
    { 6, CHECK, S_SHORT_VERIFY, S_HELP_VERIFY, NONE, &c.verify },
    { 7, LINK, S_H_INFO, S_HELP_INFO, INFO, nullptr },
    { 7, CHECK, S_H_STATS, S_HELP_STATS, NONE, &statsShown },
    { 7, LINK, S_H_CREDITS, S_HELP_CREDITS, CREDITS, nullptr },
    { 7, LINK, S_H_SLOTS, S_HELP_SLOTS, SLOTS, nullptr },  // the last: not on a board of 4 MB
  };
  const int COUNT = sizeof(LINES) / sizeof(LINES[0]), TOP = 30, STEP = 18, RX = 106;
  const int GROUPS = 3;  // the section with groups: more lines than fit, so it scrolls
  int first = 0;         // its first line on the screen
  static const int AUTOBOOT_STEPS[] = { 0, 1, 2, 3, 5, 10, 15, 30 };
  static const int SAVER_STEPS[] = { 0, 1, 2, 5, 10, 15, 30, 60 };
  bool crt = isCrtMode(mode);  // only these have a position of the picture and composite sync
  // the arrows move inside one of the two sides: up and down in the sections or in the options of the one
  // in use, left and right from one side to the other. A section keeps its last option used.
  int section = 0, used[SECTION_COUNT] = {}, sel = 0;
  bool inside = false;           // on the options, not on the sections
  bool moving = false;           // the picture follows the arrows (its position, in the CRT modes)
  int beforeX = 0, beforeY = 0;  // the position to go back to with ESC
  // the next step; a value from loader.ini between two steps goes to one of them
  auto step = [](int now, const int * steps, int count) {
    int at = 0;
    while (at < count - 1 && steps[at] < now) ++at;
    return steps[steps[at] == now ? (at + 1) % count : at];
  };
  // the FTP server takes anyone without a user nor a password; the menu does not need it for anything else
  c.readFtpPassword();
  auto ftpWithUser = [&]() { return !c.ftpUser.empty() || !c.ftpPassword.empty(); };
  // the user and the password, written on the screen; false if it was left
  int layout = keyboardFor(c.keyboard, c.lang);
  auto write = [&](Str title, std::string & value, bool secret) {
    int was = layout;
    bool ok = input(tr(title), value, 63, secret, layout);
    ps2->keyboard()->setLayout(&fabgl::USLayout);  // the one of the menu
    if (layout != was) c.keyboard = KEYBOARDS[layout].code;
    return ok;
  };
  auto keepFtp = [&](std::string const & user, std::string const & password) {
    c.ftpUser = user;
    if (password != c.ftpPassword) {
      c.ftpPassword = password;
      c.keepFtpPassword();
    }
    c.save();  // both at once: the password is in the flash already
  };
  const int boardAudio = audioInputPin(hostBoard.board);
  auto usable = [&](Line const & l) {
    if (l.id == CENTER_X || l.id == CENTER_Y || l.id == CSYNC) return crt;
    if (l.id == STARTMSG) return c.boardSync;
    if (l.id == AUDIO_IN) return !boardAudio;  // the socket of the board: nothing to choose
    if (l.id == AUDIO_ON) return boardAudio || c.audioIn;
    // not without PSRAM: every emulator with Bluetooth needs it (swap.cpp)
    if (l.id == BT_SHARE) return c.bluetooth && hostBoard.psramKB != 0;
    if (l.id == BT_DEVICES) return c.bluetooth;
    if (l.id == WIFI_START) return bigStacksInPsram();
    if (l.id == FTP_USER || l.id == FTP_PASSWORD) return ftpWithUser();
    return true;
  };
  auto firstOf = [&](int section) {
    int i = 0;
    while (i < COUNT && LINES[i].section != section) ++i;
    return i;
  };
  const bool slotsHere = hasSlots() || canExpand();
  auto shown = [&](Line const & l) { return l.id != SLOTS || slotsHere; };
  auto sizeOf = [&](int section) {
    int n = 0;
    for (auto const & l : LINES) n += l.section == section && shown(l);
    return n;
  };
  if (open == OPEN_INFO) {  // back from what they opened, where they were
    while (LINES[sel].id != INFO) ++sel;
    section = LINES[sel].section;
    used[section] = sel - firstOf(section);
    inside = true;
  }
  open = OPEN_NOTHING;
  // in the section with groups: where a line goes, from the first one on the screen, -1 when it does not fit.
  // The name of its group goes over the first line of each one, and over the first on the screen
  auto named = [&](int i) { return i == first || LINES[i].group != LINES[i - 1].group; };
  auto place = [&](int i) {
    int y = TOP - 4;
    for (int j = first; j <= i; ++j) y += 17 + (named(j) ? 14 : 0);
    return i < first || y > 153 ? -1 : y - 17 + 4;
  };
  // one line of the right side, over its own background
  auto row = [&](int i) {
    Line const & l = LINES[i];
    bool groups = l.section == GROUPS;
    int y = groups ? place(i) : TOP + (i - firstOf(l.section)) * STEP, right = groups ? 302 : 312;
    if (y < 0) return;
    bool position = l.id == CENTER_X || l.id == CENTER_Y;
    bool on = inside && (moving ? position : i == sel), can = usable(l);
    box(RX - 4, y - 4, right + 8 - RX, 17, on ? DARK : BLACK, on ? SELLINE : BLACK, on ? 1 : 0);
    RGB888 fg = on ? SELTEXT : can ? WHITE : DIM;
    if (l.kind == CHECK) {
      checkbox(RX, y, *l.flag && can, can);
      text(RX + 16, y + 1, tr(l.label), *l.flag && can ? fg : on ? SELTEXT : can ? GREY : DIM, true);
      return;
    }
    if (l.kind == LINK) {
      text(RX, y + 1, tr(l.label), fg, true);
      triangle(right - 6, y + 5, 1, on ? SELTEXT : can ? CYAN : DIM);
      return;
    }
    int lx = RX;
    if (l.id == LANGUAGE) {
      image(RX, y - 2, flags[c.lang]);  // 14 high, inside the line
      lx += 26;
    }
    text(lx, y + 1, tr(l.label), fg, true);
    std::string v;
    if (l.id == LANGUAGE)
      v = LANG_NAME[c.lang];
    else if (l.id == THEME)
      v = tr(THEMES[c.theme].name);
    else if (l.id == MENU)
      v = tr((Str)(S_MENU_LIST + c.menu));
    else if (l.id == VERSIONS) {
      v = filterName(c.lang, c.filter);
      if (v[0] >= 'a' && v[0] <= 'z') v[0] += 'A' - 'a';
    } else if (l.id == VIDEO_MODE) {
      v = VIDEO_INFO[mode].name;
      // nobody chose it: which one it is, without its frequency (no room)
      if (c.videoAuto) v = "auto: " + v.substr(0, v.rfind(' '));
    } else if (l.id == AUTOBOOT)
      v = c.autoboot ? format("%d s", c.autoboot) : tr(S_OFF);
    else if (l.id == SAVER)
      v = c.screensaver ? format(tr(S_MINUTES), c.screensaver) : tr(S_OFF);
    else if (l.id == SCAN)
      v = format("%d s", c.scanSeconds);
    else if (l.id == AUDIO_IN)
      v = boardAudio || c.audioIn ? format("GPIO %d", boardAudio ? boardAudio : c.audioIn) : tr(S_OFF);
    else if (l.id == FTP_ACCESS)
      v = tr(ftpWithUser() ? S_FTP_WITH_USER : S_FTP_ANONYMOUS);
    else if (l.id == FTP_USER)
      v = c.ftpUser.empty() ? tr(S_FTP_ANY) : utf8(shorten(latin1(c.ftpUser), 18));
    else if (l.id == FTP_PASSWORD)
      v = c.ftpPassword.empty() ? tr(S_FTP_NONE) : "******";
    else
      v = format("%+d", l.id == CENTER_X ? c.centerX : c.centerY);
    if (moving && position) v = "< " + v + " >";
    text(right - (int)latin1(v).size() * 6, y + 1, v, on ? SELTEXT : can ? CYAN : DIM, true);
  };
  // the sections, the one in use lit; less so while the arrows are on its options
  auto sections = [&]() {
    for (int i = 0; i < SECTION_COUNT; ++i) {
      int y = TOP + i * STEP;
      bool on = i == section, lit = on && !inside;
      box(4, y - 4, 94, 17, lit ? DARK : BLACK, lit ? SELLINE : on ? DIM : BLACK, on ? 1 : 0);
      text(9, y + 1, tr(SECTIONS[i]), lit ? SELTEXT : on ? WHITE : GREY, true);
    }
  };
  // what the selected option does, in the box below the options
  auto helpBox = [&]() {
    // on the name of the integrations: which emulators have them
    bool note = !inside && SECTIONS[section] == S_SEC_INTEGRATIONS;
    if (!inside && !note) {
      box(RX - 4, 155, 320 - RX - 2, 53, BLACK, BLACK, 0);
      return;
    }
    box(RX - 4, 155, 320 - RX - 2, 53, PANEL, DIM);
    std::string h = !note && LINES[sel].id == VIDEO_MODE && c.videoAuto
                        ? netTextOf(N_HELP_VIDEO_AUTO, lang)
                        : tr(note ? S_HELP_INTEGRATIONS : LINES[sel].help);
    // up to four lines of 34 small characters, cut between words
    std::string all = latin1(h), cut;
    int y = 160;
    while (!all.empty() && y < 200) {
      size_t n = all.size() <= 34 ? all.size() : all.rfind(' ', 34);
      if (n == std::string::npos || n == 0) n = std::min<size_t>(34, all.size());
      // cut in the codepage of the fonts (a character a cell), drawn from UTF-8 as text() takes it
      text(RX + 2, y, utf8(all.substr(0, n)), GREY, true);
      all = all.substr(n);
      while (!all.empty() && all[0] == ' ') all.erase(0, 1);
      y += 12;
    }
  };
  auto side = [&]() {
    box(RX - 4, TOP - 4, 320 - RX, 127, BLACK, BLACK, 0);
    if (section == GROUPS) {
      int from = firstOf(section), count = sizeOf(section), last = from;
      if (first < from || sel < first) first = std::max(from, sel);
      while (place(sel) < 0) ++first;
      for (int i = first; i < from + count && place(i) >= 0; ++i) {
        last = i;
        if (!named(i)) continue;
        int y = place(i) - 14, x = RX + (int)latin1(tr(LINES[i].group)).size() * 6 + 5;
        text(RX, y, tr(LINES[i].group), CYAN, true);
        box(x, y + 4, 304 - x, 1, DIM, DIM, 0);
      }
      // where the lines on the screen are in the list
      box(312, TOP - 2, 2, 122, DIM, DIM, 0);
      box(311, TOP - 2 + 122 * (first - from) / count, 4, 122 * (last - first + 1) / count, CYAN, CYAN, 0);
    }
    for (int i = 0; i < COUNT; ++i)
      if (LINES[i].section == section && shown(LINES[i])) row(i);
    helpBox();
  };
  bool full = true;
  for (;;) {
    if (full) {
      // the language (every text), the theme or the position of the picture changed: all again
      lang = c.lang;  // the screen itself follows the language being chosen
      setOrigin(c.centerX, c.centerY);
      clear();
      header(tr(S_OPTIONS), WHITE);
      box(101, 26, 1, 184, DIM, DIM, 0);
      sections();
      side();
      band(214, 26, theme->bar);
      band(214, 1, theme->barLine);
      text(4, 222, tr(moving ? S_OPT_MOVE_HELP : S_OPT_HELP), GREY, true);
      full = false;
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) full = true;  // the help names the keys of what was used
    bool enter = k == fabgl::VK_SPACE || k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER;
    int vertical = k == fabgl::VK_UP ? -1 : k == fabgl::VK_DOWN ? 1 : 0;
    int horizontal = k == fabgl::VK_LEFT ? -1 : k == fabgl::VK_RIGHT ? 1 : 0;
    if (moving) {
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
        continue;
      full = true;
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
    else {
      Line const & l = LINES[sel];
      if (l.id == BT_ON_OFF) {
        // on or off for good needs its memory back, or kept: saved, and the menu starts again
        if (confirm(S_BT_Q_RESTART)) {
          c.bluetooth = !c.bluetooth;
          if (c.save()) restartToMenu();
          c.bluetooth = !c.bluetooth;
          notSaved(c);
        }
        full = true;
      } else if (l.kind == CHECK) {
        *l.flag = !*l.flag;
        if (l.id == BOARD_SYNC && !c.boardSync) c.startMsgOff = false;
        if (l.id == BOARD_SYNC)  // the start message: usable or greyed
          for (int i = 0; i < COUNT; ++i)
            if (LINES[i].id == STARTMSG) row(i);
        if (l.id == CSYNC) {
          // the picture of the menu with it at once
          videoCompositeSync(c.compositeSync);
          if (!setMode(mode, c.centerX, c.centerY)) {
            // no memory left for a whole picture: as the other changes of video, with a restart
            if (!c.save()) notSaved(c);  // the restart is needed all the same: there is no whole picture
            restartToMenu();
          }
          full = true;
        }
      } else if (l.id == HELP) {
        Ui::help();  // the help screen (the box of the options is helpBox)
        full = true;
      } else if (l.id == BT_DEVICES) {
        bluetooth();
        full = true;
      } else if (l.id == SLOTS || l.id == VIDEO_MODE || l.id == INFO) {
        open = l.id == SLOTS ? OPEN_SLOTS : l.id == INFO ? OPEN_INFO : OPEN_VIDEO;
        return;
      } else if (l.id == CREDITS) {
        credits();
        full = true;
      } else if (l.id == ROMS) {
        customRoms();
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
        for (int i = 0; i < COUNT; ++i)
          if (LINES[i].id == AUDIO_ON) row(i);  // usable or greyed
      } else if (l.id == MENU)
        c.menu = (c.menu + 1) % MENU_LAYOUT_COUNT;
      else if (l.id == VERSIONS)
        c.filter = (Filter)((c.filter + 1) % FILTER_COUNT);
      else if (l.id == AUTOBOOT)
        c.autoboot = step(c.autoboot, AUTOBOOT_STEPS, 8);
      else if (l.id == SAVER)
        c.screensaver = step(c.screensaver, SAVER_STEPS, 8);
      else if (l.id == SCAN)
        c.scanSeconds = c.scanSeconds < 10 ? c.scanSeconds + 1 : 2;
      else if (l.id == FTP_ACCESS || l.id == FTP_USER || l.id == FTP_PASSWORD) {
        std::string user = c.ftpUser, password;
        if (l.id == FTP_USER) {
          if (write(S_FTP_USER_PROMPT, user, false)) keepFtp(user, c.ftpPassword);
        } else if (l.id == FTP_PASSWORD) {
          // the one kept is not shown; left empty, it stays
          if (write(S_FTP_PASS_PROMPT, password, true) && !password.empty()) keepFtp(user, password);
        } else if (ftpWithUser()) {
          if (confirm(S_FTP_Q_ANON)) keepFtp("", "");
        } else if (write(S_FTP_USER_PROMPT, user, false) && write(S_FTP_PASS_PROMPT, password, true))
          keepFtp(user, password);
        full = true;
      } else {
        // the position of the picture, in both directions at once
        beforeX = c.centerX;
        beforeY = c.centerY;
        moving = full = true;
      }
    }
    if (full) continue;
    if (was != sel) row(was);
    row(sel);
    helpBox();
  }
}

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

void Ui::bluetooth() {
  enum { PAIR, FIRST_PAD };
  BtPad list[BT_PADS_MAX];
  int count = 0, sel = 0, revision = -1, left = -1;
  BtStatus status = bluetoothStatus();
  auto rowY = [](int i) { return i < FIRST_PAD ? 40 : 88 + (i - FIRST_PAD) * 16; };
  auto row = [&](int i) {
    int y = rowY(i);
    if (i == sel)
      box(12, y - 4, 296, 16, DARK, SELLINE);
    else
      box(12, y - 4, 296, 16, BLACK, BLACK, 0);
    if (i == PAIR) {
      text(44, y + 1, tr(S_BT_PAIR), status == BT_ON ? WHITE : GREY, true);
      if (left > 0) {
        std::string t = format("%d s", left);
        text(300 - (int)t.size() * 6, y + 1, t, AMBER, true);
      }
    } else {
      BtPad const & p = list[i - FIRST_PAD];
      bool on = p.seat >= 0;
      if (p.keyboard)
        keyboardMark(26, y + 1, KB_BLUETOOTH);
      else if (p.mouse)
        mouseMark(28, y, true);
      else
        btPadMark(27, y + 1);
      text(44, y + 1, p.name, on ? WHITE : GREY, true);
      // state at the right: connected (with the pad number), its battery when known
      // a mouse never connects here: paired for the emulators (ESPectrum 1.5)
      std::string t = p.mouse ? std::string(tr(S_BT_FOR_EMULATORS))
                      : !on   ? std::string(tr(S_BT_NOT_CONNECTED))
                      : p.seat == BT_SEAT_KEYBOARD
                          ? std::string(tr(S_BT_CONNECTED))
                          : std::string(tr(S_BT_CONNECTED)) + " (" + std::to_string(p.seat + 1) + ")";
      int tx = 300 - textChars(t) * 6;
      if (on && p.battery >= 0) {
        tx -= 16;
        batteryMark(289, y + 1, p.battery);
      }
      text(tx, y + 1, t, on ? GREEN : GREY, true);
    }
  };
  // what is going on, and the keys of the row
  auto foot = [&]() {
    box(0, 188, 320, 14, BLACK, BLACK, 0);
    if (status == BT_FAILED)
      centered(160, 190, tr(S_BT_FAILED), RED, true);
    else if (status != BT_ON)
      centered(160, 190, tr(status == BT_STARTING ? S_BT_STARTING : S_BT_OFF), AMBER, true);
    else if (left > 0)
      centered(160, 190, tr(S_BT_PAIR_HINT), AMBER, true);
    box(0, 210, 320, 12, BLACK, BLACK, 0);
    centered(160, 212, tr(sel >= FIRST_PAD ? S_BT_HELP_FORGET : S_BT_HELP), GREY, true);
  };
  auto draw = [&]() {
    clear();
    header(tr(S_H_BLUETOOTH), WHITE);
    text(26, 68, tr(S_BT_PAIRED), CYAN, true);
    if (!count) text(44, rowY(FIRST_PAD) + 1, tr(S_BT_NONE), GREY, true);
    for (int i = 0; i < FIRST_PAD + count; ++i) row(i);
    foot();
    version();
  };
  for (;;) {
    // pads come and go, and the pairing counts down, while the screen waits for a key
    int now = bluetoothRevision(), seconds = bluetoothPairingLeft();
    if (now != revision) {
      revision = now;
      left = seconds;
      status = bluetoothStatus();
      count = bluetoothPads(list);
      if (sel >= FIRST_PAD + count) sel = FIRST_PAD + count - 1;
      draw();
    } else if (seconds != left) {
      bool hint = (seconds > 0) != (left > 0);
      left = seconds;
      row(PAIR);
      if (hint) foot();
    }
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, 250);
    if (k == fabgl::VK_NONE || !down) continue;
    if (followKeys()) draw();  // the help names the keys of what was used
    int was = sel, rows = FIRST_PAD + count;
    if (k == fabgl::VK_UP)
      sel = (sel + rows - 1) % rows;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % rows;
    // a pairing goes on in the menu until it ends (the mark at the foot says so)
    else if (k == fabgl::VK_ESCAPE || k == fabgl::VK_b || k == fabgl::VK_B)
      return;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER || k == fabgl::VK_SPACE) {
      if (sel == PAIR) {
        if (status == BT_ON) bluetoothPair(left <= 0);
      } else {
        bool yes = confirm(S_BT_Q_FORGET);
        if (yes) {
          bluetoothForget(list[sel - FIRST_PAD].addr);
          for (int i = 0; i < 20 && bluetoothRevision() == revision; ++i) vTaskDelay(pdMS_TO_TICKS(50));
        }
        revision = -1;  // everything again, over the question
      }
      continue;
    }
    if (was != sel) {
      row(was);
      row(sel);
      foot();
    }
  }
}

static std::string kilobytes(uint32_t size) {
  char t[16];
  if (size % 1024)
    snprintf(t, sizeof(t), "%u B", (unsigned)size);
  else
    snprintf(t, sizeof(t), "%u KB", (unsigned)(size / 1024));
  return t;
}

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

int Ui::chooseVideo() {
  int sel = mode;
  // a mode per line; 2+E is the same mode as 1+E: shown on that line
  auto line = [&](int i) {
    if (i == V_CRT384_2E) i = V_CRT384;
    int y = 36 + (i > V_CRT384_2E ? i - 1 : i) * 15;
    bool on = i == sel || (i == V_CRT384 && sel == V_CRT384_2E);
    bool current = i == mode || (i == V_CRT384 && mode == V_CRT384_2E);
    if (on)
      box(24, y - 2, 272, 14, DARK, SELLINE);
    else
      box(24, y - 2, 272, 14, BLACK, BLACK, 0);
    text(36, y, i == V_CRT384 ? "1+E 2+E" : VIDEO_INFO[i].keys, on ? CYAN : GREY, true);
    text(96, y, VIDEO_INFO[i].name, current ? GREEN : WHITE, true);
  };
  // checkbox: write the mode into the emulator settings before booting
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
    for (int i = 0; i < VIDEO_COUNT; ++i)
      if (i != V_CRT384_2E) line(i);
    sync();
    centered(160, 198, tr(S_VIDEO_HELP), GREY, true);
    centered(160, 212, tr(S_VIDEO_BOOTKEYS), GREY, true);
    version();
  };
  draw();
  for (;;) {
    bool down = false;
    auto k = waitKeyOf(ps2->keyboard(), &down, -1);
    if (!down) continue;
    if (followKeys()) draw();  // the help names the keys of what was used
    if (sel == V_CRT384_2E) sel = V_CRT384;
    int was = sel;
    if (k == fabgl::VK_UP)
      sel = (sel + VIDEO_COUNT - 1) % VIDEO_COUNT;
    else if (k == fabgl::VK_DOWN)
      sel = (sel + 1) % VIDEO_COUNT;
    if (sel == V_CRT384_2E)
      sel = k == fabgl::VK_UP ? V_CRT384 : V_CRT768;
    else if (k == fabgl::VK_RETURN || k == fabgl::VK_KP_ENTER)
      return sel;
    else if (k == fabgl::VK_ESCAPE)
      return -1;
    else if (k == fabgl::VK_a || k == fabgl::VK_A || k == fabgl::VK_SPACE || k == fabgl::VK_O) {  // O: START
      videoSync = !videoSync;
      sync();
    }
    if (was != sel) {
      line(was);
      line(sel);
    }
  }
}

void Ui::error(Failure const & f) {
  panel();
  if (latin1(tr(f.message)).size() <= 33)
    fitted(88, tr(f.message), RED);
  else
    wrapped(84, tr(f.message), RED);
  wrapped(110, f.detail, WHITE);  // file names over two lines
  centered(160, 150, tr(S_PRESS_KEY), GREY);
}
