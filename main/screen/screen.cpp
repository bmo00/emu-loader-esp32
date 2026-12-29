#include "screen.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_private/esp_clk.h"

#include "capture.h"
#include "config.h"
#include "input.h"
#include "layout.h"
#include "logger.h"
#include "net_i18n.h"
#include "sdcard.h"
#include "stats.h"
#include "store.h"

// RGB888 of the 64 colours: each part 0, 85, 170 or 255
#define C(r, g, b) RGB888(r, g, b)
const Theme THEMES[THEME_COUNT] = {
  // name, bg, text, sub, sel, selText, selLine, accent, hi, line, bar, barLine, panel, stripes
  { S_THEME_GRAFITO,
    C(0, 0, 0),
    C(255, 255, 255),
    C(170, 170, 170),
    C(0, 85, 170),
    C(255, 255, 255),
    C(0, 255, 255),
    C(0, 255, 255),
    C(255, 170, 0),
    C(85, 85, 85),
    C(0, 0, 0),
    C(85, 85, 85),
    C(0, 0, 0),
    {},
    0,
    false,
    false },
  { S_THEME_NOCHE,
    C(0, 0, 85),
    C(255, 255, 255),
    C(170, 170, 255),
    C(85, 0, 170),
    C(255, 255, 255),
    C(255, 85, 255),
    C(255, 85, 255),
    C(255, 255, 0),
    C(85, 85, 170),
    C(0, 0, 0),
    C(85, 85, 255),
    C(0, 0, 0),
    {},
    0,
    false,
    false },
  { S_THEME_GRISES,
    C(0, 0, 0),
    C(255, 255, 255),
    C(170, 170, 170),
    C(85, 85, 85),
    C(255, 255, 255),
    C(255, 255, 255),
    C(255, 255, 255),
    C(255, 255, 255),
    C(85, 85, 85),
    C(0, 0, 0),
    C(170, 170, 170),
    C(0, 0, 0),
    {},
    0,
    false,
    true },
  { S_THEME_SPECTRUM,
    C(0, 0, 0),
    C(255, 255, 255),
    C(170, 170, 170),
    C(0, 0, 170),
    C(255, 255, 255),
    C(255, 255, 255),
    C(0, 255, 255),
    C(255, 255, 0),
    C(0, 0, 255),
    C(0, 0, 0),
    C(0, 0, 170),
    C(0, 0, 0),
    { C(255, 0, 0), C(255, 255, 0), C(0, 255, 0), C(0, 255, 255) },
    4,
    true,
    false },
  { S_THEME_AMSTRAD,
    C(0, 0, 170),
    C(255, 255, 0),
    C(255, 255, 170),
    C(0, 0, 85),
    C(255, 255, 0),
    C(255, 255, 0),
    C(255, 255, 0),
    C(255, 170, 0),
    C(85, 85, 255),
    C(0, 0, 85),
    C(0, 0, 85),
    C(0, 0, 85),
    { C(255, 0, 0), C(0, 255, 0), C(0, 85, 255) },
    3,
    false,
    false },
  { S_THEME_MSX,
    C(85, 85, 255),
    C(255, 255, 255),
    C(255, 255, 255),
    C(0, 0, 170),
    C(255, 255, 255),
    C(255, 255, 255),
    C(85, 255, 255),
    C(255, 255, 85),
    C(170, 170, 255),
    C(0, 0, 170),
    C(0, 0, 170),
    C(0, 0, 170),
    {},
    0,
    false,
    false },
};
#undef C
const Theme * theme = &THEMES[THEME_GRAFITO];

void setTheme(int id) { theme = &THEMES[id >= 0 && id < THEME_COUNT ? id : THEME_GRAFITO]; }

// A colour as the theme draws it: in grey themes, its light as one of the four greys
RGB888 ink(RGB888 c) {
  if (!theme->grey) return c;
  int l = (c.R * 30 + c.G * 59 + c.B * 11) / 100;
  uint8_t v = (uint8_t)((l + 42) / 85 * 85);
  return RGB888(v, v, v);
}

std::string format(const char * fmt, const char * a) {
  char t[128];
  snprintf(t, sizeof(t), fmt, a);
  return t;
}
std::string format(const char * fmt, int a) {
  char t[128];
  snprintf(t, sizeof(t), fmt, a);
  return t;
}

// Artwork built into the firmware by tools/make_assets.js (main/generated/assets.inc).
// Format of each image: "IMG2", uint16 width, uint16 height, then (count, value) byte pairs that
// expand to width*height RGBA2222 pixels.
struct Asset {
  const char * name;
  const uint8_t * data;
  unsigned size;
};
#if __has_include("generated/assets.inc")
#include "generated/assets.inc"
#else
static const Asset ASSETS[] = { { "", nullptr, 0 } };  // built without artwork: text only
#endif

Image loadImage(std::string const & name) {
  Image img;
  for (auto const & a : ASSETS) {
    if (!a.data || name != a.name || a.size < 8 || memcmp(a.data, "IMG2", 4) != 0) continue;
    uint16_t dim[2];
    memcpy(dim, a.data + 4, 4);
    if (!dim[0] || !dim[1] || dim[0] > 320 || dim[1] > 100) break;
    img.w = dim[0];
    img.h = dim[1];
    img.data = a.data;
    img.size = a.size;
    break;
  }
  return img;
}

// Reads the (count, value) pairs of an image one pixel at a time
struct Pixels {
  Image const & img;
  unsigned at = 8;
  int left = 0;
  uint8_t value = 0;
  explicit Pixels(Image const & i) : img(i) {}
  bool next(uint8_t & v) {
    while (!left) {
      if (at + 1 >= img.size) return false;
      left = img.data[at];
      value = img.data[at + 1];
      at += 2;
    }
    --left;
    v = value;
    return true;
  }
};

bool expandImage(Image const & img, uint8_t * out) {
  Pixels p(img);
  for (int i = 0; i < img.w * img.h; ++i)
    if (!p.next(out[i])) return false;
  return true;
}

static fabgl::VGAController * running = nullptr;
static bool compositeSync = false;
static bool crtShown = false;               // the last setMode()
static RTC_NOINIT_ATTR uint64_t stoppedAt;  // videoStop(), in the clock a restart does not stop

bool videoIsCrt() { return crtShown; }
void videoCompositeSync(bool on) { compositeSync = on; }  // the picture on the VGA port, for videoStop()

// The DMA of the picture keeps reading its buffers until the chip is reset: across a restart they
// are memory the next app reuses, shown as noise. Stopped first, and the colour and sync pins
// (those of vga.begin()) driven low: a black screen until the next app starts its picture.
void videoStop() {
  if (!running) return;
  captureEnd();  // it draws on the picture: a restart in the middle of a screenshot stopped the loader
  running->end();
  running = nullptr;
  stoppedAt = esp_clk_rtc_time();
  for (gpio_num_t pin :
       { GPIO_NUM_22, GPIO_NUM_21, GPIO_NUM_19, GPIO_NUM_18, GPIO_NUM_5, GPIO_NUM_4, GPIO_NUM_23, GPIO_NUM_15 }) {
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_set_level(pin, 0);
  }
}

fabgl::VGAController Screen::vga;

void Screen::begin(fabgl::PS2Controller * p, VideoMode m, int centerX, int centerY) {
  ps2 = p;
  vga.begin();
  running = &vga;
  captureBegin(&vga);  // Print Screen saves the picture (capture.h)
  setMode(m, centerX, centerY);
}

// What the next start of the app shows at once. The CRC tells it from what the memory has at power on
static const uint32_t KEPT = 0x53435231;
static RTC_NOINIT_ATTR struct KeptScreen {
  uint32_t magic;
  int32_t video, centerX, centerY, sync, lang, theme, membrane, keyboard;
  uint32_t freeKB, totalKB;
  char board[24];
  Screen::WifiSteps wifi;
  uint32_t crc;
} kept;
static int black = 0;

int Screen::blackMs() { return black; }

void Screen::keep(Config const & c) {
  kept.magic = 0;
  if (c.videoAuto || c.videoTry >= 0) return;  // the mode is still to be chosen
  SdSpace s = sdSpaceKnown();
  memset(&kept, 0, sizeof(kept));
  kept.video = c.video;
  kept.centerX = c.centerX;
  kept.centerY = c.centerY;
  kept.sync = c.compositeSync;
  kept.lang = c.lang;
  kept.theme = c.theme;
  kept.membrane = membrane;
  kept.keyboard = keyboard;
  kept.freeKB = (uint32_t)(s.free / 1024);
  kept.totalKB = (uint32_t)(s.total / 1024);
  strlcpy(kept.board, board.c_str(), sizeof(kept.board));
  kept.wifi = wifi;
  kept.magic = KEPT;
  kept.crc = crc32Update(0, &kept, offsetof(KeptScreen, crc));
}

bool Screen::resume(fabgl::PS2Controller * p) {
  bool good = kept.magic == KEPT && kept.crc == crc32Update(0, &kept, offsetof(KeptScreen, crc));
  kept.magic = 0;  // once: if it does not get to the end, the next start is a usual one
  if (!good) return false;
  lang = (Lang)kept.lang;
  setTheme(kept.theme);
  membrane = kept.membrane;
  keyboard = kept.keyboard;
  board = kept.board;
  wifi = kept.wifi;
  sdSpaceKnow({ (uint64_t)kept.freeKB * 1024, (uint64_t)kept.totalKB * 1024 });
  videoCompositeSync(kept.sync);
  begin(p, (VideoMode)kept.video, kept.centerX, kept.centerY);
  black = (int)((esp_clk_rtc_time() - stoppedAt) / 1000);
  return true;
}

bool Screen::setMode(VideoMode m, int centerX, int centerY) {
  mode = m;
  crtShown = isCrtMode(m);
  fabgl::VGABaseController::compositeSync = compositeSync && crtShown;  // patches/fabgl-composite-sync.patch
  int col, row;
  place(centerX, centerY, col, row);
  fabgl::VGABaseController::viewPortCol = col;  // patches/fabgl-viewport-position.patch
  fabgl::VGABaseController::viewPortRow = row;
  // in the memory of the mode before, with what it lacks (patches/fabgl-without-freeing-buffers.patch)
  bool paused = capturePause();
  vga.setResolution(VIDEO_SIGNAL[m].modeline, VIDEO_SIGNAL[m].w, VIDEO_SIGNAL[m].h);
  captureResume(paused);
  clear();
  int lines = vga.getViewPortHeight();
  if (lines < VIDEO_SIGNAL[m].h) LOG("video: memory for %d lines of %d", lines, VIDEO_SIGNAL[m].h);
  return lines >= VIDEO_SIGNAL[m].h;
}

// In the CRT modes center_x / center_y move the 320x240 layout over the 384x288 points of the signal.
// The frame buffer is not bigger for that (it was 352x272, 18 KB more): it is the view port of FabGL
// that moves, to any row and in steps of 4 columns, and the layout the 0 to 3 columns left inside it.
void Screen::place(int centerX, int centerY, int & col, int & row) {
  ox = oy = 0;
  col = row = -1;  // the other modes: in the middle
  captureColumns(0, 0);
  if (!isCrtMode(mode)) return;
  int left = (CRT_WIDTH - 320) / 2 + centerX, top = (CRT_HEIGHT - 240) / 2 + centerY;
  col = left & ~3;
  ox = left - col;
  row = top;
  captureColumns(ox, 320);  // a screenshot is the layout, without those columns
}

void Screen::setOrigin(int centerX, int centerY) {
  int col, row;
  place(centerX, centerY, col, row);
  if (col >= 0) vga.moveViewPort(col, row);
}

void Screen::clear() {
  statsFramed = false;
  fill(0, 0, vga.getViewPortWidth(), vga.getViewPortHeight(), BLACK);
}

static uint8_t rawPixel(fabgl::VGAController & vga, RGB888 c) {
  c = ink(c);
  return vga.createRawPixel(RGB222(c.R >> 6, c.G >> 6, c.B >> 6));
}

void Screen::fill(int x, int y, int w, int h, RGB888 color) {
  int right = std::min(x + w, vga.getViewPortWidth()), bottom = std::min(y + h, vga.getViewPortHeight());
  x = std::max(x, 0);
  y = std::max(y, 0);
  if (x >= right) return;
  uint8_t raw = rawPixel(vga, color);
  // in a word of 4 pixels, all of them the same, their order does not matter
  int first = std::min((x + 3) & ~3, right), last = std::max(first, right & ~3);
  for (; y < bottom; ++y) {
    uint8_t * line = vga.getScanline(y);
    for (int i = x; i < first; ++i) line[i ^ 2] = raw;
    memset(line + first, raw, last - first);
    for (int i = last; i < right; ++i) line[i ^ 2] = raw;
  }
}

void Screen::write(int x, int y, std::string const & s, RGB888 color, bool small, RGB888 const * back) {
  fabgl::FontInfo const & font = small ? fabgl::FONT_6x10 : fabgl::FONT_8x13;
  uint8_t fg = rawPixel(vga, color), bg = back ? rawPixel(vga, *back) : 0;
  int width = vga.getViewPortWidth();
  for (int row = 0; row < font.height; ++row) {
    uint8_t * line = lineAt(y + row);
    if (!line) continue;
    int at = ox + x;
    for (char c : s) {
      uint8_t bits = font.data[(uint8_t)c * font.height + row];
      for (int i = 0; i < font.width; ++i, ++at, bits <<= 1) {
        if (at < 0 || at >= width) continue;
        if (bits & 0x80)
          line[at ^ 2] = fg;  // pixels go in pairs swapped
        else if (back)
          line[at ^ 2] = bg;
      }
    }
  }
}

// The arrows and signs in the names of buttons (PAD_ARROW_*, PAD_CROSS...): the fonts have none, they are
// drawn in their cell. t: in the codepage of the fonts
void Screen::signs(int x, int y, std::string const & t, RGB888 color, bool small) {
  // 7x7, from PAD_CROSS on: one more column than a small letter, over the space after it
  static const uint8_t SIGNS[][7] = {
    { 0x41, 0x22, 0x14, 0x08, 0x14, 0x22, 0x41 }, { 0x1C, 0x22, 0x41, 0x41, 0x41, 0x22, 0x1C },
    { 0x7F, 0x41, 0x41, 0x41, 0x41, 0x41, 0x7F }, { 0x08, 0x08, 0x14, 0x14, 0x22, 0x22, 0x7F },
    { 0x00, 0x7F, 0x00, 0x7F, 0x00, 0x7F, 0x00 }, { 0x7C, 0x44, 0x5F, 0x55, 0x7D, 0x11, 0x1F },
    { 0x08, 0x49, 0x2A, 0x00, 0x00, 0x00, 0x00 },
  };
  int w = small ? 6 : 8, h = small ? 10 : 13;
  for (size_t i = 0; i < t.size(); ++i) {
    int dir = (unsigned char)t[i];
    if (!padSign(t[i])) continue;
    if (dir > 4) {
      const uint8_t * sign = SIGNS[dir <= 8 ? dir - 5 : dir == 14 ? 6 : dir - 7];
      int left = x + (int)i * w, top = y + h / 2 - 4;
      for (int r = 0; r < 7; ++r)
        for (int c = 0; c < 7; ++c)
          if (sign[r] >> (6 - c) & 1) box(left + c, top + r, 1, 1, color, color, 0);
      continue;
    }
    int cx = x + (int)i * w + w / 2 - 1, cy = y + h / 2 - 1;
    for (int k = 0; k < 3; ++k) {
      if (dir == 1) box(cx - k, cy - 1 + k, 2 * k + 1, 1, color, color, 0);  // up
      if (dir == 2) box(cx - k, cy + 1 - k, 2 * k + 1, 1, color, color, 0);  // down
      if (dir == 3) box(cx - 1 + k, cy - k, 1, 2 * k + 1, color, color, 0);  // left
      if (dir == 4) box(cx + 1 - k, cy - k, 1, 2 * k + 1, color, color, 0);  // right
    }
  }
}

void Screen::keysRow(std::vector<KeyCell> cells) {
  placeKeys(cells);
  box(0, 199, 320, 14, BLACK, BLACK, 0);
  for (auto const & c : cells) {
    text(c.x, 201, c.key, CYAN, true);
    text(c.labelX, 201, c.label, GREY, true);
  }
}

void Screen::text(int x, int y, std::string const & s, RGB888 color, bool small) {
  std::string t = latin1(s);
  bool marks = false;
  for (char & c : t)
    if (padSign(c)) marks = true;
  std::string shown = t;
  if (marks)
    for (char & c : shown)
      if (padSign(c)) c = ' ';
  write(x, y, shown, color, small);
  if (marks) signs(x, y, t, color, small);
}

void Screen::strip(int x, int y, int w, std::string const & utf8, int shift, RGB888 color, RGB888 background,
                   bool small) {
  // one byte a row, glyphs in character order
  fabgl::FontInfo const & font = small ? fabgl::FONT_6x10 : fabgl::FONT_8x13;
  std::string s = latin1(utf8);
  int period = s.size() * font.width;
  if (!period) return;
  uint8_t fg = rawPixel(vga, color), bg = rawPixel(vga, background);
  for (int row = 0; row < font.height; ++row) {
    uint8_t * line = lineAt(y + row);
    for (int i = 0; line && i < w; ++i) {
      int p = ((shift + i) % period + period) % period;
      uint8_t bits = font.data[(uint8_t)s[p / font.width] * font.height + row];
      line[(ox + x + i) ^ 2] = bits & (0x80 >> (p % font.width)) ? fg : bg;  // pixels go in pairs swapped
    }
  }
}

void Screen::line(int x, int y, int chars, std::string const & s, RGB888 color, bool small, RGB888 back) {
  std::string t = latin1(s);
  if ((int)t.size() > chars) t.resize(chars);
  int left = (chars - (int)t.size()) / 2;
  t = std::string(left, ' ') + t + std::string(chars - left - t.size(), ' ');
  std::string marked = t;
  for (char & c : t)
    if (padSign(c)) c = ' ';
  write(x, y, t, color, small, &back);
  if (marked != t) signs(x, y, marked, color, small);
}

void Screen::centered(int cx, int y, std::string const & s, RGB888 color, bool small) {
  text(cx - (int)latin1(s).size() * (small ? 6 : 8) / 2, y, s, color, small);
}

void Screen::box(int x, int y, int w, int h, RGB888 inside, RGB888 border, int thickness) {
  x += ox;
  y += oy;
  int t = thickness;
  if (t > 0) {
    fill(x, y, w, t, border);
    fill(x, y + h - t, w, t, border);
    fill(x, y + t, t, h - 2 * t, border);
    fill(x + w - t, y + t, t, h - 2 * t, border);
  }
  fill(x + t, y + t, w - 2 * t, h - 2 * t, inside);
}

void Screen::roundBox(int x, int y, int w, int h, RGB888 frame) {
  box(x + 1, y, w - 2, h, frame, frame, 0);
  box(x, y + 1, w, h - 2, frame, frame, 0);
  box(x + 1, y + 1, w - 2, h - 2, PANEL, PANEL, 0);
}

void Screen::band(int y, int h, RGB888 color) { fill(0, oy + y, vga.getViewPortWidth(), h, color); }

void Screen::behind(Card const & c, int x, int y, int w, int h) {
  // a rectangle with nothing in it is a line for FabGL
  auto part = [&](int x1, int y1, int x2, int y2, RGB888 color) {
    x1 = std::max(x1, x);
    y1 = std::max(y1, y);
    x2 = std::min(x2, x + w);
    y2 = std::min(y2, y + h);
    if (x1 < x2 && y1 < y2) box(x1, y1, x2 - x1, y2 - y1, color, color, 0);
  };
  int t = c.thickness, right = c.x + c.w, bottom = c.y + c.h;
  part(c.x, c.y, right, c.y + t, c.border);
  part(c.x, bottom - t, right, bottom, c.border);
  part(c.x, c.y + t, c.x + t, bottom - t, c.border);
  part(right - t, c.y + t, right, bottom - t, c.border);
  part(c.x + t, c.y + t, right - t, bottom - t, c.fill);
}

void Screen::rowText(Card const & c, int y, int h, std::string const & s, RGB888 color, bool small) {
  int chars = latin1(s).size(), w = chars * (small ? 6 : 8), tall = small ? 10 : 13, middle = c.x + c.w / 2,
      x = middle - w / 2;
  if (!chars || x < c.x + c.thickness || x + w > c.x + c.w - c.thickness) {  // over the border
    behind(c, c.x, y, c.w, h);
    if (chars) centered(middle, y, s, color, small);
    return;
  }
  behind(c, c.x, y, x - c.x, h);
  behind(c, x + w, y, c.x + c.w - x - w, h);
  behind(c, x, y + tall, w, h - tall);
  line(x, y, chars, s, color, small, c.fill);
}

void Screen::field(int x, int y, int w, std::string const & s, RGB888 color, RGB888 back) {
  int chars = std::min<int>(latin1(s).size(), w / 6);
  if (chars) line(x, y, chars, s, color, true, back);
  if (w > chars * 6) box(x + chars * 6, y, w - chars * 6, 10, back, back, 0);
}

void Screen::image(int x, int y, Image const & img, bool opaque, int scale, Card const * under) {
  if (!img.data) return;
  uint8_t raw[64];  // RGB222 -> signal byte
  for (int i = 0; i < 64; ++i) raw[i] = rawPixel(vga, RGB888((i & 3) * 85, (i >> 2 & 3) * 85, (i >> 4 & 3) * 85));
  uint8_t fill = under ? rawPixel(vga, under->fill) : raw[0], border = under ? rawPixel(vga, under->border) : raw[0];
  // the columns that are over the fill of the card, not over its border
  int from = under ? under->x + under->thickness - x : 0, to = under ? from + under->w - 2 * under->thickness : img.w;
  Pixels p(img);
  for (int row = 0; row < img.h; ++row) {
    for (int col = 0; col < img.w; ++col) {
      uint8_t v;
      if (!p.next(v)) return;
      if (!(v >> 6) && !opaque) continue;  // alpha 0: transparent
      uint8_t px = v >> 6 ? raw[v & 63] : col >= from && col < to ? fill : border;
      for (int dy = 0; dy < scale; ++dy) {
        uint8_t * line = lineAt(y + row * scale + dy);
        for (int dx = 0; line && dx < scale; ++dx) line[(ox + x + col * scale + dx) ^ 2] = px;
      }
    }
  }
}

// dir: 0 left, 1 right, 2 up, 3 down
void Screen::triangle(int cx, int cy, int dir, RGB888 color) {
  for (int i = 0; i < 5; ++i) {
    int o = (dir == 0 || dir == 2) ? i - 2 : 2 - i;
    if (dir < 2)
      box(cx + o, cy - i, 1, 2 * i + 1, color, color, 0);
    else
      box(cx - i, cy + o, 2 * i + 1, 1, color, color, 0);
  }
}

// loader version (version.txt), in the bottom right corner
void Screen::version() {
  std::string v = std::string("v") + esp_ota_get_app_description()->version;
  text(318 - v.size() * 6, 229, v, GREY, true);
}

void Screen::header(std::string const & right, RGB888 color) {
  band(0, 22, theme->bar);
  band(22, 1, theme->barLine);
  // a cartridge: the label in the colour of the bar, the pins below
  RGB888 c = theme->accent;
  box(6, 4, 14, 11, c, c, 0);
  box(8, 6, 10, 5, theme->bar, theme->bar, 0);
  box(9, 15, 8, 3, c, c, 0);
  for (int i = 0; i < 4; ++i) box(10 + i * 2, 16, 1, 2, theme->bar, theme->bar, 0);
  text(26, 5, "EMU", c);
  text(54, 5, "LOADER", theme->text);
  text(106, 7, "ESP32", theme->sub, true);
  // at the right, up to 29 small characters; the stripes of the theme where they leave room
  std::string r = latin1(right);
  if (r.size() > 29) r = r.substr(0, 28) + "~";
  int rx = 314 - (int)r.size() * 6;
  if (rx >= 190)
    for (int i = 0; i < theme->stripeCount; ++i)
      for (int j = 0; j < 16; ++j)
        box(142 + i * 7 + (theme->diagonal ? 15 - j : 0), 3 + j, 5, 1, theme->stripes[i], theme->stripes[i], 0);
  write(rx, 7, r, color, true);  // already in the codepage of the fonts
}

void Screen::smallLogo(int x, int y, RGB888 back, RGB888 name) {
  RGB888 c = theme->accent;
  box(x, y, 26, 20, c, c, 0);
  box(x + 4, y + 4, 18, 9, back, back, 0);
  box(x + 4, y + 20, 18, 7, c, c, 0);
  for (int i = 0; i < 4; ++i) box(x + 6 + i * 4, y + 23, 2, 4, back, back, 0);
  text(x + 34, y, "EMU", c);
  text(x + 34, y + 14, "LOADER", name);
}

std::vector<uint8_t> Screen::bigLogo(int & w, int & h) {
  w = 222;
  h = 28;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < (size_t)(w * h + 2048)) return {};  // no room for it
  std::vector<uint8_t> px(w * h, 0);
  auto code = [](RGB888 c) {
    c = ink(c);
    return (uint8_t)(0xC0 | c.R >> 6 | (c.G >> 6) << 2 | (c.B >> 6) << 4);
  };
  auto fill = [&](int x, int y, int fw, int fh, uint8_t v) {
    for (int j = y; j < y + fh && j < h; ++j)
      for (int i = x; i < x + fw && i < w; ++i) px[j * w + i] = v;
  };
  // text of a font, `scale` pixels a dot
  auto write = [&](int x, int y, const char * s, fabgl::FontInfo const & f, int scale, uint8_t v) {
    for (int n = 0; s[n]; ++n)
      for (int r = 0; r < f.height; ++r) {
        uint8_t bits = f.data[(uint8_t)s[n] * f.height + r];
        for (int c = 0; c < f.width; ++c)
          if (bits & (0x80 >> c)) fill(x + (n * f.width + c) * scale, y + r * scale, scale, scale, v);
      }
  };
  uint8_t accent = code(theme->accent);
  // the cartridge: body with its label cut out, and the pins under it
  fill(0, 0, 26, 20, accent);
  fill(4, 4, 18, 9, 0);
  fill(4, 20, 18, 7, accent);
  for (int i = 0; i < 4; ++i) fill(6 + i * 4, 23, 2, 4, 0);
  write(32, 1, "EMU", fabgl::FONT_8x13, 2, accent);
  write(90, 1, "LOADER", fabgl::FONT_8x13, 2, code(theme->text));
  write(192, 15, "ESP32", fabgl::FONT_6x10, 1, code(theme->sub));
  return px;
}

void Screen::pixels(int x, int y, int w, int h, const uint8_t * px, bool opaque) {
  uint8_t raw[64];
  for (int i = 0; i < 64; ++i) raw[i] = vga.createRawPixel(RGB222(i & 3, i >> 2 & 3, i >> 4 & 3));
  RGB888 b = ink(BLACK);
  uint8_t back = vga.createRawPixel(RGB222(b.R >> 6, b.G >> 6, b.B >> 6));
  for (int row = 0; row < h; ++row) {
    uint8_t * line = lineAt(y + row);
    for (int col = 0; line && col < w; ++col) {
      uint8_t v = px[row * w + col];
      if (v >> 6)
        line[(ox + x + col) ^ 2] = raw[v & 63];
      else if (opaque)
        line[(ox + x + col) ^ 2] = back;
    }
  }
}

void Screen::panel() { box(20, 70, 280, 110, PANEL, SELLINE, 2); }

void Screen::fitted(int y, std::string const & s, RGB888 color) { centered(160, y, s, color, latin1(s).size() > 33); }

void Screen::checkbox(int x, int y, bool on, bool usable) {
  box(x, y, 10, 10, BLACK, usable ? WHITE : GREY);
  if (on) box(x + 2, y + 2, 6, 6, GREEN, GREEN, 0);
}

bool Screen::followKeys() {
  if (inputPadLast() == pad && (!pad || inputPadKind() == padKind)) return false;
  pad = inputPadLast();
  padKind = inputPadKind();
  return true;
}

static const int CARD_ROWS = 9;  // inside the icon of the card

bool Screen::followSpace() {
  SdSpace s = sdSpaceKnown();
  SpaceMark now = spaceMark(s.free, s.total, CARD_ROWS);
  if (now == space) return false;
  space = now;
  return true;
}

bool Screen::followMarks() {
  int nowPads = inputPads(), nowTypes = inputPadTypes();
  bool mouse = inputMousePorts() != 0, kb = inputKeyboard();
  if (nowPads == pads && nowTypes == padTypes && mouse == ps2Mouse && kb == keyboard) return followSpace();
  pads = nowPads;
  padTypes = nowTypes;
  ps2Mouse = mouse;
  keyboard = kb;
  followSpace();
  return true;
}

std::string Screen::keys(const char * text) {
  return keyNames(text, membrane, pad ? (padKind ? padKind : PADKIND_DB9) : PADKIND_NONE, keysOn);
}

const char * Screen::tr(Str s) { return keyed(textOf(s, lang)); }

// A text with the key names of the membrane or of a joystick. Most have none and are returned as
// they are; the others are made when asked for and kept in a few slots, the oldest one reused: enough
// for the texts a screen puts together at a time, without a table of every string (some KB with the
// membrane, where the WiFi mode needs them for HTTPS).
const char * Screen::keyed(const char * text) {
  if (!membrane && !pad) return text;
  std::string named = keys(text);
  if (named == text) return text;
  static const int SLOTS = 16;
  static std::string * slot = new std::string[SLOTS];
  static int next = 0;
  std::string & s = slot[next];
  next = (next + 1) % SLOTS;
  s.swap(named);
  return s.c_str();
}

int Screen::wrapped(int y, std::string const & s, RGB888 color, int lines, int chars) {
  std::vector<std::string> rows = wrapText(s, lines, chars);
  for (size_t i = 0; i < rows.size(); ++i) centered(160, y + i * 10, rows[i], color, true);
  return rows.size();
}

void Screen::bar(int x, int y, int w, int h, int percent, int & drawn) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (drawn < 0) {
    box(x, y, w, h, PANEL, DIM);
    drawn = 0;
  }
  // in the colours of the theme: its keys over its panels
  int inner = w - 4, fill = inner * percent / 100;
  if (fill > drawn)
    box(x + 2 + drawn, y + 2, fill - drawn, h - 4, CYAN, CYAN, 0);
  else if (fill < drawn)
    box(x + 2 + fill, y + 2, drawn - fill, h - 4, PANEL, PANEL, 0);
  drawn = fill;
}

void Screen::cardMark(int x, int y, int rows, RGB888 color) {
  box(x, y, 9, CARD_ROWS + 2, PANEL, GREY);
  if (rows > 0) box(x + 1, y + 1 + CARD_ROWS - rows, 7, rows, color, color, 0);
  // the cut corner
  box(x + 7, y, 2, 1, theme->bar, theme->bar, 0);
  box(x + 8, y + 1, 1, 1, theme->bar, theme->bar, 0);
  box(x + 7, y + 1, 1, 1, GREY, GREY, 0);
}

// The marks are over the bar at the foot, over panels and over the lines of lists: inside, they have the colour of the
// panels, the one of the bar too in every theme

// 7x9 joystick: knob, stick and base
void Screen::padMark(int x, int y) {
  box(x + 2, y, 3, 2, CYAN, CYAN, 0);
  box(x + 3, y + 2, 1, 4, GREY, GREY, 0);
  box(x, y + 6, 7, 3, CYAN, CYAN, 0);
  box(x + 5, y + 5, 1, 1, RED, RED, 0);  // fire button
}

// 7x9 mouse: its body, the line between the buttons and the wheel; blue as a Bluetooth keyboard, grey
// as a PS/2 one
void Screen::mouseMark(int x, int y, bool bluetooth) {
  const RGB888 BLUE_MARK(85, 170, 255);
  RGB888 frame = bluetooth ? BLUE_MARK : GREY;
  roundBox(x, y, 7, 9, frame);
  box(x + 3, y + 1, 1, 3, frame, frame, 0);  // between the buttons
  box(x + 1, y + 4, 5, 1, frame, frame, 0);
  box(x + 3, y + 2, 1, 1, WHITE, WHITE, 0);  // the wheel
}

// 10x7 Mega Drive pad: its rounded body, the D-pad at the left and three buttons at the right
void Screen::megaDriveMark(int x, int y) {
  roundBox(x, y, 10, 7, CYAN);
  box(x + 2, y + 3, 3, 1, WHITE, WHITE, 0);
  box(x + 3, y + 2, 1, 3, WHITE, WHITE, 0);
  for (int b = 0; b < 3; ++b) box(x + 5 + b, y + 4 - (b == 1), 1, 1, RED, RED, 0);
}

// 10x7 Bluetooth pad: a body with two grips, the D-pad and the buttons, blue as the other Bluetooth marks
void Screen::btPadMark(int x, int y) {
  const RGB888 BLUE_MARK(85, 170, 255);
  box(x, y, 10, 5, PANEL, BLUE_MARK);
  box(x, y + 5, 3, 2, BLUE_MARK, BLUE_MARK, 0);
  box(x + 7, y + 5, 3, 2, BLUE_MARK, BLUE_MARK, 0);
  box(x + 2, y + 2, 2, 1, WHITE, WHITE, 0);
  box(x + 6, y + 1, 1, 1, WHITE, WHITE, 0);
  box(x + 7, y + 2, 1, 1, WHITE, WHITE, 0);
}

// 12x7 keyboard: frame, two rows of white keys and the space bar. Grey frame, with the rainbow at the
// corner for the membrane of the ZX Spectrum; a Bluetooth one: blue frame
void Screen::keyboardMark(int x, int y, KeyboardKind kind) {
  const RGB888 BLUE_MARK(85, 170, 255);
  RGB888 frame = kind == KB_BLUETOOTH ? BLUE_MARK : GREY;
  box(x, y, 12, 7, PANEL, frame);
  for (int r = 0; r < 2; ++r)
    for (int k = 0; k < 4; ++k) box(x + 2 + k * 2 + r, y + 2 + r * 2, 1, 1, WHITE, WHITE, 0);
  if (kind == KB_MEMBRANE) {
    const RGB888 rainbow[4] = { RED, YELLOW, GREEN, PURE_CYAN };
    for (int i = 0; i < 4; ++i) box(x + 7 + i, y + 5 - (i >= 2), 1, 1, rainbow[i], rainbow[i], 0);
    box(x + 2, y + 5, 4, 1, WHITE, WHITE, 0);  // a short space bar: the stripes take the rest
  } else
    box(x + 3, y + 5, 6, 1, WHITE, WHITE, 0);  // space bar
}

// The waves of WiFi, 9x7
void Screen::wifiSign(int x, int y, RGB888 color) {
  static const uint16_t ROWS[7] = { 0x0FE, 0x101, 0x07C, 0x082, 0x038, 0x000, 0x010 };  // bit 8 is x
  for (int r = 0; r < 7; ++r)
    for (int c = 0; c < 9; ++c)
      if (ROWS[r] >> (8 - c) & 1) box(x + c, y + r, 1, 1, color, color, 0);
}

// The Bluetooth rune, 7x9
void Screen::bluetoothMark(int x, int y, RGB888 color) {
  static const uint8_t ROWS[9] = { 0x08, 0x0C, 0x2A, 0x1C, 0x08, 0x1C, 0x2A, 0x0C, 0x08 };  // bit 6 is x
  for (int r = 0; r < 9; ++r)
    for (int c = 0; c < 7; ++c)
      if (ROWS[r] >> (6 - c) & 1) box(x + c, y + r, 1, 1, color, color, 0);
}

// 11x6 battery: frame, tip, fill in steps of 10 %
void Screen::batteryMark(int x, int y, int percent) {
  RGB888 c = percent <= 20 ? RED : percent <= 40 ? AMBER : GREEN;
  box(x, y, 10, 6, PANEL, GREY);
  box(x + 10, y + 2, 1, 2, GREY, GREY, 0);
  int w = (percent * 8 + 50) / 100;
  if (w > 0) box(x + 1, y + 1, w, 4, c, c, 0);
}

// 8x8 marks of a state: tick (done), dots (under way), clock (waiting), cross (failed)
void Screen::stateMark(int x, int y, int state) {
  if (state == STEP_DONE) {
    static const int TICK[][2] = { { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 5 }, { 4, 4 }, { 5, 3 }, { 6, 2 }, { 7, 1 } };
    for (auto const & p : TICK) box(x + p[0], y + p[1], 1, 2, GREEN, GREEN, 0);
  } else if (state == STEP_WORKING) {
    box(x, y + 3, 2, 2, PURE_AMBER, PURE_AMBER, 0);
    box(x + 3, y + 3, 2, 2, PURE_AMBER, PURE_AMBER, 0);
    box(x + 6, y + 3, 2, 2, DIM, DIM, 0);
  } else if (state == STEP_FAILED) {
    for (int i = 0; i < 7; ++i) {
      box(x + i, y + i, 2, 1, RED, RED, 0);
      box(x + 6 - i, y + i, 2, 1, RED, RED, 0);
    }
  } else {
    box(x, y, 8, 8, PANEL, DIM);
    box(x + 3, y + 2, 1, 3, DIM, DIM, 0);
    box(x + 4, y + 4, 2, 1, DIM, DIM, 0);
  }
}

void Screen::wifiFor(Config const & c) {
  wifi = WifiSteps();
  if (!c.wifiAccessPoint) strlcpy(wifi.ssid, c.wifiSsid.c_str(), sizeof(wifi.ssid));
  wifi.ftp = c.ftp;
}

void Screen::wifiStep(int step, StepState state) {
  wifi.state[step] = state;
  wifiPage(false);
}

void Screen::wifiPage(bool full, bool keys) {
  auto t = [this](NStr s) { return keyed(netTextOf(s, lang)); };
  static const NStr NAME[WifiSteps::COUNT] = { N_START_CARD, N_START_RADIO, N_START_WEB, N_START_FTP, N_START_NETWORK };
  static StepState drawn[WifiSteps::COUNT];
  const int X = 28, W = 264, TOP = 74, STEP = 22;
  if (full) {
    clear();
    header(t(N_TITLE), WHITE);
    centered(160, 44, t(N_STARTING), AMBER);
    box(X, TOP - 10, W, (wifi.ftp ? 5 : 4) * STEP + 14, PANEL, DIM);
    foot();
  }
  if (keys) centered(160, 203, t(N_HELP), GREY, true);
  int y = TOP;
  for (int i = 0; i < WifiSteps::COUNT; ++i) {
    if (i == WifiSteps::FTP && !wifi.ftp) continue;
    StepState s = wifi.state[i];
    if (full || drawn[i] != s) {
      box(X + 2, y - 4, W - 4, 20, PANEL, PANEL, 0);
      stateMark(X + 10, y + 2, s);
      text(X + 26, y, t(NAME[i]), s == STEP_WAITING ? GREY : WHITE);
      std::string value = i == WifiSteps::NETWORK && wifi.ssid[0] ? shorten(latin1(wifi.ssid), 24)
                          : s == STEP_DONE                        ? "OK"
                                                                  : "";
      RGB888 c = s == STEP_DONE ? GREEN : s == STEP_WORKING ? YELLOW : s == STEP_FAILED ? RED : GREY;
      text(X + W - 10 - (int)value.size() * 6, y + 2, utf8(value), c, true);
      drawn[i] = s;
    }
    y += STEP;
  }
}

void Screen::foot() {
  band(214, 26, theme->bar);
  band(214, 1, theme->barLine);
  // left: the board and the video mode
  std::string name = board.empty() ? tr(S_BOARD_SHORT_UNKNOWN) : board;
  text(2, 220, name, WHITE, true);
  text(2, 230, VIDEO_INFO[mode].name, GREY, true);
  // right, against the edge: the marks of what is connected (keyboards: membrane, PS/2, Bluetooth;
  // joysticks; the Bluetooth mark, with how many are connected), and the version under them
  bool kb[3] = { keyboard, membrane, btKeyboard };  // by KeyboardKind
  static const KeyboardKind ORDER[3] = { KB_MEMBRANE, KB_PS2, KB_BLUETOOTH };
  std::string count = btConnected ? std::to_string(btConnected) : "";
  int width = 0;
  for (KeyboardKind k : ORDER) width += kb[k] ? 14 : 0;
  if (ps2Mouse) width += 10;
  if (wifiMark) width += 12;
  // each pad by what it is: a joystick (Atari type) is narrower than a pad
  auto typeOf = [&](int p) { return padTypes >> (4 * p) & 15; };
  for (int p = 0; p < 2; ++p)
    if (pads >> p & 1) width += typeOf(p) == PADTYPE_MEGADRIVE || typeOf(p) == PADTYPE_BLUETOOTH ? 13 : 10;
  if (btMark) width += 7 + (count.empty() ? 0 : 2 + (int)count.size() * 6);
  int x = 318 - width + (btMark ? 0 : 2);  // the last mark ends at the edge, without its gap
  // first, the card: its icon and what is free
  followSpace();
  int cardX = (width ? x : 318) - (width ? 13 : 9);
  // "4.2 GB free", or only the number where the word does not fit
  std::string free = space.text + " " + tr(S_FOOT_FREE);
  auto startOf = [&](std::string const & t) { return cardX - 3 - (int)t.size() * 6; };
  if (startOf(free) < std::max(footLeft, 8 + (int)name.size() * 6)) free = space.text;
  int textX = startOf(free);
  if (!space.text.empty() && textX >= footLeft) {
    RGB888 c = space.level == SpaceMark::FULL ? RED : space.level == SpaceMark::SHORT ? AMBER : CYAN;
    cardMark(cardX, 218, space.rows, c);
    text(textX, 220, free, space.level == SpaceMark::ENOUGH ? GREY : c, true);
  }
  for (KeyboardKind k : ORDER)
    if (kb[k]) {
      keyboardMark(x, 221, k);
      x += 14;
    }
  if (ps2Mouse) {
    mouseMark(x, 220, false);
    x += 10;
  }
  for (int p = 0; p < 2; ++p)
    if (pads >> p & 1) {
      if (typeOf(p) == PADTYPE_MEGADRIVE) {
        megaDriveMark(x, 221);
        x += 13;
      } else if (typeOf(p) == PADTYPE_BLUETOOTH) {
        btPadMark(x, 221);
        x += 13;
      } else {
        padMark(x, 220);
        x += 10;
      }
    }
  if (wifiMark) {
    wifiSign(x, 220, wifiMark == 2 ? CYAN : GREY);
    x += 12;
  }
  if (btMark) {
    // grey: on, nothing connected; cyan with the count: connected; amber: pairing
    RGB888 c = btMark == 2 ? AMBER : btConnected ? CYAN : GREY;
    bluetoothMark(x, 219, c);
    if (!count.empty()) text(x + 9, 220, count, c, true);
  }
  std::string v = std::string("v") + esp_ota_get_app_description()->version;
  text(318 - (int)v.size() * 6, 230, v, GREY, true);
}

// Stack left in four characters at most: "0.4K", "12K"
static std::string stackSize(uint32_t bytes) {
  char t[12];
  if (bytes < 1024)
    snprintf(t, sizeof(t), "0.%uK", (unsigned)(bytes * 10 / 1024));
  else
    snprintf(t, sizeof(t), "%uK", (unsigned)(bytes / 1024));
  return t;
}

// The diagnosis panel: internal memory (free/largest block, lowest), PSRAM, load of each core and the
// two tasks closest to the end of their stack, in amber or red when they run short
void Screen::statsPanel() {
  SysStats s = sysStats();
  const RGB888 LEVEL[3] = { WHITE, AMBER, RED };
  const int W = 158, X = 320 - W - 2, Y = 12;
  if (!statsFramed) box(X, Y, W, 4 * 10 + 5, BLACK, AMBER);
  statsFramed = true;
  // the label of the stacks in the language of the menu (en, es, pt, it, fr)
  static const char * const STACK[] = { "Stk", "Pil", "Pil", "Stk", "Pil" };
  std::string cpu = s.cpu[0] < 0 ? std::string("--") : std::to_string(s.cpu[0]) + "%/" + std::to_string(s.cpu[1]) + "%";
  std::string stacks;
  for (int k = 0; k < 2; ++k)
    if (!s.stackName[k].empty())
      stacks += (k ? " " : "") + s.stackName[k].substr(0, 6) + " " + stackSize(s.stackFree[k]);
  struct Row {
    const char * label;
    std::string value;
    RGB888 color;
  } rows[4] = {
    { "RAM", shortSize(s.ramFree) + "/" + shortSize(s.ramLargest) + " min " + shortSize(s.ramMin), LEVEL[ramLevel(s)] },
    { "PS", s.psram ? shortSize(s.psFree) + "/" + shortSize(s.psLargest) : std::string("-"), s.psram ? WHITE : GREY },
    { "CPU", cpu + "  " + std::to_string(s.mhz) + " MHz", LEVEL[cpuLevel(s)] },
    { STACK[lang < 5 ? lang : 0], stacks, LEVEL[stackLevel(s)] },
  };
  // whole lines with their background, so an update does not flicker
  for (int i = 0; i < 4; ++i) {
    std::string value = latin1(rows[i].value);
    value.resize(21, ' ');
    line(X + 4, Y + 3 + i * 10, 4, std::string(rows[i].label) + std::string(4 - strlen(rows[i].label), ' '), GREY,
         true);
    line(X + 4 + 4 * 6, Y + 3 + i * 10, 21, value, rows[i].color, true);
  }
}
