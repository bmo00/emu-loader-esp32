// What is drawn and what is pressed: texts, keyboards and pads.
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "binfile.h"
#include "btshare.h"
#include "charset.h"
#include "config.h"
#include "customrom.h"
#include "fingerprint.h"
#include "hid.h"
#include "layout.h"
#include "net_i18n.h"
#include "osk.h"
#include "pad.h"
#include "room.h"
#include "slotstate.h"
#include "starts.h"
#include "store.h"
#include "test.h"
#include "video.h"

void testSpaceMark() {
  const uint64_t MB = 1048576, GB = 1024 * MB;
  CHECK(sizeText(1) == "1 KB" && sizeText(640 * 1024) == "640 KB" && sizeText(MB * 3 / 2) == "1.5 MB");
  CHECK(sizeText(32 * MB) == "32 MB" && sizeText(1023 * MB) == "1023 MB" && sizeText(GB * 119) == "119.0 GB");
  CHECK(kilobytes(16384) == "16 KB" && kilobytes(16385) == "16385 B");
  CHECK(spaceMark(0, 0, 9).text.empty());
  SpaceMark m = spaceMark(8 * GB, 8 * GB, 9);
  CHECK(m.text == "8.0 GB" && m.rows == 9 && m.level == SpaceMark::ENOUGH);
  m = spaceMark(4 * GB, 8 * GB, 9);
  CHECK(m.rows == 5 && m.level == SpaceMark::ENOUGH);
  m = spaceMark(700 * MB, 8 * GB, 9);
  CHECK(m.text == "700 MB" && m.rows == 1 && m.level == SpaceMark::SHORT);
  m = spaceMark(49 * MB, 100 * MB, 9);
  CHECK(m.level == SpaceMark::FULL);
  CHECK(spaceMark(2000 * GB, 2000 * GB, 9).rows == 9 && spaceMark(0, 2000 * GB, 9).rows == 1);
}

void testHid() {
  HidReport a, b, c;
  const uint8_t none[6] = {}, one[6] = { 0, 0x04, 0, 0, 0, 0 }, two[6] = { 0x05, 0x04, 0, 0, 0, 0 },
                roll[6] = { 1, 1, 1, 1, 1, 1 };
  CHECK(hidReport(0, none, 6, a) && a.count == 0);
  CHECK(hidReport(0x02, two, 6, b) && b.count == 2 && b.modifiers == 2);
  CHECK(!hidReport(0, roll, 6, c));
  CHECK(hidReport(0, nullptr, 0, c) && c.count == 0);
  std::string log;
  auto record = [&](uint8_t usage, bool down) {
    char t[8];
    snprintf(t, sizeof(t), "%c%02X ", down ? '+' : '-', usage);
    log += t;
  };
  hidChanges(a, b, record);
  CHECK(log == "+E1 +05 +04 ");  // left shift, 'b', 'a'
  log.clear();
  CHECK(hidReport(0, one, 6, c));
  hidChanges(b, c, record);
  CHECK(log == "-E1 -05 ");  // ups before downs, and 'a' stays down
  log.clear();
  hidChanges(c, c, record);
  CHECK(log.empty());
}

void testBtShare() {
  char kind = 0;
  int index = -1;
  CHECK(btTagKey("42544C0F", kind, index) && kind == 'L' && index == 15);
  CHECK(btTagKey("42544403", kind, index) && kind == 'D' && index == 3);
  CHECK(!btTagKey("534D4952", kind, index) && !btTagKey("42544C0", kind, index) && !btTagKey("bp32", kind, index));
  CHECK(btKeyName('L', 2) == "42544C02" && btKeyName('D', 0) == "42544400");
  // records: seq_nr little endian, then the address (link keys) or addr_type and the address (LE)
  auto make = [](char kind, uint32_t seq, uint8_t last) {
    std::vector<uint8_t> d(kind == 'L' ? BT_LINK_KEY_SIZE : BT_LE_ENTRY_SIZE, 0x5A);
    for (int b = 0; b < 4; ++b) d[b] = seq >> (8 * b);
    int at = kind == 'L' ? 4 : 8;
    const uint8_t a[6] = { 0x98, 0xB6, 0xE9, 0x00, 0x00, last };
    memcpy(&d[at], a, 6);
    BtRecord r;
    CHECK(btRecord(kind, d.data(), d.size(), r));
    return r;
  };
  BtRecord r = make('L', 0x01020304, 7);
  CHECK(r.kind == 'L' && r.seq == 0x01020304 && r.addr[0] == 0x98 && r.addr[5] == 7 && r.data.size() == 32);
  CHECK(make('D', 9, 3).addr[5] == 3);
  std::vector<uint8_t> odd(100);
  CHECK(!btRecord('D', odd.data(), odd.size(), r) && !btRecord('L', odd.data(), 31, r) &&
        !btRecord('X', odd.data(), 32, r));
  // the newest of each kind, one per address, numbered again
  std::vector<BtRecord> all;
  for (int i = 1; i <= 6; ++i) all.push_back(make('L', i * 10, i));
  all.push_back(make('L', 5, 6));  // an older key of pad 6
  all.push_back(make('D', 40, 9));
  std::vector<BtRecord> kept = btKeep(all, 4);
  CHECK(kept.size() == 5);
  CHECK(kept[0].kind == 'L' && kept[0].addr[5] == 6 && kept[0].seq == 4 && kept[0].data[0] == 4);
  CHECK(kept[3].addr[5] == 3 && kept[3].seq == 1);
  CHECK(kept[4].kind == 'D' && kept[4].addr[5] == 9 && kept[4].seq == 1 && kept[4].data[0] == 1);
  CHECK(btWithout(kept, kept[0].addr).size() == 4);
  // MAC text as ESPectrum writes it
  uint8_t a[6];
  CHECK(btMacText(kept[0].addr) == "98:B6:E9:00:00:06");
  CHECK(btMacParse("98:b6:e9:00:00:06", a) && a[0] == 0x98 && a[5] == 6);
  CHECK(!btMacParse("", a) && !btMacParse("98:B6:E9:00:00", a) && !btMacParse("98-B6-E9-00-00-06", a));
  // slots of ESPectrum (joystick 1, joystick 2, keyboard): the pads by pairing order (the order of
  // the loader), a keyboard of the loader in the keyboard slot
  std::string slot[BT_SLOTS] = { "", "98:B6:E9:00:00:05", "", "" };
  btSlots(slot, kept, { "98:B6:E9:00:00:06" }, {},
          { "98:B6:E9:00:00:03", "98:B6:E9:00:00:04", "98:B6:E9:00:00:05", "98:B6:E9:00:00:06" });
  CHECK(slot[0] == "98:B6:E9:00:00:03" && slot[1] == "98:B6:E9:00:00:04" && slot[2] == "98:B6:E9:00:00:06");
  // without an order, newest first; a device no longer there leaves its slot; the keyboard slot is kept
  std::string gone[BT_SLOTS] = { "98:B6:E9:00:00:01", "garbage", "98:b6:e9:00:00:04", "" };
  btSlots(gone, kept, {}, {}, {});
  CHECK(gone[0] == "98:B6:E9:00:00:06" && gone[1] == "98:B6:E9:00:00:05" && gone[2] == "98:B6:E9:00:00:04");
  std::string moved[BT_SLOTS] = { "98:B6:E9:00:00:06", "", "", "" };  // a keyboard found in a joystick slot
  btSlots(moved, kept, { "98:B6:E9:00:00:06" }, {}, { "98:B6:E9:00:00:05", "98:B6:E9:00:00:04" });
  CHECK(moved[0] == "98:B6:E9:00:00:05" && moved[1] == "98:B6:E9:00:00:04" && moved[2] == "98:B6:E9:00:00:06");
  std::string none[BT_SLOTS] = { "", "", "", "" };
  btSlots(none, std::vector<BtRecord>(), {}, {}, {});
  CHECK(none[0].empty() && none[1].empty() && none[2].empty() && none[3].empty());
  // a Wii pad paired here leaves no record (PIN pairing): it still takes a slot
  std::string wii[BT_SLOTS] = { "", "", "", "" };
  btSlots(wii, std::vector<BtRecord>(), {}, {}, { "00:1F:32:00:00:01" });
  CHECK(wii[0] == "00:1F:32:00:00:01" && wii[1].empty() && wii[2].empty() && wii[3].empty());
  // a mouse of the loader goes to the mouse slot, never to a joystick one; a mouse slot no longer
  // there is emptied
  std::string mouse[BT_SLOTS] = { "", "", "", "98:B6:E9:00:00:01" };
  btSlots(mouse, kept, { "98:B6:E9:00:00:06" }, { "98:B6:E9:00:00:03" },
          { "98:B6:E9:00:00:03", "98:B6:E9:00:00:04", "98:B6:E9:00:00:05", "98:B6:E9:00:00:06" });
  CHECK(mouse[0] == "98:B6:E9:00:00:04" && mouse[1] == "98:B6:E9:00:00:05" && mouse[2] == "98:B6:E9:00:00:06" &&
        mouse[3] == "98:B6:E9:00:00:03");
  std::string noMouse[BT_SLOTS] = { "", "", "", "98:B6:E9:00:00:01" };
  btSlots(noMouse, kept, {}, {}, {});
  CHECK(noMouse[3].empty());
  // what 1.5.1 keeps of a device goes with it to its new slot; none for one the loader puts, or an empty slot
  const std::string was[BT_SLOTS] = { "98:B6:E9:00:00:01", "98:B6:E9:00:00:02", "98:B6:E9:00:00:03", "" };
  const std::string now[BT_SLOTS] = { "98:B6:E9:00:00:02", "98:B6:E9:00:00:04", "98:B6:E9:00:00:03", "" };
  std::string id[BT_SLOTS] = { "1:1:one", "2:2:two", "3:3:keys", "lost" };
  btSlotIds(id, was, now);
  CHECK(id[0] == "2:2:two" && id[1].empty() && id[2] == "3:3:keys" && id[3].empty());
}

void testPads() {
  int pad;
  PadButton b;
  // ESPjoy: 0xE2 0x40..0x4B pad 1, 0x4C..0x57 pad 2, in PadButton order
  CHECK(espjoyButton(0x40, pad, b) && pad == 0 && b == PAD_LEFT);
  CHECK(espjoyButton(0x46, pad, b) && pad == 0 && b == PAD_A);
  CHECK(espjoyButton(0x4B, pad, b) && pad == 0 && b == PAD_Z);
  CHECK(espjoyButton(0x4C, pad, b) && pad == 1 && b == PAD_LEFT);
  CHECK(espjoyButton(0x50, pad, b) && pad == 1 && b == PAD_START);
  CHECK(espjoyButton(0x57, pad, b) && pad == 1 && b == PAD_Z);
  CHECK(!espjoyButton(0x3F, pad, b) && !espjoyButton(0x58, pad, b) && !espjoyButton(0x75, pad, b));
  // what each button does on the screens
  const PadKind DB9 = PADKIND_DB9, BT = PADKIND_BLUETOOTH;
  const PadScreen MENU = PADSCREEN_MENU, WIFI = PADSCREEN_WIFI, OTHER = PADSCREEN_OTHER;
  for (PadKind kind : { DB9, BT })
    for (PadScreen s : { MENU, WIFI, OTHER })
      CHECK(padKey(PAD_UP, kind, s) == PADKEY_UP && padKey(PAD_DOWN, kind, s) == PADKEY_DOWN &&
            padKey(PAD_LEFT, kind, s) == PADKEY_LEFT && padKey(PAD_RIGHT, kind, s) == PADKEY_RIGHT);
  // a DB9 joystick (Mega Drive) in the menu: A boot, B nothing (back on the others), MODE WiFi, C screenshot,
  // Z filter, Y Bluetooth, START options; X (over A) nothing
  CHECK(padKey(PAD_A, DB9, MENU) == PADKEY_ENTER && padKey(PAD_B, DB9, MENU) == PADKEY_NONE &&
        padKey(PAD_MODE, DB9, MENU) == PADKEY_WIFI && padKey(PAD_C, DB9, MENU) == PADKEY_SCREENSHOT &&
        padKey(PAD_Z, DB9, MENU) == PADKEY_FILTER && padKey(PAD_Y, DB9, MENU) == PADKEY_BLUETOOTH &&
        padKey(PAD_START, DB9, MENU) == PADKEY_OPTIONS && padKey(PAD_X, DB9, MENU) == PADKEY_NONE);
  // the WiFi mode: A versions (update), B back, MODE networks, C screenshot
  CHECK(padKey(PAD_A, DB9, WIFI) == PADKEY_VERSIONS && padKey(PAD_B, DB9, WIFI) == PADKEY_ESCAPE &&
        padKey(PAD_MODE, DB9, WIFI) == PADKEY_NETWORKS && padKey(PAD_C, DB9, WIFI) == PADKEY_SCREENSHOT &&
        padKey(PAD_Z, DB9, WIFI) == PADKEY_NONE && padKey(PAD_START, DB9, WIFI) == PADKEY_NONE);
  // any other screen: A yes, B back; START and MODE as their keys (the keyboard of the screen uses them)
  CHECK(padKey(PAD_A, DB9, OTHER) == PADKEY_ENTER && padKey(PAD_B, DB9, OTHER) == PADKEY_ESCAPE &&
        padKey(PAD_X, DB9, OTHER) == PADKEY_NONE && padKey(PAD_START, DB9, OTHER) == PADKEY_OPTIONS &&
        padKey(PAD_MODE, DB9, OTHER) == PADKEY_WIFI && padKey(PAD_C, DB9, OTHER) == PADKEY_SCREENSHOT);
  // a Bluetooth pad: X filters in the menu, CAPTURE (Z) takes the screenshot, X and Y answer elsewhere
  CHECK(padKey(PAD_X, BT, MENU) == PADKEY_FILTER && padKey(PAD_Z, BT, MENU) == PADKEY_SCREENSHOT &&
        padKey(PAD_Y, BT, MENU) == PADKEY_BLUETOOTH && padKey(PAD_X, BT, OTHER) == PADKEY_ENTER &&
        padKey(PAD_Y, BT, OTHER) == PADKEY_ESCAPE && padKey(PAD_MODE, BT, WIFI) == PADKEY_NETWORKS);
  // the names the texts give them
  CHECK(std::string(padButtonFor(PADKEY_FILTER, DB9, MENU)) == "Z" &&
        std::string(padButtonFor(PADKEY_FILTER, BT, MENU)) == "X" &&
        std::string(padButtonFor(PADKEY_WIFI, BT, MENU)) == "SELECT" &&
        std::string(padButtonFor(PADKEY_NETWORKS, DB9, WIFI)) == "MODE" &&
        std::string(padButtonFor(PADKEY_ENTER, BT, OTHER)) == "A" &&
        std::string(padButtonFor(PADKEY_SCREENSHOT, BT, MENU)) == "CAPTURE" &&
        std::string(padButtonFor(PADKEY_SCREENSHOT, DB9, MENU)) == "C" &&
        padButtonFor(PADKEY_FILTER, DB9, WIFI) == nullptr);
  CHECK(std::string(padButtonName(PAD_A)) == "A");
  // the Bluetooth pads of a brand do the same as any other, with their own names
  for (int k = PADKIND_XBOX; k < PADKIND_COUNT; ++k)
    for (PadScreen s : { MENU, WIFI, OTHER })
      for (int b = 0; b < PAD_BUTTONS; ++b)
        CHECK(bluetoothKind((PadKind)k) && padKey((PadButton)b, (PadKind)k, s) == padKey((PadButton)b, BT, s));
  CHECK(!bluetoothKind(DB9) && !bluetoothKind(PADKIND_ATARI) && !bluetoothKind(PADKIND_NONE) && bluetoothKind(BT));
  CHECK(padKey(PAD_B, BT, MENU) == PADKEY_NONE && padKey(PAD_B, BT, OTHER) == PADKEY_ESCAPE);
  auto names = [&](PadKind kind) {
    std::string all;
    for (PadKey k : { PADKEY_ENTER, PADKEY_OPTIONS, PADKEY_WIFI, PADKEY_BLUETOOTH, PADKEY_FILTER, PADKEY_SCREENSHOT }) {
      const char * b = padButtonFor(k, kind, MENU);
      all += std::string(b ? b : "none") + " ";
    }
    const char * back = padButtonFor(PADKEY_ESCAPE, kind, OTHER);
    return all + (back ? back : "none");
  };
  CHECK(names(PADKIND_XBOX) == "A " PAD_LINES " " PAD_WINDOWS " Y X SHARE B");
  CHECK(names(PADKIND_NINTENDO) == "A + - Y X CAPTURE B");
  CHECK(names(PADKIND_PS3) == PAD_CROSS " START SELECT " PAD_TRIANGLE " " PAD_SQUARE " none " PAD_CIRCLE);
  CHECK(names(PADKIND_PS4) == PAD_CROSS " " PAD_LINES " SHARE " PAD_TRIANGLE " " PAD_SQUARE " none " PAD_CIRCLE);
  CHECK(names(PADKIND_PS5) == PAD_CROSS " " PAD_LINES " " PAD_RAYS " " PAD_TRIANGLE " " PAD_SQUARE " MUTE " PAD_CIRCLE);
  CHECK(keyNames("N Networks   U Check versions   ESC Back", false, PADKIND_NINTENDO, WIFI) ==
        "- Networks   A Check versions   B Back");
  // Nintendo: the letter printed, not the place; both or none stay as they are
  for (int m = 0; m < 1 << PAD_BUTTONS; ++m) {
    int n = nintendoLetters(m), others = ~(1 << PAD_A | 1 << PAD_B | 1 << PAD_X | 1 << PAD_Y);
    CHECK((n & others) == (m & others) && (n >> PAD_A & 1) == (m >> PAD_B & 1) &&
          (n >> PAD_B & 1) == (m >> PAD_A & 1) && (n >> PAD_X & 1) == (m >> PAD_Y & 1) &&
          (n >> PAD_Y & 1) == (m >> PAD_X & 1));
  }
  // the row of keys: what the menu shows, and the keys of a text
  std::vector<KeyCell> row = menuKeys(LANG_EN, true, PADKIND_NONE);
  CHECK(row.size() == 4 && row[0].key == "ENTER" && row[1].key == "O" && row[2].key == "W" && row[3].key == "EDIT");
  row = menuKeys(LANG_EN, false, PADKIND_PS4);
  CHECK(row[0].key == PAD_CROSS && row[1].key == PAD_LINES && row[2].key == "SHARE" && row[3].key == PAD_TRIANGLE &&
        row[3].label == "Bluetooth");
  row = keysOf("N Networks   U Check versions   ESC Back to menu");
  CHECK(row.size() == 3 && row[1].key == "U" && row[1].label == "Check versions" && row[2].label == "Back to menu");
  placeKeys(row);
  CHECK(row[0].x >= 2 && row[0].labelX == row[0].x + 11 && row[2].labelX + 12 * 6 <= 318);
  // the keys a text names, as the buttons that do them on its screen
  CHECK(keyNames("N Networks   U Check versions   ESC Back", false, DB9, WIFI) ==
        "MODE Networks   A Check versions   B Back");
  CHECK(keyNames("12 new versions: U to see them", false, DB9, WIFI) == "12 new versions: A to see them");
  CHECK(keyNames("Copy them, or W for WiFi", false, BT, MENU) == "Copy them, or SELECT for WiFi" &&
        keyNames("Copy them, or W for WiFi", false, DB9, MENU) == "Copy them, or MODE for WiFi");
  CHECK(keyNames("ENTER Choose   R Search again   ESC Back", false, DB9, OTHER) ==
        "A Choose   START Search again   B Back");
  CHECK(keyNames("ESC: back", true, PADKIND_NONE, OTHER) == "BREAK: back" &&
        keyNames("O loader encontrou: ENTER", false, DB9, OTHER) == "O loader encontrou: A");  // O is a word
  CHECK(keyNames("N Networks", false, PADKIND_NONE, WIFI) == "N Networks");
  // a joystick of Atari type: fire 1 (B) and fire 2 (C), fire 2 with a direction or fire 1
  const PadKind ATARI = PADKIND_ATARI;
  CHECK(padKey(PAD_B, ATARI, MENU) == PADKEY_ENTER && padKey(PAD_C, ATARI, MENU) == PADKEY_OPTIONS &&
        padKey(PAD_B, ATARI, OTHER) == PADKEY_ENTER && padKey(PAD_C, ATARI, OTHER) == PADKEY_ESCAPE &&
        padKey(PAD_B, ATARI, WIFI) == PADKEY_VERSIONS && padKey(PAD_C, ATARI, WIFI) == PADKEY_ESCAPE &&
        padKey(PAD_UP, ATARI, MENU) == PADKEY_UP && padKey(PAD_A, ATARI, MENU) == PADKEY_NONE);
  CHECK(padAtariCombo(PAD_UP, MENU) == PADKEY_WIFI && padAtariCombo(PAD_DOWN, MENU) == PADKEY_VIDEO &&
        padAtariCombo(PAD_LEFT, MENU) == PADKEY_FILTER && padAtariCombo(PAD_RIGHT, MENU) == PADKEY_BLUETOOTH &&
        padAtariCombo(PAD_B, OTHER) == PADKEY_SCREENSHOT && padAtariCombo(PAD_UP, WIFI) == PADKEY_NETWORKS &&
        padAtariCombo(PAD_UP, OTHER) == PADKEY_NONE);
  CHECK(std::string(padButtonFor(PADKEY_ENTER, ATARI, MENU)) == "1" &&
        std::string(padButtonFor(PADKEY_OPTIONS, ATARI, MENU)) == "2" &&
        std::string(padButtonFor(PADKEY_WIFI, ATARI, MENU)) == "2+" PAD_ARROW_UP &&
        std::string(padButtonFor(PADKEY_SCREENSHOT, ATARI, MENU)) == "2+1" &&
        padButtonFor(PADKEY_FILTER, ATARI, OTHER) == nullptr);
  CHECK(keyNames("N Networks   U Check versions   ESC Back", false, ATARI, WIFI) ==
        "2+" PAD_ARROW_UP " Networks   1 Check versions   2 Back");
  // Bluetooth pads (Bluepad32 values): D-pad, the left stick past half its travel, buttons
  auto bit = [](PadButton b) { return (uint16_t)(1 << b); };
  CHECK(btPadMask(0, 0, 0, 0, 0) == 0);
  CHECK(btPadMask(1, 0, 0, 0, 0) == bit(PAD_UP) && btPadMask(2, 0, 0, 0, 0) == bit(PAD_DOWN));
  CHECK(btPadMask(4, 0, 0, 0, 0) == bit(PAD_RIGHT) && btPadMask(8, 0, 0, 0, 0) == bit(PAD_LEFT));
  CHECK(btPadMask(0, 0, 0, -400, 0) == bit(PAD_LEFT) && btPadMask(0, 0, 0, 400, 0) == bit(PAD_RIGHT));
  CHECK(btPadMask(0, 0, 0, 0, -400) == bit(PAD_UP) && btPadMask(0, 0, 0, 0, 400) == bit(PAD_DOWN));
  CHECK(btPadMask(0, 0, 0, 200, -200) == 0);  // a stick that does not rest at the centre
  CHECK(btPadMask(0, 1, 0, 0, 0) == bit(PAD_A) && btPadMask(0, 2, 0, 0, 0) == bit(PAD_B));
  CHECK(btPadMask(0, 4, 0, 0, 0) == bit(PAD_X) && btPadMask(0, 8, 0, 0, 0) == bit(PAD_Y));
  CHECK(btPadMask(0, 0x30, 1, 0, 0) == 0);  // shoulder buttons and the system button: nothing
  CHECK(btPadMask(0, 0, 2, 0, 0) == bit(PAD_MODE) && btPadMask(0, 0, 4, 0, 0) == bit(PAD_START) &&
        btPadMask(0, 0, 8, 0, 0) == bit(PAD_Z));
  CHECK(btPadMask(5, 3, 0, 0, 0) == (bit(PAD_UP) | bit(PAD_RIGHT) | bit(PAD_A) | bit(PAD_B)));
}

// Every text fits its place on the screen, in every language and with every keyboard: what was
// checked by eye on the previews. Widths in characters of the small font (6 pixels) unless said.
void testCharset() {
  CHECK(latin1("Año: café") == "A\xF1o: caf\xE9" && utf8(latin1("Año: café ¿Ü?")) == "Año: café ¿Ü?");
  CHECK(latin1("“Jet” ‘Set’ – Willy… €") == "\"Jet\" 'Set' - Willy. E");
  CHECK(latin1("Łódź Dvořák ŒÿĀſ") == "L\xF3"
                                      "dz Dvor\xE1k O\xFF"
                                      "As");
  CHECK(latin1("cafe\u0301 n\u0303 A\u030A x\u0301") == "caf\xE9 \xF1 \xC5 x");  // accents apart
  CHECK(latin1("\u0301x") == "x");
  CHECK(latin1("Очень длинное имя, Щука и ЁЖ") == "Ochen dlinnoe imya, Shchuka i YoZh");  // Cyrillic
  CHECK(latin1("ПРОБА Їжак, ґ Ђ") == "PROBA Yizhak, g ?");
  CHECK(shorten("ESPectrum beta1", 14) == "ESPectr~ beta1" && shorten("1.4.15", 6) == "1.4.15");
  CHECK(shorten("1.4.14.pr12", 10) == "1.4.1~pr12" && shorten("abc", 1) == "~" && shorten("abc", 0).empty());
  CHECK(latin1("ゼビ 😀!") == "?? ?!");  // one mark a letter
  CHECK(latin1("a\xFF"
               "b\xC3") == "a?b?" &&
        latin1("\xE3\x82") == "??");  // not UTF-8
  CHECK(utf8Cut("año", 2) == "a" && utf8Cut("año", 3) == "añ" && utf8Cut("año", 9) == "año" && utf8Cut("ñ", 0).empty());
  CHECK(zipName("A\xA4o", false) == "Año" && zipName("Año", false) == "Año" && zipName("a.bin", false) == "a.bin");
}

void testTextWidths() {
  int bad = 0;  // the texts that do not fit, all of them listed
  auto fits = [&](const char * what, Lang l, std::string const & text, int chars) {
    if (textChars(text) <= chars) return;
    printf("  too long (%d > %d) %s [%s]: %s\n", textChars(text), chars, what, LANG_CODE[l], text.c_str());
    ++bad;
  };
  auto fill = [](const char * format, const char * value) {
    std::string s = format;
    size_t at = s.find('%');
    if (at != std::string::npos) s.replace(at, 2, value);
    return s;
  };
  for (int li = 0; li < LANG_COUNT; ++li) {
    Lang l = (Lang)li;
    // rows of keys, of the menu and of the WiFi mode, with every device
    for (int k = 0; k < 2 * PADKIND_COUNT; ++k) {
      PadKind pad = (PadKind)(k / 2);
      std::vector<KeyCell> rows[] = { menuKeys(l, k & 1, pad),
                                      keysOf(keyNames(netTextOf(N_HELP, l), k & 1, pad, PADSCREEN_WIFI)) };
      for (auto & row : rows) {
        int width = placeKeys(row) + KEYS_GAP * ((int)row.size() - 1);
        if (width <= KEYS_ROOM) continue;
        printf("  row of keys too wide (%d) [%s] keyboard %d\n", width, LANG_CODE[l], k);
        ++bad;
      }
    }
    // big font (8 pixels, 40 characters): titles and the countdown in place of the subtitle
    for (Str s : { S_SELECT, S_OPTIONS, S_KEYS, S_VIDEO_TITLE }) fits("title", l, textOf(s, l), 40);
    fits("countdown", l, fill(textOf(S_AUTOBOOT, l), "30"), 40);
    // menu without emulator images: centred where the cards go (320 pixels)
    fits("no images", l, textOf(S_NO_BIN, l), 38);
    fits("no images hint", l, textOf(S_NO_BIN_HINT, l), 52);
    // the line of the key in the help of the versions, and what the menu says about the presets in two lines
    fits("help line", l, textOf(S_HV_PRESET, l), 41);
    for (Str s : { S_PRESET_NONE, S_PRESET_GONE, S_PRESET_BAD }) fits("notice", l, textOf(s, l), 80);
    fits("title", l, textOf(S_PRESETS, l), 40);
    // options, from x 106: checkboxes, their text from x 122 to 318; values, right-aligned at 312 (the
    // longest one of the row, "< ... >" while the picture moves), with a space before
    // the integrations scroll, with a bar at the right: up to x 304
    for (Str s : { S_SHORT_SYNC, S_SHORT_AUDIO_ON, S_SHORT_JOYSYNC, S_BT_SHARE, S_SHORT_BOARD_SYNC, S_SHORT_STARTMSG,
                   S_SHORT_RSTOFF })
      fits("integration", l, textOf(s, l), (304 - 122) / 6);
    fits("integration", l, std::string(textOf(S_SHORT_AUDIO_IN, l)) + " GPIO 34", (302 - 106) / 6);
    for (Str s : { S_SEC_VIDEO, S_GROUP_AUDIO, S_GROUP_PADS, S_GROUP_BOARD, S_GROUP_ROMS })
      fits("group", l, textOf(s, l), 28);
    for (Str s : { S_SHORT_LOG, S_SHORT_CSYNC, S_SHORT_VERIFY, S_SHORT_FTP, S_SHORT_LOADER_OFFER, S_SHORT_UPDATE_CHECK,
                   S_SHORT_DB_UPDATE, S_SHORT_PRERELEASES })
      fits("option", l, textOf(s, l), (318 - 122) / 6);
    std::string off = textOf(S_OFF, l);
    struct {
      Str label;
      std::string value;
    } rows[] = { { S_OPT_AUTOBOOT, textChars(off) > 4 ? off : std::string("30 s") },
                 { S_OPT_SAVER, fill(textOf(S_MINUTES, l), "60") },
                 { S_SHORT_SCAN, "10 s" },
                 { S_SHORT_CENTER_X, "< -16 >" },
                 { S_SHORT_CENTER_Y, "< -16 >" } };
    for (auto const & r : rows)
      fits("option with value", l, std::string(textOf(r.label, l)) + " " + r.value, (312 - 106) / 6);
    for (int f = 0; f < FILTER_COUNT; ++f)
      fits("option with value", l, std::string(textOf(S_OPT_VERSIONS, l)) + " " + filterName(l, f), (312 - 106) / 6);
    for (auto const & v : VIDEO_INFO) {
      std::string name = v.name;
      fits("option with value", l, std::string(textOf(S_H_VIDEO, l)) + " " + name, (312 - 106) / 6);
      name = "auto: " + name.substr(0, name.rfind(' '));
      fits("automatic mode", l, std::string(textOf(S_H_VIDEO, l)) + " " + name, (312 - 106) / 6);
    }
    for (Str s : { S_H_INFO, S_H_CREDITS, S_RESET, S_H_SLOTS }) fits("option", l, textOf(s, l), (300 - 106) / 6);
    fits("option", l, textOf(S_H_STATS, l), (318 - 122) / 6);
    for (int m = S_MENU_LIST; m <= S_MENU_MINIMAL; ++m)
      fits("option with value", l, std::string(textOf(S_OPT_MENU, l)) + " " + textOf((Str)m, l), (312 - 106) / 6);
    // help (F1): from x 96; rows with a joystick button stop at its column (x 280)
    fits("help row", l, std::string(textOf(S_H_ROMS, l)) + " (ESPectrum)", (318 - 118) / 6);
    // the information screen (I): panels of 24 letters, a label and its value
    fits("help row", l, textOf(S_H_INFO, l), 29);
    fits("information", l, textOf(S_I_WIFI_ONLY, l), 24);
    fits("information", l, "DB9 1 " + std::string(textOf(S_I_PRESS, l)), 24);
    fits("information", l, std::string(textOf(S_I_USED, l)) + " 14.9 GB (30%)", 24);
    fits("information", l, std::string(textOf(S_I_SIZE, l)) + " 119.2 GB (128 GB)", 24);
    fits("information", l, std::string(textOf(S_I_EMULATORS, l)) + " 26 (103 ver.)", 24);
    fits("information", l, std::string(textOf(S_I_KEYBOARD, l)) + " ZX (MCP23017)", 24);
    fits("information", l, std::string(textOf(S_I_VIDEO, l)) + " VGA 384x288 60Hz", 24);
    // the custom ROMs
    fits("title", l, std::string(textOf(S_H_ROMS, l)) + ": 128K", 29);
    fits("option", l, textOf(S_H_ROMS, l), (300 - 106) / 6);
    fits("custom ROMs", l, textOf(S_ROM_NOTE, l), 5 * 46 - 40);
    fits("question", l, textOf(S_ROM_Q_REMOVE, l), 33);
    fits("title", l, textOf(S_ROM_JOIN, l), 33);
    fits("no ROMs", l, textOf(S_ROM_EMPTY, l), 48);
    for (Str s : { S_ROM_SIZE_16, S_ROM_SIZE_32, S_ROM_LEFT, S_ROM_NO_BASIC })
      fits("notice", l, textOf(s, l), 2 * 44 - 10);
    fits("start failed", l, netTextOf(N_START_FAILED, l), 2 * 44 - 10);
    fits("start failed", l, netTextOf(N_START_FAILED_HELP, l), 3 * 44 - 20);
    fits("start failed", l, netTextOf(N_START_AGAIN, l), 40);
    for (NStr s : { N_TOO_MANY, N_INI_NOT_TEXT }) fits("notice", l, netTextOf(s, l), 2 * 44 - 10);
    // no name of a file is cut between two lines
    for (NStr s : { N_START_FAILED_HELP, N_INI_NOT_TEXT, N_INI_NOT_SAVED, N_INI_READ_ONLY, N_IS_LOADER }) {
      std::string text = netTextOf(s, l), joined;
      for (auto const & row : wrapText(text, s == N_START_FAILED_HELP ? 3 : 2, 44)) {
        CHECK(textChars(row.c_str()) <= 44);
        joined += (joined.empty() ? "" : " ") + row;
      }
      CHECK(joined == text);
    }
    for (int r = 0; r < 13; ++r) {
      bool button = r == 0 || r == 1 || r == 4 || r == 9 || r == 11;
      fits("help row", l, textOf((Str)(S_H_EMULATOR + r), l), button ? (280 - 96) / 6 : (318 - 96) / 6);
    }
    for (int r = 0; r < 4; ++r)
      fits("help row of the list", l, textOf((Str)(S_HL_COLUMN + r), l), r < 2 ? 23 : (318 - 118) / 6);
    // Bluetooth screen: rows from x 44 to 300, a pad with its name (24) and its state at the right
    fits("title", l, textOf(S_H_BLUETOOTH, l), 40);
    fits("title", l, textOf(S_FIRST_LANG_TITLE, l), 40);
    fits("first language help", l, textOf(S_FIRST_LANG_HELP, l), 53);
    fits("first language time", l, fill(textOf(S_FIRST_LANG_LEFT, l), "10"), 46);
    for (Str s :
         { S_SEC_GENERAL, S_SEC_VIDEO, S_SEC_INTEGRATIONS, S_SEC_UPDATES, S_SEC_BLUETOOTH, S_SEC_FTP, S_SEC_SYSTEM })
      fits("section", l, textOf(s, l), 15);
    fits("option", l, textOf(S_H_BLUETOOTH, l), (288 - 26) / 6);
    // the options of the FTP server: the label and its value, from x 106 to 312
    for (Str s : { S_FTP_WITH_USER, S_FTP_ANONYMOUS })
      fits("FTP access", l, std::string(textOf(S_FTP_ACCESS, l)) + " " + textOf(s, l), (312 - 106) / 6);
    fits("FTP user", l, std::string(textOf(S_FTP_USER, l)) + " " + std::string(18, 'x'), (312 - 106) / 6);
    fits("FTP user", l, std::string(textOf(S_FTP_USER, l)) + " " + textOf(S_FTP_ANY, l), (312 - 106) / 6);
    fits("FTP password", l, std::string(textOf(S_FTP_PASSWORD, l)) + " " + textOf(S_FTP_NONE, l), (312 - 106) / 6);
    // what each option does: up to four lines of 34, cut between words
    for (Str s : { S_HELP_LANGUAGE,    S_HELP_AUTOBOOT,     S_HELP_LOG,          S_HELP_HELP_LINK,    S_HELP_THEME,
                   S_HELP_MENU,        S_HELP_SAVER,        S_HELP_SCAN,         S_HELP_SYNC,         S_HELP_CSYNC,
                   S_HELP_CENTER,      S_HELP_VERIFY,       S_HELP_JOYSYNC,      S_HELP_RSTOFF,       S_HELP_BOARD_SYNC,
                   S_HELP_STARTMSG,    S_HELP_ROMS,         S_HELP_BLUETOOTH,    S_HELP_FTP,          S_HELP_FTP_ACCESS,
                   S_HELP_FTP_USER,    S_HELP_FTP_PASSWORD, S_HELP_LOADER_OFFER, S_HELP_UPDATE_CHECK, S_HELP_DB_UPDATE,
                   S_HELP_PRERELEASES, S_HELP_BT_ON,        S_HELP_BT_SHARE,     S_HELP_INTEGRATIONS, S_HELP_AUDIO_IN,
                   S_HELP_AUDIO_ON,    S_HELP_VERSIONS,     S_HELP_VIDEO_MODE,   S_HELP_INFO,         S_HELP_STATS,
                   S_HELP_CREDITS,     S_HELP_SLOTS,        S_HELP_NUMBERS,      S_HELP_RESET }) {
      std::string all = latin1(textOf(s, l));
      int lines = 0;
      for (; !all.empty(); ++lines) {
        size_t n = all.size() <= 34 ? all.size() : all.rfind(' ', 34);
        if (n == std::string::npos || n == 0) n = 34;
        all.erase(0, n);
        while (!all.empty() && all[0] == ' ') all.erase(0, 1);
      }
      CHECK(lines <= 4);
    }
    for (Str s : { S_FTP_USER_PROMPT, S_FTP_PASS_PROMPT }) fits("title", l, textOf(s, l), 20);
    // the number keys: a row from x 40 to 306, with the emulator (11) and the version from x 112, and the list
    fits("title", l, textOf(S_H_NUMBERS, l), 22);
    fits("title", l, fill(textOf(S_NUM_KEY, l), "9"), 22);
    fits("option", l, textOf(S_H_NUMBERS, l), (312 - 106) / 6);
    fits("numbers", l, textOf(S_NUM_WHAT, l), 52);
    fits("number", l, textOf(S_NUM_NONE, l), 44);
    fits("number", l, fill(textOf(S_NUM_AUTO, l), "Macintosh Plus"), 44);
    fits("number", l, textOf(S_NUM_MISSING, l), (306 - 112) / 6 - 8);
    fits("numbers", l, textOf(S_NUM_HELP, l), 52);
    fits("numbers", l, textOf(S_ROM_HELP, l), 52);
    fits("notice", l, textOf(S_NUM_GONE, l), 104);
    fits("help row", l, textOf(S_H_NUMBERS, l), (318 - 118) / 6);
    fits("state of FTP", l, netTextOf(N_FTP_CLIENT, l), 29);
    fits("limit of GitHub", l, fill(netTextOf(N_SCAN_LIMIT, l), "60"), 19);
    fits("limit of GitHub", l, fill(netTextOf(N_SEARCH_LIMIT, l), "60"), 52);
    fits("bluetooth row", l, std::string(textOf(S_BT_PAIR, l)) + " 60 s", (300 - 44) / 6);
    fits("bluetooth row", l, textOf(S_BT_NONE, l), (300 - 44) / 6);
    fits("bluetooth pad", l, std::string(textOf(S_BT_CONNECTED, l)) + " (2)",
         (300 - 16 - 44) / 6 - 24 - 1);  // and its battery
    fits("bluetooth pad", l, textOf(S_BT_NOT_CONNECTED, l), (300 - 44) / 6 - 24 - 1);
    fits("bluetooth heading", l, textOf(S_BT_PAIRED, l), 48);
    for (Str s : { S_BT_PAIR_HINT, S_BT_FAILED, S_BT_STARTING, S_BT_OFF }) fits("bluetooth state", l, textOf(s, l), 53);
    fits("question", l, textOf(S_BT_Q_FORGET, l), 33);
    for (Str s : { S_Q_FORCE, S_BT_Q_RESTART, S_FTP_Q_ANON, S_RESET_Q })
      fits("question over two lines", l, textOf(s, l), 2 * 44 - 10);
    // lines of help at the bottom, small font across the screen, with every device: keyboard, membrane,
    // DB9 joystick, Bluetooth pad (with or without the membrane); each text on its screen
    for (int k = 0; k < 6; ++k) {
      bool membrane = k & 1;
      PadKind pad = (PadKind)(k / 2);
      auto named = [&](const char * text, PadScreen screen) { return keyNames(text, membrane, pad, screen); };
      for (Str s : { S_OPT_HELP, S_OPT_MOVE_HELP, S_VIDEO_HELP, S_VIDEO_BOOTKEYS, S_H_CLOSE, S_BT_HELP,
                     S_BT_HELP_FORGET, S_ROM_HELP, S_ROM_PICK_HELP })
        fits("help line", l, named(textOf(s, l), PADSCREEN_OTHER), 53);
      fits("menu hint", l, named(textOf(S_NO_BIN_HINT, l), PADSCREEN_MENU), 53);
      for (NStr s : { N_LIST_HELP, N_VERSIONS_HELP, N_INPUT_HELP, N_OSK_HELP })
        fits("network help line", l, named(netTextOf(s, l), PADSCREEN_OTHER), 53);
      if (pad != PADKIND_BLUETOOTH) {  // the WiFi mode has no Bluetooth: a keyboard or a DB9 joystick
        fits("network help line", l, named(netTextOf(N_HELP, l), PADSCREEN_WIFI), 53);
        {
          std::string line = named(netTextOf(N_FOUND_NEW, l), PADSCREEN_WIFI);
          line.replace(line.find("%d"), 2, "12");
          fits("versions line", l, line, 53);
        }
      }
      fits("yes / no", l, named(textOf(S_YES_NO, l), PADSCREEN_OTHER), 40);
      // the video mode: START sets it in the emulators too, from x 48
      fits("video sync", l, (pad ? std::string("START") : "") + (textOf(S_VIDEO_SYNC, l) + (pad ? 1 : 0)),
           (320 - 48) / 6);
    }
    // steps of the search for versions (network app): title 13, state 19 characters (8 pixels)
    fits("search step", l, netTextOf(N_SCAN_CLOCK, l), 13);
    fits("search line", l, netTextOf(N_SCAN_CLOCK_LONG, l), 53);
    fits("start-up step", l, textOf(S_STEP_FINGERPRINTS, l), 53);
    fits("notice of a new loader", l, netTextOf(N_LOADER_NEW, l), 48);
    for (NStr s : { N_LOADER_ASK, N_FIRST_ASK }) fits("question keys", l, netTextOf(s, l), 53);
    for (NStr s : { N_FIT_UNKNOWN, N_FIT_NO }) fits("version label", l, netTextOf(s, l), 15);
    for (NStr s : { N_FIT_WHY_UNKNOWN, N_FIT_WHY_PSRAM, N_FIT_WHY_KEYBOARD, N_FIT_WHY_LAYOUT, N_FIT_ASK, N_FIT_KEYS })
      fits("version warning", l, netTextOf(s, l), 48);
    for (NStr s : { N_FIT_WHY_UNKNOWN2, N_FIT_WHY_PSRAM2, N_FIT_WHY_KEYBOARD2, N_FIT_WHY_LAYOUT2 })
      fits("version warning, second line", l, netTextOf(s, l), 50);
    for (NStr s : { N_SCAN_WAITING, N_SCAN_CONNECTING, N_SCAN_ERROR }) fits("search state", l, netTextOf(s, l), 19);
    fits("search state", l, fill(netTextOf(N_SCAN_RECEIVING, l), "1023 KB"), 19);
    char found[64];
    snprintf(found, sizeof(found), netTextOf(N_SCAN_FOUND, l), 99, 99);
    fits("search state", l, found, 19);
  }
  CHECK(bad == 0);
}

// The keyboard on the screen of the WiFi mode: every printable character, the cursor, the keys
void testOsk() {
  std::string all;
  for (int p = 0; p < OSK_PAGES; ++p)
    for (int r = 0; r < OSK_ROWS; ++r)
      for (int c = 0; c < OSK_COLS; ++c) {
        char ch = oskChar(p, r, c);
        CHECK(ch >= 33 && ch < 127);  // a printable character in every place (the space has its key)
        all += ch;
      }
  for (char ch = 33; ch < 127; ++ch) CHECK(all.find(ch) != std::string::npos);
  CHECK(oskChar(OSK_LOWER, 1, 0) == 'q' && oskChar(OSK_UPPER, 1, 0) == 'Q' && oskChar(3, 0, 0) == 0);
  // round at the edges; between the characters and the keys, the place under or over
  Osk k;
  oskMove(k, -1, 0);
  CHECK(k.row == 0 && k.col == 9);
  oskMove(k, 0, -1);
  CHECK(k.row == OSK_KEY_ROW && k.col == OSK_OK);
  oskMove(k, 0, 1);
  CHECK(k.row == 0 && k.col == 9);
  k.col = 5;
  oskMove(k, 0, -1);
  CHECK(k.row == OSK_KEY_ROW && k.col == OSK_SPACE);
  oskMove(k, 1, 0);
  CHECK(k.col == OSK_DELETE);
  oskMove(k, -2, 0);
  CHECK(k.col == OSK_SYMBOLS);
  oskMove(k, 0, -1);
  CHECK(k.row == 3 && k.col == 2);
  // what the keys do
  std::string text;
  bool shown = false;
  k = Osk();
  k.row = 1;  // q
  CHECK(oskPress(k, text, 3, shown) == OSK_CHANGED && text == "q");
  k.row = OSK_KEY_ROW;
  k.col = OSK_SHIFT;
  CHECK(oskPress(k, text, 3, shown) == OSK_CHANGED && k.page == OSK_UPPER);
  k.row = 1;
  k.col = 0;
  oskPress(k, text, 3, shown);
  k.row = OSK_KEY_ROW;
  k.col = OSK_SPACE;
  oskPress(k, text, 3, shown);
  CHECK(text == "qQ ");
  CHECK(oskPress(k, text, 3, shown) == OSK_NOTHING && text == "qQ ");  // no more than its length
  k.col = OSK_SYMBOLS;
  oskPress(k, text, 3, shown);
  CHECK(k.page == OSK_SYMBOL);
  oskPress(k, text, 3, shown);
  CHECK(k.page == OSK_LOWER);
  k.col = OSK_SHOW;
  CHECK(oskPress(k, text, 3, shown) == OSK_CHANGED && shown);
  k.col = OSK_DELETE;
  CHECK(oskPress(k, text, 3, shown) == OSK_CHANGED && text == "qQ");
  k.col = OSK_OK;
  CHECK(oskPress(k, text, 3, shown) == OSK_ACCEPT);
  k.col = OSK_EXIT;  // out at once, the text as it was
  CHECK(oskPress(k, text, 3, shown) == OSK_CANCEL && text == "qQ");
  // back: a character, then out
  CHECK(oskBack(text) == OSK_CHANGED && oskBack(text) == OSK_CHANGED && text.empty() && oskBack(text) == OSK_CANCEL);
}

// The long texts and names of the screen, over several lines (layout.h)
void testWrapText() {
  typedef std::vector<std::string> Rows;
  CHECK(wrapText("", 2, 10).empty());
  CHECK(wrapText("one two", 2, 10) == Rows({ "one two" }));
  CHECK(wrapText("one two three", 2, 7) == Rows({ "one two", "three" }));  // the space is right after the line
  CHECK(wrapText("put it in .loader/update.bin", 3, 18) == Rows({ "put it in", ".loader/update.bin" }));
  // a word longer than a line is cut inside, where it can be
  CHECK(wrapText("folder/a-long-name.bin", 2, 14) == Rows({ "folder/a-long-", "name.bin" }));
  CHECK(wrapText("abcdefghijkl", 2, 8) == Rows({ "abcdefgh", "ijkl" }));
  // whole words do not fit in the lines there are: cut inside too, before losing the end
  CHECK(wrapText("in folder/name.bin", 2, 10) == Rows({ "in folder/", "name.bin" }));
  CHECK(wrapText("abcdefghijklmnopqrst", 2, 8) == Rows({ "abcdefgh", "ijklm..." }));
  CHECK(wrapText("\xC3\xB1\xC3\xB1\xC3\xB1 \xC3\xA1", 2, 3) == Rows({ "\xC3\xB1\xC3\xB1\xC3\xB1", "\xC3\xA1" }));
}
