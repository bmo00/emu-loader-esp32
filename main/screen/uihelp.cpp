// The help (F1) and the credits.
#include <new>
#include <stdio.h>

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bt.h"
#include "demo.h"
#include "expand.h"
#include "input.h"
#include "layout.h"
#include "logos.h"
#include "restart.h"
#include "slotstate.h"
#include "ui.h"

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
                { "N", "N", S_H_NUMBERS },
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
      int y = TOP - 3 + i * 9;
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
      y += 15;  // nine rows and three lines under them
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
    y += 12;
    text(RX + 8, y, "H", CYAN, true);
    text(RX + 30, y, tr(S_HV_HIDE), WHITE, true);
    y += 12;
    text(RX + 8, y, "P", CYAN, true);
    text(RX + 30, y, tr(S_HV_PRESET), WHITE, true);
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
