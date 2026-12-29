#include "ui.h"

#include <stdio.h>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "input.h"
#include "layout.h"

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

void Ui::error(Failure const & f) {
  panel();
  if (latin1(tr(f.message)).size() <= 33)
    fitted(88, tr(f.message), RED);
  else
    wrapped(84, tr(f.message), RED);
  wrapped(110, f.detail, WHITE);  // file names over two lines
  centered(160, 150, tr(S_PRESS_KEY), GREY);
}
