// The menu: its three views (list, cards and carousel) and what moves in them.
#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "esp_timer.h"

#include "fingerprint.h"
#include "input.h"
#include "layout.h"
#include "logos.h"
#include "menu.h"
#include "restart.h"
#include "ui.h"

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

// The logo of an emulator (its title without one) in the middle of a card or, with border 0, of a black space.
// Read from the card first and drawn over the one before, with nothing cleared: it blinked, passing them quickly
void Ui::drawLogo(Card const & c, int y, int h, int spot, int n, std::string const & title, RGB888 color) {
  Image const & l = logo(n);
  if (!l.data) {
    behind(c, c.x, y, c.w, spot);
    rowText(c, y + spot, h - spot, title, color, false);
    return;
  }
  int x = c.x + (c.w - l.w) / 2, top = y + (h - l.h) / 2;
  behind(c, c.x, y, c.w, top - y);
  behind(c, c.x, top, x - c.x, l.h);
  behind(c, x + l.w, top, c.x + c.w - x - l.w, l.h);
  behind(c, c.x, top + l.h, c.w, y + h - top - l.h);
  image(x, top, l, true, 1, &c);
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
  Card row = { x0, y - 3, w, 15, on && lit ? DARK : PANEL, !on ? PANEL : lit ? SELLINE : DIM, on ? 1 : 0 };
  behind(row, x0, y - 3, w, 3);
  behind(row, x0, y, 6, 10);
  behind(row, x0 + w - 2, y, 2, 10);
  behind(row, x0, y + 10, w, 2);
  bool selected = on;
  on = on && lit;
  std::string name = latin1(v.shown());
  size_t room = marks ? 10 : NAME_CHARS;
  field(x0 + 6, y, marks ? 64 : 86, utf8(shorten(name, room)),
        on         ? SELTEXT
        : v.hidden ? DIM
        : where    ? heldColor(where)
        : selected ? WHITE
                   : GREY,
        row.fill);
  if (marks) behind(row, x0 + 70, y, 22, 10);
  if (!marks) {
    // nothing else: the kind and the date below
  } else if (v.origin > ORIGIN_NONE && v.origin < ORIGIN_COUNT)
    icon(x0 + 70, y + 1, 10 + v.origin, WHITE);
  if (marks && verify) { icon(x0 + 80, y + 1, CHECK_ICON[(int)v.check], checkColor(v.check)); }
  int stage = v.stage >= 0 && v.stage < STAGE_COUNT ? (int)v.stage : (int)STAGE_RELEASE;
  field(x0 + 92, y, 50, STAGE_SHORT[stage],
        on                       ? SELTEXT
        : v.hidden               ? DIM
        : stage == STAGE_RELEASE ? RGB888(85, 255, 85)
                                 : PURE_AMBER,
        row.fill);
  char date[12] = "";
  if (v.date)
    snprintf(date, sizeof(date), "%02u/%02u/%02u", (unsigned)(v.date % 100), (unsigned)(v.date / 100 % 100),
             (unsigned)(v.date / 10000 % 100));
  field(x0 + 142, y, w - 144, date, on ? SELTEXT : v.hidden ? DIM : GREY, row.fill);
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
  std::string why = p != PROBLEM_NONE ? tr(PROBLEM_TEXT[p]) : v.hidden ? tr(S_HIDDEN) : "";
  int width = textChars(why);
  line(x0, y, chars - width, pos, count < (int)e.versions.size() ? AMBER : GREY, true);
  if (width)
    line(x0 + (chars - width) * 6, y, width, why, p == PROBLEM_NONE ? GREY : p == PROBLEM_KEYBOARD ? AMBER : RED, true);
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
  if (v.hidden) d += std::string(" · ") + tr(S_HIDDEN);
  int left = before.size(), right = latin1(d).size(), room = chars - left - right;
  if ((int)latin1(v.shown()).size() <= room) {
    name.text.clear();
    line(x, y, chars, before + v.shown() + d, WHITE, true);
    // over its first letters, centred as line() does
    if (count < (int)e.versions.size())
      text(x + (chars - left - right - (int)latin1(v.shown()).size()) / 2 * 6, y, pos, AMBER, true);
    return;
  }
  line(x, y, left, before, count < (int)e.versions.size() ? AMBER : WHITE, true);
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
      centered(160, 92, tr(allHidden ? S_ALL_HIDDEN : S_NO_BIN), AMBER);
      keysOn = PADSCREEN_MENU;  // "W for WiFi": the button of the menu (MODE, SELECT)
      centered(160, 112, tr(allHidden ? S_ALL_HIDDEN_HINT : S_NO_BIN_HINT), GREY, true);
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
    Card card = { x, g.cardY, 100, g.cardH, on ? DARK : BLACK, on ? SELLINE : DIM, on ? 3 : 1 };
    behind(card, x, g.cardY, 100, g.artDy);
    // the minimal view: the system in the big font when it fits
    bool small = layout != MENU_MINIMAL || latin1(e.system).size() > 11;
    int system = g.systemDy + small, end = system + (small ? 10 : 13);
    drawLogo(card, g.cardY + g.artDy, 32, 10, n, e.title.substr(0, 11), WHITE);
    behind(card, x, g.cardY + g.artDy + 32, 100, system - g.artDy - 32);
    rowText(card, g.cardY + system, end - system, e.system, on ? WHITE : GREY, small);
    // the models scroll in the selected one, over the ones before
    bool scrolls = on && !e.models.empty();
    behind(card, x, g.cardY + end, scrolls ? 4 : 100, g.countDy - end);
    if (scrolls) {
      behind(card, x + 96, g.cardY + end, 4, g.countDy - end);
      behind(card, x + 4, g.cardY + end, 92, g.modelsDy - end);
      behind(card, x + 4, g.cardY + g.modelsDy + 10, 92, g.countDy - g.modelsDy - 10);
    }
    rowText(card, g.cardY + g.countDy, g.cardH - g.countDy, format(tr(nv == 1 ? S_VERSIONS_ONE : S_VERSIONS_MANY), nv),
            on ? CYAN : GREY, true);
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
  if (v.hidden) pieces.push_back({ tr(S_HIDDEN), GREY, 0 });
  if (verify) {
    static const int ICON[] = { 3, 2, 1, 1, 2 };  // by Check
    const RGB888 ICON_COLOR[] = { GREY, RED, AMBER, GREEN, RED };
    pieces.push_back({ "  ", ICON_COLOR[(int)v.check], ICON[(int)v.check] });
  }
  // small font (6 px), inside the box and right of the arrows (x 10-18), which it would cover
  const int X0 = 22, CHARS = 47, END = X0 + CHARS * 6;
  int posChars = latin1(pos).size();
  line(X0, g.line2, posChars, pos, visible.size() < e.versions.size() ? AMBER : GREY, true);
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
    Card card = { 2, y, 104, 51, lit ? DARK : PANEL, on ? SELLINE : DIM, lit ? 2 : 1 };
    behind(card, 2, y, 104, 3);
    behind(card, 2, y + 3, 4, 45);
    behind(card, 102, y + 3, 4, 45);
    behind(card, 2, y + 48, 104, 3);
    drawLogo({ 6, y + 3, 96, 33, INK, INK, 0 }, y + 3, 33, 10, n, e.title.substr(0, 11), PURE_WHITE);
    behind(card, 6, y + 36, 96, 2);
    std::string sys = latin1(e.system);
    std::string num = std::to_string(nv);
    if (sys.size() + num.size() > 15) sys = sys.substr(0, 14 - num.size());
    int numX = 100 - (int)num.size() * 6;
    behind(card, 6, y + 38, 2, 10);
    field(8, y + 38, numX - 8, utf8(sys), lit ? SELTEXT : on ? WHITE : GREY, card.fill);
    field(numX, y + 38, 102 - numX, num, lit ? SELTEXT : CYAN, card.fill);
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
  const int EMPTY = -2, NOTHING = -3;
  if (tableKey != tkey) {
    // whole from nothing, and with the message of no versions; else, row over row
    bool whole = tableKey == -1 || rowKey[0] == NOTHING || visible.empty();
    tableKey = tkey;
    for (auto & r : rowKey) r = visible.empty() ? NOTHING : -1;
    if (whole) box(112, 28, 204, 157, PANEL, DIM);
    if (whole) {
      text(118, 32, tr(S_COL_VERSION), CYAN, true);
      text(204, 32, tr(S_COL_TYPE), CYAN, true);
      text(254, 32, tr(S_COL_DATE), CYAN, true);
      box(116, 43, 196, 1, DIM, DIM, 0);
    }
    if (visible.size() == 1) box(310, 47, 2, 133, PANEL, PANEL, 0);  // its bar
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
  for (int r = 0; r < ROWS; ++r) {
    if (top + r >= (int)visible.size()) {
      if (rowKey[r] != EMPTY) box(114, 47 + r * 16, 192, 15, PANEL, PANEL, 0);
      rowKey[r] = EMPTY;
      continue;
    }
    Version const & v = e.versions[visible[top + r]];
    bool on = top + r == at;
    Held where = held(v, loaded);
    int key = (((visible[top + r] * 3 + on + (on && onVersions)) * 3 + where) * 8 + (int)v.check) * 2 + v.hidden;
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
    // Only the first time from nothing: passing the emulators, each part goes over the one before
    if (cardKey[1] != count) {
      cardKey[1] = count;
      box(0, 28, 320, 102, BLACK, BLACK, 0);
      box(36, 28, 248, 92, DARK, SELLINE, 2);
    }
    bool before = sel > 0, after = sel + 1 < count;
    if (cardKey[2] != before + 2 * after) {
      cardKey[2] = before + 2 * after;
      box(-1, 36, 22, 76, before ? PANEL : BLACK, before ? DIM : BLACK);
      box(299, 36, 22, 76, after ? PANEL : BLACK, after ? DIM : BLACK);
      triangle(28, 74, 0, before ? CYAN : BLACK);
      triangle(291, 74, 1, after ? CYAN : BLACK);
    }
    drawLogo({ 110, 33, 100, 32, INK, INK, 0 }, 33, 32, 9, sel, e.title.substr(0, 12), PURE_WHITE);
    Card big = { 36, 28, 248, 92, DARK, SELLINE, 2 };
    rowText(big, 67, 13, e.system, SELTEXT, false);
    rowText(big, 104, 10, format(tr(visible.size() == 1 ? S_VERSIONS_ONE : S_VERSIONS_MANY), visible.size()), SELTEXT,
            true);
    // one dot per emulator, the selected one lit
    int dx = std::min(8, 240 / std::max(1, count));
    int x = 160 - count * dx / 2;
    for (int i = 0; i < count; ++i)
      box(x + i * dx + 1, 123, dx - 3, 3, i == sel ? CYAN : DIM, i == sel ? CYAN : DIM, 0);
    if (e.models.empty()) box(40, 86, 240, 10, DARK, DARK, 0);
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
    int key = (((visible[i] * 2 + (r == 0)) * 3 + where) * 8 + (int)v.check) * 2 + v.hidden;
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
