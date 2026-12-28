// The information screen (I in the menu): the board, its memory, the card, the network and Bluetooth.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_efuse.h"
#include "esp_ota_ops.h"
#include "esp_spi_flash.h"
#include "esp_system.h"
#include "esp_wifi.h"

#include "board.h"
#include "bt.h"
#include "input.h"
#include "layout.h"
#include "net/network.h"
#include "net/wifi.h"
#include "sdcard.h"
#include "stats.h"
#include "ui.h"

static std::string filled(const char * text, ...) {
  char t[48];
  va_list args;
  va_start(args, text);
  vsnprintf(t, sizeof(t), text, args);
  va_end(args);
  return t;
}

// The name of the chip, as esptool calls it, by its package
static const char * chipName(int revision) {
  switch (esp_efuse_get_pkg_ver()) {
  case 0: return revision >= 3 ? "D0WDQ6-V3" : "D0WDQ6";
  case 1: return revision >= 3 ? "D0WD-V3" : "D0WD";
  case 2: return "D2WD";
  case 5: return revision >= 3 ? "PICO-V3" : "PICO-D4";
  case 6: return "PICO-V3-02";
  case 7: return "D0WDR2-V3";
  default: return "ESP32";
  }
}

// Who made the card: the ones usual among the numbers of the SD Association
static const char * cardMaker(int id) {
  static const struct {
    uint8_t id;
    char name[10];
  } MAKER[] = { { 0x02, "Toshiba" },  { 0x03, "SanDisk" }, { 0x1B, "Samsung" },  { 0x1D, "ADATA" },
                { 0x27, "Phison" },   { 0x28, "Lexar" },   { 0x41, "Kingston" }, { 0x74, "Transcend" },
                { 0x9F, "Kingston" }, { 0xAD, "Longsys" } };
  for (auto const & m : MAKER)
    if (m.id == id) return m.name;
  return "SD";
}

void Ui::info(BoardInfo const & b, int emulators, int versions) {
  static const int LEFT = 4, RIGHT = 162, WIDE = 154;
  int x0 = 0, y = 0;
  auto panelOf = [&](int x, int top, int w, int h, Str title) {
    box(x, top, w, h, PANEL, DIM);
    text(x + 5, top + 3, tr(title), CYAN, true);
    x0 = x;
    y = top + 14;
  };
  auto row = [&](const char * label, std::string const & value, RGB888 color) {
    text(x0 + 5, y, label, GREY, true);
    text(x0 + WIDE - 5 - textChars(value) * 6, y, value, color, true);
    y += 10;
  };
  auto draw = [&]() {
    clear();
    header(tr(S_H_INFO), WHITE);
    SysStats s = sysStats();
    static const RGB888 LEVEL[] = { WHITE, AMBER, RED };

    panelOf(LEFT, 27, WIDE, 77, S_I_BOARD);
    text(x0 + 5, y, boardName(b) ? boardName(b) : tr(S_UNKNOWN_BOARD), WHITE, true);
    y += 10;
    row("Chip", filled("%s rev. %d", chipName(b.chipRevision), b.chipRevision), WHITE);
    row("CPU", filled("2 x %d MHz", s.mhz), WHITE);
    row("Flash", filled("%u MB (%06X)", (unsigned)(spi_flash_get_chip_size() >> 20), b.flashId), WHITE);
    row(tr(S_I_KEYBOARD), b.mcpKeyboard ? "ZX (MCP23017)" : b.zxKeyboard ? "ZX" : "PS/2", WHITE);
    row(tr(S_I_VIDEO), VIDEO_INFO[mode].name, WHITE);

    panelOf(LEFT, 107, WIDE, 57, S_I_MEMORY);
    row(("RAM, " + std::string(tr(S_SLOT_FREE))).c_str(), shortSize(s.ramFree), LEVEL[ramLevel(s)]);
    row(tr(S_I_LOWEST), shortSize(s.ramMin), WHITE);
    if (s.psram) {
      row("PSRAM", shortSize(b.psramKB * 1024 + 1024), GREEN);
      row(("PSRAM, " + std::string(tr(S_SLOT_FREE))).c_str(), shortSize(s.psFree), WHITE);
    } else
      row("PSRAM", tr(S_OFF), AMBER);

    panelOf(RIGHT, 27, WIDE, 77, S_I_CARD);
    SdSpace space = sdSpaceKnown();
    SdCard c = sdCard();
    text(x0 + 5, y, std::string(cardMaker(c.maker)) + " " + c.name, WHITE, true);
    std::string made = filled("%02d/%d", c.month, c.year);
    text(x0 + WIDE - 5 - (int)made.size() * 6, y, made, GREY, true);
    y += 10;
    // the volume, and the card as it is sold
    uint32_t sold = (uint32_t)((sdCapacity() + 500000000) / 1000000000);
    row(tr(S_I_SIZE), sizeText(space.total) + (sold ? filled(" (%u GB)", (unsigned)sold) : ""), WHITE);
    uint64_t used = space.total - space.free;
    int percent = space.total ? (int)(used * 100 / space.total) : 0;
    row(tr(S_I_USED), filled("%s (%d%%)", sizeText(used).c_str(), percent), WHITE);
    row(tr(S_I_FREE), sizeText(space.free), GREEN);
    row(c.format, filled("%d MHz, GPIO %d", sdClockKHz() / 1000, sdMisoPin()), WHITE);
    row(tr(S_I_EMULATORS), filled("%d (%d ver.)", emulators, versions), WHITE);
    // how full it is, next to the title
    int bx = x0 + 11 + textChars(tr(S_I_CARD)) * 6, bw = x0 + WIDE - 5 - bx;
    box(bx, 32, bw, 6, PANEL, DIM);
    box(bx + 1, 33, (bw - 2) * percent / 100, 4, percent >= 90 ? RED : CYAN, BLACK, 0);

    panelOf(RIGHT, 107, WIDE, 57, S_I_NETWORK);
    WifiStatus w = wifiStatus();
    wifi_ap_record_t ap;
    if (networkRunning() && w.state == WIFI_CONNECTED && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
      row("WiFi", w.ssid.size() > 19 ? w.ssid.substr(0, 18) + "~" : w.ssid, GREEN);
      row("IP", w.ip, WHITE);
      row(tr(S_I_SIGNAL), filled("%d dBm", ap.rssi), ap.rssi < -80 ? RED : ap.rssi < -67 ? AMBER : GREEN);
      row(tr(S_I_CHANNEL), std::to_string(ap.primary), WHITE);
    } else {
      row("WiFi", tr(S_OFF), GREY);
      text(x0 + 5, y, tr(S_I_WIFI_ONLY), GREY, true);
      y += 10;
      uint8_t m[6];
      esp_read_mac(m, ESP_MAC_WIFI_STA);
      row("MAC", filled("%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]), WHITE);
    }

    // a DB9 adapter answers nothing: it is known once a button of its joystick is pressed
    panelOf(LEFT, 167, WIDE, 58, S_I_INPUTS);
    for (int p = 0; p < 2; ++p) {
      if (p && (b.zxKeyboard || b.mcpKeyboard)) break;  // their pins are the ones of the ZX keyboard
      const char * what = inputPadPorts() >> p & 1     ? "DB9"
                          : inputMousePorts() >> p & 1 ? tr(S_I_MOUSE)
                          : inputPortKeyboard(p)       ? tr(S_I_KEYBOARD)
                                                       : nullptr;
      row(p ? "PS/2 2" : "PS/2 1", what ? what : tr(S_OFF), what ? GREEN : GREY);
    }
    for (int p = 0; p < 2; ++p) {
      int type = inputPadTypes() >> (4 * p) & 15;
      bool db9 = type == PADTYPE_ATARI || type == PADTYPE_MEGADRIVE;
      row(p ? "DB9 2" : "DB9 1",
          !db9                        ? tr(S_I_PRESS)
          : type == PADTYPE_MEGADRIVE ? "Mega Drive"
                                      : "Atari",
          db9 ? GREEN : GREY);
    }

    panelOf(RIGHT, 167, WIDE, 58, S_SEC_BLUETOOTH);
    BtStatus status = bluetoothStatus();
    BtPad list[BT_PADS_MAX];
    int count = bluetoothPads(list);
    std::string state = tr(status == BT_ON ? S_BT_NONE : status == BT_STARTING ? S_BT_STARTING : S_OFF);
    if (status != BT_ON || !count) text(x0 + WIDE - 5 - textChars(state) * 6, 170, state, GREY, true);
    // green and its battery while connected
    for (int i = 0; i < count; ++i) {
      BtPad const & p = list[i];
      std::string name = p.name;
      if (name.size() > 19) name = name.substr(0, 18) + "~";
      bool on = p.seat >= 0;
      text(x0 + 5, y, name, on ? GREEN : GREY, true);
      std::string t = !on ? "-" : p.battery >= 0 ? filled("%d%%", p.battery) : "OK";
      text(x0 + WIDE - 5 - (int)t.size() * 6, y, t, on ? GREEN : GREY, true);
      y += 10;
    }
    version();
  };
  // what is plugged in and out: the first button of a joystick shows it instead of closing the screen
  auto devices = []() {
    int d = inputPadTypes() | inputPadPorts() << 8 | inputMousePorts() << 10 | (int)inputPortKeyboard(0) << 12 |
            (int)inputPortKeyboard(1) << 13;
    return d ^ bluetoothRevision() << 14;
  };
  for (;;) {
    int shown = devices();
    draw();
    bool down = false;
    fabgl::VirtualKey k = fabgl::VK_NONE;
    while (devices() == shown) {
      k = waitKeyOf(ps2->keyboard(), &down, 250);
      if (down && k != fabgl::VK_NONE && devices() == shown) return;
    }
  }
}
