// The Bluetooth devices: pair one, those paired and forget one.
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bt.h"
#include "input.h"
#include "layout.h"
#include "ui.h"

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
