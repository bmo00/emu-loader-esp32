// What goes from the card to the flash and back: the copies, the slots and the settings of the emulators.
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "nvsedit.h"
#include "nvsread.h"

#include "bootrecord.h"
#include "faultlog.h"
#include "flashsync.h"
#include "layout.h"
#include "presets.h"
#include "room.h"
#include "slots.h"
#include "slotstate.h"
#include "starts.h"
#include "store.h"
#include "test.h"

void testStore() {
  CHECK(crc32Update(0, "123456789", 9) == 0xCBF43926u);

  std::string p = SD_ROOT "/nvs.bin", chosen;
  std::string one(10000, 'a'), two(10000, 'b'), three(10000, 'c');
  Sum sum;
  CHECK(storeFind(p, 10000, chosen, sum) == FOUND_NONE);
  CHECK(save(p, one) == SAVE_OK);
  CHECK(storeFind(p, 10000, chosen, sum) == FOUND_CURRENT && read(chosen) == one);
  CHECK(save(p, two) == SAVE_OK);
  CHECK(read(p) == two && read(p + ".prev") == one);
  CHECK(save(p, two) == SAVE_UNCHANGED);  // unchanged: nothing written, the previous copy stays
  CHECK(read(p + ".prev") == one);
  // each new copy is written over the oldest one, and nothing is left of it
  CHECK(save(p, three) == SAVE_OK && read(p) == three && read(p + ".prev") == two);
  CHECK(save(p, one) == SAVE_OK && save(p, two) == SAVE_OK && read(p) == two && read(p + ".prev") == one);
  CHECK(storeFind(p + ".prev", 10000, chosen, sum) == FOUND_CURRENT && exists(p + ".prev.crc"));
  CHECK(!exists(p + ".tmp") && !exists(p + ".tmp.crc"));

  std::string bad = two;
  bad[5000] = 'z';
  write(p, bad);  // corrupted on the card
  CHECK(storeFind(p, 10000, chosen, sum) == FOUND_PREVIOUS && read(chosen) == one);
  CHECK(save(p, two) == SAVE_OK && read(p) == two);  // same data, damaged file: written again
  CHECK(read(p + ".prev") == one);
  write(p, bad);
  CHECK(save(p, three) == SAVE_OK);  // the damaged copy must not replace the good one
  CHECK(read(p) == three && read(p + ".prev") == one);

  write(p, "short");
  write(p + ".prev", bad);
  CHECK(storeFind(p, 10000, chosen, sum) == FOUND_DAMAGED);

  remove(p.c_str());  // interrupted rotation: only the previous copy
  CHECK(save(p, one) == SAVE_OK && save(p, two) == SAVE_OK);
  remove(p.c_str());
  CHECK(storeFind(p, 10000, chosen, sum) == FOUND_PREVIOUS && read(chosen) == one);

  // a copy written by loader 0.0.1 has no .crc
  std::string q = SD_ROOT "/old.bin";
  write(q, one);
  CHECK(storeFind(q, 10000, chosen, sum) == FOUND_CURRENT);
  CHECK(storeFind(q, 20000, chosen, sum) == FOUND_DAMAGED);
  CHECK(save(q, two) == SAVE_OK && read(q + ".prev") == one);
  CHECK(storeFind(q + ".prev", 10000, chosen, sum) == FOUND_CURRENT && exists(q + ".prev.crc"));

  // a failing source leaves the existing copy alone
  CHECK(
      storeSave(q, 10000, [](uint32_t, uint8_t *, uint32_t) { return false; }, true, [](int) {}) == SAVE_SOURCE_ERROR);
  CHECK(read(q) == two && !exists(q + ".tmp"));
  int reads = 0;  // nor one that fails halfway, with the oldest copy already given up
  CHECK(storeSave(
            q, 10000, [&reads](uint32_t, uint8_t * d, uint32_t n) { return memset(d, 'd', n) && ++reads < 5; }, true,
            [](int) {}) == SAVE_SOURCE_ERROR);
  CHECK(storeFind(q, 10000, chosen, sum) == FOUND_CURRENT && read(q) == two && !exists(q + ".tmp"));
  CHECK(save(SD_ROOT "/missing/x.bin", one) == SAVE_WRITE_ERROR);

  // a full card: nothing is touched, unless the oldest copy leaves room for the new one
  static uint64_t room, asked;
  storeFits = [](uint64_t bytes) { return (asked = bytes) <= room; };
  std::string r = SD_ROOT "/full.bin", big(20000, 'e');
  room = 0;
  CHECK(save(r, one) == SAVE_NO_SPACE && !exists(r) && !exists(r + ".tmp") && asked == 10000 + STORE_MARGIN);
  room = 10000 + STORE_MARGIN;
  CHECK(save(r, one) == SAVE_OK);
  room = 0;
  CHECK(save(r, two) == SAVE_NO_SPACE && read(r) == one && !exists(r + ".prev"));
  CHECK(save(r, one) == SAVE_UNCHANGED);
  room = 10000 + STORE_MARGIN;
  CHECK(save(r, two) == SAVE_OK);
  room = 0;
  CHECK(save(r, three) == SAVE_OK && read(r) == three && read(r + ".prev") == two);
  CHECK(save(r, big) == SAVE_NO_SPACE && read(r) == three && read(r + ".prev") == two && exists(r + ".prev.crc"));
  CHECK(asked == 10000 + STORE_MARGIN);
  CHECK(save(r, two, false) == SAVE_NO_SPACE && read(r) == three);
  storeFits = nullptr;
}

void testFlashSync() {
  const size_t SIZE = 256 * 1024;
  std::string a(200000, 0), b;
  for (size_t i = 0; i < a.size(); ++i) a[i] = (char)(i * 7 + i / 4096);
  FakeFlash f(SIZE);
  SyncStats st;
  f.data.replace(0, 1000, 1000, 'q');  // dirty flash
  CHECK(sync(f, a, st) == SYNC_OK && f.data.compare(0, a.size(), a) == 0);

  int writes = f.writes, erases = f.erases;
  CHECK(sync(f, a, st) == SYNC_OK && st.same == 49 && st.written == 0);
  CHECK(f.writes == writes && f.erases == erases);  // identical: untouched

  b = a;
  b[70000] ^= 0x55;  // one byte in one sector
  CHECK(sync(f, b, st) == SYNC_OK && f.data.compare(0, b.size(), b) == 0);
  CHECK(st.written == 1 && st.blocksErased == 0 && st.sectorsErased <= 1);

  b = a;
  for (size_t i = 65536; i < 65536 * 2; ++i) b[i] = ~b[i];  // a whole block differs
  CHECK(sync(f, b, st) == SYNC_OK && f.data.compare(0, b.size(), b) == 0);
  CHECK(st.blocksErased == 1 && st.sectorsErased == 0);

  std::string empty(SIZE, (char)0xFF), nvs = empty;  // settings: mostly erased
  nvs.replace(0, 3000, 3000, 'n');
  FakeFlash g(SIZE);
  g.data = a + std::string(SIZE - a.size(), 'x');
  writes = g.writes;
  CHECK(sync(g, nvs, st) == SYNC_OK && g.data == nvs);
  CHECK(g.writes - writes == 1);  // only the sector with data is written
  CHECK(sync(g, empty, st) == SYNC_OK && g.data == empty);
  CHECK(!f.bad && !g.bad);

  CHECK(flashSync(
            f.io(), 1000, [](uint32_t, uint8_t *, uint32_t) { return false; }, [](int) {}, st) == SYNC_SOURCE_ERROR);
  CHECK(flashSync(
            f.io(), SIZE + 1, [](uint32_t, uint8_t *, uint32_t) { return true; }, [](int) {}, st) == SYNC_FLASH_ERROR);
}

void testSlots() {
  const uint32_t MB = 1024 * 1024;
  CHECK(slotTable(4 * MB).empty());  // the table of 4 MB is never made again
  CHECK(slotTable(2 * MB).empty() && slotTable(0).empty() && slotTable(32 * MB).empty());
  for (uint32_t size : { 8 * MB, 16 * MB }) {
    std::vector<TablePart> t = slotTable(size);
    std::vector<int> owner(size / 4096, 0);  // how many of the main parts hold each sector
    int slots = 0;
    for (TablePart const & p : t) {
      CHECK(p.offset % 4096 == 0 && p.size % 4096 == 0 && p.size > 0 && p.offset + p.size <= size);
      std::string name = p.name;
      CHECK(name != "esp0" && name != "esp1");  // ESPectrum writes to them
      bool overlay = false;
      if (p.type == 0) {
        CHECK(p.offset % 0x10000 == 0 && p.size % 0x10000 == 0);
        CHECK(p.subtype == SLOT_SUBTYPE + slots && name == "slot" + std::to_string(slots));
        overlay = slots >= 8;
        ++slots;
      }
      if (!overlay)
        for (uint32_t o = p.offset; o < p.offset + p.size; o += 4096) ++owner[o / 4096];
    }
    for (uint32_t i = 9; i < owner.size(); ++i) CHECK(owner[i] == 1);  // no gaps, nothing twice
    for (uint32_t i = 0; i < 9; ++i) CHECK(owner[i] == 0);             // the bootloader and the table
    // what the update from 4 MB does not move
    CHECK(t[0].offset == 0x9000 && t[0].size == 0x35000 && std::string(t[0].name) == "nvs");
    CHECK(t[2].offset == 0x40000 && t[3].offset == 0x220000 && t[3].size >= 0x1D0000);
    std::vector<uint8_t> image = tableImage(t, [](const uint8_t *, uint32_t len, uint8_t out[16]) {
      memset(out, 0, 16);
      out[0] = (uint8_t)(len / 32);
    });
    CHECK(image.size() == TABLE_SIZE && image[0] == 0xAA && image[1] == 0x50);
    CHECK(image[32 * t.size()] == 0xEB && image[32 * t.size() + 16] == t.size());
    CHECK(image[32 * t.size() + 32] == 0xFF);
  }

  boot_record_t r[2];
  memset(r, 0xFF, sizeof(r));  // erased flash
  CHECK(boot_record_pick(r) == -1);
  auto fill = [](boot_record_t & x, uint32_t number, uint8_t loader) {
    x = { BOOT_RECORD_MAGIC, number, loader, BOOT_NO_SLOT, 2, 0, 0 };
    x.check = boot_record_check(&x);
  };
  fill(r[0], 1, 1);
  CHECK(boot_record_pick(r) == 0);
  fill(r[1], 2, 0);
  CHECK(boot_record_pick(r) == 1);
  fill(r[0], 3, 1);
  CHECK(boot_record_pick(r) == 0);
  r[0].loader = 5;  // written by half: the one before counts
  CHECK(boot_record_pick(r) == 1);
  r[1].check ^= 1;
  CHECK(boot_record_pick(r) == -1);
}

void testSlotChoice() {
  const uint32_t KB = 1024, S = 1920 * KB;
  const uint32_t big[SLOT_COUNT] = { S,         S,         S,         S,         S,         S,        2240 * KB,
                                     2304 * KB, 1088 * KB, 1152 * KB, 1152 * KB, 1152 * KB, 4544 * KB };
  const uint32_t mid[SLOT_COUNT] = { S, S, S, 2112 * KB };
  SlotStates s;
  uint32_t busy = 1 << 1;  // the loader, in slot 1
  auto write = [&](const char * id, SlotChoice const & c) {
    for (int i = 0; i < SLOT_COUNT; ++i)
      if (shareFlash(i, c.slot)) s.slot[i] = SlotState();
    strcpy(s.slot[c.slot].name, id);
    for (int i = 0; i < SLOT_COUNT; ++i)
      if (c.evicts & 1u << i && s.slot[i].phase == SLOT_READY) s.slot[i].phase = SLOT_REPLACED;
    slotStarted(s, c.slot);
  };
  // flashes a version as launch() does; the slot it went to, 100 + the one given up when it asks
  auto put = [&](const uint32_t * sizes, const char * id, uint32_t kb) {
    std::string name = id;
    SlotChoice c = chooseSlot(s, sizes, busy, name.substr(0, name.find('/')), kb * KB);
    if (c.slot < 0) return -1;
    CHECK(!(busy & 1u << c.slot) && sizes[c.slot] >= kb * KB);
    write(id, c);
    return c.evicts ? 100 + __builtin_ctz(c.evicts) : c.slot;
  };
  auto live = [&]() {
    int n = 0;
    for (auto const & c : s.slot) n += c.phase == SLOT_READY;
    return n;
  };
  s.clear();
  CHECK(put(big, "espectrum/1.5", 1730) == 0);
  CHECK(put(big, "cpcesp/1.0", 1523) == 2 && put(big, "mspx/0.1", 1151) == 3 && put(big, "coupesp/1", 1700) == 4);
  CHECK(live() == 4);
  // a new version goes to the free slot, and the one before leaves its own
  CHECK(put(big, "espectrum/1.6", 1800) == 5 && live() == 4 && s.slot[0].phase == SLOT_REPLACED);
  CHECK(put(big, "cpcesp/1.1", 1523) == 0 && s.slot[2].phase == SLOT_REPLACED && live() == 4);
  // the loader too, and its slot is then the free one
  CHECK(chooseSlot(s, big, busy, "", 1856 * KB).slot == 2);
  s.slot[2] = SlotState();
  busy = 1 << 2;
  CHECK(put(big, "mspx/0.2", 1151) == 1 && live() == 4);
  // the ones of others: a half when it is enough, next to one in use; the main ones are not touched
  CHECK(put(big, "nes/1", 460) == 8 && put(big, "sms/1", 504) == 9 && live() == 6);
  CHECK(put(big, "coco/1", 1263) == 7 && live() == 7);
  CHECK((slotsInUse(s, big) == std::vector<int>{ 0, 1, 2, 3, 4, 5, 8, 9, 7 }));
  CHECK(put(big, "atari/1", 566) == 108 && live() == 7 && s.slot[7].phase == SLOT_READY);  // asks for the oldest
  CHECK(put(big, "sms/2", 504) == 9);  // no place for both: over its own, without asking
  CHECK(put(big, "coco/2", 1263) == 7);
  // one that needs a whole slot, and one that needs both
  CHECK(put(big, "retrogamer/1", 2006) == 107 && live() == 7);
  CHECK(put(big, "huge/1", 4000) >= 100 && live() == 5);
  CHECK(put(big, "huge/2", 4545) == -1 && put(big, "espectrum/2", 1921) == -1);
  CHECK(s.slot[5].phase == SLOT_READY && std::string(s.slot[5].name) == "espectrum/1.6");
  // and back: four small ones in the place of the big one, which is asked for once
  CHECK((slotsInUse(s, big) == std::vector<int>{ 0, 1, 2, 3, 4, 5, 12 }));
  CHECK(slotLabel(0) == "0" && slotLabel(7) == "7" && slotLabel(8) == "6a" && slotLabel(11) == "7b");
  CHECK(slotLabel(12) == "6+7");
  CHECK(put(big, "nes/1", 460) == 112 && s.slot[8].phase == SLOT_READY && s.slot[12].phase == SLOT_EMPTY);
  CHECK(put(big, "sms/1", 504) == 9 && put(big, "atari/1", 566) == 10 && put(big, "vectrex/1", 485) == 11);
  CHECK((slotsInUse(s, big) == std::vector<int>{ 0, 1, 2, 3, 4, 5, 8, 9, 10, 11 }));
  // a version that gave its place is the first to be written over
  s.slot[10].phase = SLOT_REPLACED;
  CHECK(put(big, "appleii/1", 1161) == 111 && s.slot[7].phase == SLOT_READY);

  // whatever is flashed, no two hold the same flash, one main slot is free, and nothing is lost unasked
  s.clear();
  busy = 1 << 1;
  uint32_t seed = 1;
  auto dice = [&](uint32_t n) { return (seed = seed * 1103515245u + 12345u) / 65536u % n; };
  static const char * const NAMES[] = { "espectrum", "cpcesp", "mspx", "coupesp", "nes", "sms", "coco", "atari" };
  for (int turn = 0; turn < 3000; ++turn) {
    std::string key = NAMES[dice(8)], id = key + "/" + std::to_string(dice(3));
    uint32_t length = (400 + dice(turn % 7 ? 1500 : 4100)) * KB;
    SlotStates before = s;
    SlotChoice c;
    if (dice(4) == 0) {
      if (canPut(s, big, busy, dice(SLOT_COUNT), key, length, &c) != SLOT_FITS) continue;
    } else
      c = chooseSlot(s, big, busy, key, length);
    if (c.slot < 0) continue;
    CHECK(big[c.slot] >= length && !(busy & 1u << c.slot));
    write(id.c_str(), c);
    int free = 0;
    for (int a = 0; a < SLOT_COUNT; ++a) {
      if (a < SLOTS_MAIN) free += a != 1 && s.slot[a].phase != SLOT_READY;
      for (int b = a + 1; b < SLOT_COUNT; ++b)
        CHECK(!shareFlash(a, b) || s.slot[a].phase == SLOT_EMPTY || s.slot[b].phase == SLOT_EMPTY);
      bool other =
          before.slot[a].phase == SLOT_READY && std::string(before.slot[a].name).compare(0, key.size() + 1, key + "/");
      if (other && !(c.evicts & 1u << a)) CHECK(s.slot[a].phase == SLOT_READY);
    }
    CHECK(free >= 1 && s.slot[c.slot].phase == SLOT_READY);
  }

  // 8 MB: two emulators of any kind, and one slot always free
  s.clear();
  busy = 1 << 1;
  CHECK(put(mid, "espectrum/1.5", 1730) == 0 && put(mid, "nes/1", 460) == 2 && live() == 2);
  CHECK(put(mid, "cpcesp/1.0", 1523) == 100 && live() == 2 && s.slot[0].phase == SLOT_REPLACED);
  CHECK(chooseSlot(s, mid, busy, "", 1856 * KB).slot == 0 && !chooseSlot(s, mid, busy, "", 1856 * KB).evicts);
  CHECK(put(mid, "nes/2", 460) == 0 && live() == 2);

  // a slot chosen by hand: any but the one of the loader, if the program fits
  s.clear();
  put(big, "espectrum/1.5", 1730);  // 0
  put(big, "cpcesp/1.0", 1523);     // 2
  CHECK(canPut(s, big, busy, 6, "espectrum", 1730 * KB) == SLOT_FITS);
  CHECK(canPut(s, big, busy, 5, "nes", 460 * KB) == SLOT_FITS);
  CHECK(canPut(s, big, busy, 1, "nes", 460 * KB) == SLOT_BUSY && canPut(s, big, busy, 13, "nes", 1) == SLOT_BUSY);
  CHECK(canPut(s, mid, busy, 5, "nes", 1) == SLOT_BUSY);
  CHECK(canPut(s, big, busy, 0, "retrogamer", 2006 * KB) == SLOT_SMALL);
  put(big, "mspx/0.1", 1151);   // 3
  put(big, "coupesp/1", 1700);  // 4: 5 is the only one free
  CHECK(canPut(s, big, busy, 5, "nes", 460 * KB) == SLOT_LAST);
  CHECK(canPut(s, big, busy, 5, "mspx", 1151 * KB) == SLOT_FITS);  // the other version leaves its own
  CHECK(canPut(s, big, busy, 4, "nes", 460 * KB) == SLOT_FITS);    // over another emulator
  // pointing at a whole slot takes the half that is enough, and at a half the whole one it needs
  SlotChoice c;
  CHECK(canPut(s, big, busy, 6, "nes", 460 * KB, &c) == SLOT_FITS && c.slot == 8 && !c.evicts);
  write("nes/1", c);
  CHECK(canPut(s, big, busy, 9, "coco", 1263 * KB, &c) == SLOT_FITS && c.slot == 6 && c.evicts == 1u << 8);
  CHECK(canPut(s, big, busy, 9, "coco", 1000 * KB, &c) == SLOT_FITS && c.slot == 9 && !c.evicts);

  // two copies: a damaged one is not taken
  s.seal(7);
  CHECK(s.good() && s.number == 7);
  s.slot[3].name[0] ^= 1;
  CHECK(!s.good());
}

// the settings of an NVS partition made by ESP-IDF (tests/data/nvs-sample.csv)
void testNvsRead() {
  std::string data = read(NVS_SAMPLE);
  CHECK(data.size() == 0x6000);
  NvsReader reader = [&](uint32_t offset, uint8_t * out, uint32_t length) {
    if (offset + length > data.size()) return false;
    memcpy(out, data.data() + offset, length);
    return true;
  };
  std::vector<NvsSetting> s;
  CHECK(nvsSettings(reader, data.size(), s));
  auto text = [](NvsSetting const & n) { return n.space + "/" + n.key + " " + n.type + " " + n.value; };
  std::string all;
  for (auto const & n : s) all += text(n) + "\n";
  CHECK(all == "cpcesp/PS2Dev2 u8 1\n"
               "cpcesp/pairs blob 3000 bytes, sha256 5f8f56d6cb3d\n"
               "espectrum/CenterH i8 -3\n"
               "espectrum/arch str 128K\n"
               "espectrum/big u32 4000000000\n"
               "espectrum/neg i64 -5\n"
               "espectrum/videomode u8 2\n");
  if (all.find("videomode") == std::string::npos) printf("%s", all.c_str());
  NvsReader failing = [](uint32_t, uint8_t *, uint32_t) { return false; };
  bool noRoom = true;
  CHECK(!nvsSettings(failing, 0x6000, s, &noRoom) && !noRoom);
  // without memory for them: said, and it is not the partition that fails
  static int places;
  for (int most = 0; most < 12; ++most) {
    places = most;
    roomTest() = [](size_t, size_t) { return places-- > 0; };
    bool read = nvsSettings(reader, data.size(), s, &noRoom);
    CHECK(read == !noRoom && (read ? s.size() == 7 : most < 11));
  }
  roomTest() = nullptr;
  // integers of sizes that do not exist are passed over (one of 15 bytes was read past its 8), and a file with
  // far more settings than a partition has is refused
  auto page = [](uint8_t type, int first) {
    std::string p(4096, (char)0xFF);
    memset(&p[0], 0, 4);
    memset(&p[32], 0xAA, 32);  // all written
    for (int i = 0; i < 126; ++i) {
      std::string e(32, 0);
      e[0] = 1;
      e[1] = (char)type;
      e[2] = 1;
      e.replace(8, 5, "k" + std::to_string(first + i));
      memset(&e[24], 1, 8);
      e.resize(32);
      p.replace(64 + i * 32, 32, e);
    }
    return p;
  };
  for (int type = 0; type < 256; ++type) {
    if (type == 0x21 || type == 0x42) continue;  // a text and a piece of a blob, of the entries after them
    data = page((uint8_t)type, 1000);
    const int bytes = type & 15;
    const bool real = type < 0x20 && (bytes == 1 || bytes == 2 || bytes == 4 || bytes == 8);
    CHECK(nvsSettings(reader, data.size(), s) && s.size() == (real ? 126 : 0));
  }
  data.clear();
  for (int i = 0; i < 40; ++i) data += page(1, 1000 + i * 126);
  CHECK(nvsSettings(reader, 6 * 4096, s) && s.size() == 756);
  CHECK(!nvsSettings(reader, data.size(), s, &noRoom) && noRoom);
}

// Settings of ESPectrum saved, replaced by those of another emulator and recovered, with the same pieces
// as saveCurrent and restoreNvs (swap.cpp): the partition has to end byte by byte as it was
void testSettingsRoundTrip() {
  const size_t SIZE = 0x35000;  // the nvs partition (partitions.csv)
  auto partition = [&](const char * sample) {
    std::string data = read(sample);
    CHECK(data.size() == 0x6000);
    data.resize(SIZE, (char)0xFF);
    return data;
  };
  auto settings = [](std::string const & data) {
    std::vector<NvsSetting> s;
    NvsReader reader = [&](uint32_t at, void * d, uint32_t n) {
      memcpy(d, data.data() + at, n);
      return true;
    };
    CHECK(nvsSettings(reader, data.size(), s));
    return s;
  };
  std::string const spectrum = partition(NVS_ESPECTRUM), other = partition(NVS_SAMPLE), path = SD_ROOT "/trip.bin";
  std::vector<NvsSetting> before = settings(spectrum);
  auto has = [&](const char * space, const char * key) {
    return std::any_of(before.begin(), before.end(),
                       [&](NvsSetting const & s) { return s.space == space && s.key == key; });
  };
  CHECK(before.size() == 19 && has("espectrum", "videomode") && has("storage", "videomode"));
  CHECK(has("espectrum", "btKbdMAC") && has("BTstack", "4C4B4431") && has("CUSTOM", "palette"));

  FakeFlash flash(SIZE);
  SyncStats st;
  std::string chosen;
  Sum sum;
  auto saveFlash = [&] { return save(path, flash.data); };
  auto recover = [&](Found expected) {
    CHECK(storeFind(path, SIZE, chosen, sum) == expected);
    CHECK(sync(flash, read(chosen), st) == SYNC_OK);
    CHECK(crc32Update(0, flash.data.data(), SIZE) == sum.crc);
  };
  flash.data = spectrum;
  CHECK(saveFlash() == SAVE_OK && flash.data == spectrum);  // saving does not touch them
  CHECK(sync(flash, other, st) == SYNC_OK && flash.data == other);
  recover(FOUND_CURRENT);
  CHECK(flash.data == spectrum);
  std::vector<NvsSetting> after = settings(flash.data);
  CHECK(after.size() == before.size());
  for (size_t i = 0; i < after.size() && i < before.size(); ++i)
    CHECK(after[i].space == before[i].space && after[i].key == before[i].key && after[i].value == before[i].value);

  // an emulator never opened starts with no settings
  CHECK(sync(flash, std::string(SIZE, (char)0xFF), st) == SYNC_OK && settings(flash.data).empty());
  recover(FOUND_CURRENT);
  CHECK(flash.data == spectrum);

  // the copy gets damaged on the card: the one before comes back
  std::string changed = spectrum;
  changed.replace(0x10000, 0x1000, spectrum, 0, 0x1000);
  flash.data = changed;
  CHECK(saveFlash() == SAVE_OK);
  std::string bad = changed;
  bad[100] ^= 1;
  write(path, bad);
  recover(FOUND_PREVIOUS);
  CHECK(flash.data == spectrum);

  // a power cut at any moment of the recovery: the next one ends it
  for (int cut = 0; cut < 12; ++cut) {
    flash.data = other;
    FlashIo io = flash.io();
    int left = cut;
    auto erase = io.erase;
    auto put = io.write;
    io.erase = [&](uint32_t o, uint32_t n) { return left-- > 0 && erase(o, n); };
    io.write = [&](uint32_t o, const void * d, uint32_t n) { return left-- > 0 && put(o, d, n); };
    Reader source = [&](uint32_t o, uint8_t * d, uint32_t n) {
      memcpy(d, spectrum.data() + o, n);
      return true;
    };
    SyncResult r = flashSync(io, SIZE, source, [](int) {}, st);
    CHECK(cut > 0 || r == SYNC_FLASH_ERROR);
    recover(FOUND_PREVIOUS);
    CHECK(flash.data == spectrum);
  }
  CHECK(!flash.bad);
}

// The NVS editor: checks of a change, pending changes kept in a file, and how they show
void testPresets() {
  CHECK(releaseLine("1.5.rc6") == "1.5" && releaseLine("v1.4.15") == "1.4" && releaseLine("0.90.pr5") == "0.90");
  CHECK(releaseLine("1").empty() && releaseLine("DrESPcast").empty());
  CHECK(presetNameOk("128K es") && presetNameOk(std::string(PRESET_NAME_MAX, 'a')));
  CHECK(!presetNameOk("") && !presetNameOk(" a") && !presetNameOk("a ") && !presetNameOk("a]b") &&
        !presetNameOk("a=b") && !presetNameOk("a\tb") && !presetNameOk(std::string(PRESET_NAME_MAX + 1, 'a')));
  CHECK(presetsPath("espectrum") == std::string(PRESETS_DIR) + "/espectrum.txt");
  CHECK(presetsPath("").empty() && presetsPath("../x").empty() && presetsPath(".x").empty());

  std::vector<Preset> list;
  auto parse = [&](std::string const & t) {
    list.clear();
    return presetsParse(t.data(), t.size(), list);
  };
  std::string a = "[1.5] 128K es\nset\tespectrum\tarch\tstr\t128K\nset\tespectrum\tromSet\tstr\t128Kes\n";
  std::string b = "[1.4] 48K\r\nset\tstorage\tarch\tstr\t48K\r\n\r\n";
  CHECK(parse(a + b) && list.size() == 2);
  CHECK(list[0].line == "1.5" && list[0].name == "128K es" && list[0].edits.size() == 2 && !list[0].bad);
  CHECK(list[0].edits[1].key == "romSet" && list[0].edits[1].value == "128Kes");
  CHECK(list[1].line == "1.4" && list[1].name == "48K" && list[1].edits.size() == 1);
  CHECK(parse("") && list.empty());
  CHECK(parse("\n\n" + a) && list.size() == 1);
  // what is not a preset: the rest is still read
  CHECK(!parse("hello\n" + a) && list.size() == 1);
  CHECK(!parse(a + a) && list.size() == 2);                               // twice the same
  CHECK(!parse("[1.5] empty\n" + b) && list.size() == 2 && list[0].bad);  // without changes
  CHECK(!parse("[1.5] x\nset\tespectrum\tarch\tu8\t999\n" + b) && list[0].bad && list[0].edits.empty() && !list[1].bad);
  CHECK(!parse("[1.5.2] x\nset\ts\tk\tu8\t1\n" + b) && list.size() == 1 && list[0].name == "48K");  // not a line
  CHECK(!parse("[1.5]x\nset\ts\tk\tu8\t1\n") && list.empty());
  CHECK(!parse("[1.5] a=b\nset\ts\tk\tu8\t1\n") && list.empty());

  mkdir(LOADER_DIR, 0777);
  mkdir(PRESETS_DIR, 0777);
  std::string path = presetsPath("espectrum");
  remove(path.c_str());
  CHECK(presetsRead("espectrum").empty() && presetsFor("espectrum", "1.5.rc6").empty());
  std::string all = a + b + "[1.5] broken\nnothing\n";
  FILE * f = fopen(path.c_str(), "wb");
  CHECK(f && fwrite(all.data(), 1, all.size(), f) == all.size());
  if (f) fclose(f);
  CHECK(presetsRead("espectrum").size() == 3);
  int bad = -1;
  std::vector<Preset> mine = presetsFor("espectrum", "1.5.rc6", &bad);
  CHECK(mine.size() == 1 && mine[0].name == "128K es" && bad == 1);
  mine = presetsFor("espectrum", "1.4.15", &bad);
  CHECK(mine.size() == 1 && mine[0].name == "48K" && bad == 0);
  CHECK(presetsFor("espectrum", "1.3", &bad).empty() && presetsFor("espectrum", "snapshot", &bad).empty());
  // a file too big is not read
  f = fopen(path.c_str(), "wb");
  std::string big = a + std::string(PRESETS_MAX, '\n');
  CHECK(f && fwrite(big.data(), 1, big.size(), f) == big.size());
  if (f) fclose(f);
  CHECK(presetsRead("espectrum").empty());
  remove(path.c_str());
}

void testNvsEdit() {
  NvsEdit a = { false, "storage", "videomode", "u8", "007" };
  CHECK(nvsEditCheck(a).empty() && a.value == "7");
  NvsEdit b = { false, "storage", "videomode", "u8", "256" };
  CHECK(nvsEditCheck(b) == "value");
  NvsEdit c = { false, "storage", "a_key_too_long_x", "u8", "1" };
  CHECK(nvsEditCheck(c) == "key");
  NvsEdit d = { false, "", "k", "u8", "1" };
  CHECK(nvsEditCheck(d) == "space");
  NvsEdit e = { false, "storage", "k", "blob", "1" };
  CHECK(nvsEditCheck(e) == "type");
  NvsEdit f = { false, "storage", "romSet", "str", "line\nbreak" };
  CHECK(nvsEditCheck(f) == "value");
  NvsEdit g = { false, "storage", "k", "i32", "-2147483648" };
  CHECK(nvsEditCheck(g).empty());
  NvsEdit h = { true, "storage", "slog", "", "" };
  CHECK(nvsEditCheck(h).empty());

  std::string path = SD_ROOT "/nvs.edits";
  remove(path.c_str());
  CHECK(nvsEditsRead(path).empty());
  NvsEdit set1 = { false, "storage", "videomode", "u8", "2" };
  NvsEdit set2 = { false, "storage", "videomode", "u8", "1" };
  NvsEdit add = { false, "storage", "StartMsg", "str", "false" };
  CHECK(nvsEditsAdd(path, { set1, add }) && nvsEditsAdd(path, { set2, h }));
  std::vector<NvsEdit> parsed;
  std::string bad;
  auto parse = [&](std::string const & t) { return nvsEditsParse(t.data(), t.size(), parsed, bad); };
  CHECK(parse("set\tstorage\tvideomode\tu8\t2\r\nerase\tstorage\tslog\t\t\n\n") && parsed.size() == 2 &&
        parsed[1].erase);
  parsed.clear();
  CHECK(!parse("set\tstorage\tvideomode\tu8\t999\n") && bad == "value");
  CHECK(!parse("change\tstorage\tk\tu8\t1\n") && bad == "line");
  std::vector<NvsEdit> edits = nvsEditsRead(path);
  CHECK(edits.size() == 3 && edits[0].key == "StartMsg" && edits[1].value == "1" && edits[2].erase);

  std::vector<NvsSetting> s = { { "storage", "arch", "str", "48K" },
                                { "storage", "slog", "str", "true" },
                                { "storage", "videomode", "u8", "0" } };
  std::vector<bool> pending;
  std::vector<NvsSetting> few(s);
  roomTest() = [](size_t, size_t) { return false; };
  nvsEditsOverlay(few, edits, pending);  // no room for the new ones: what was there, with its marks
  roomTest() = nullptr;
  CHECK(few.size() == s.size() && pending.size() == s.size());
  nvsEditsOverlay(s, edits, pending);
  CHECK(s.size() == 4 && pending.size() == 4);
  CHECK(!pending[0] && pending[1] && s[1].type == "erase" && pending[2] && s[2].value == "1");
  CHECK(pending[3] && s[3].key == "StartMsg" && s[3].value == "false");

  // with no memory for the changes pending, they stay as they are
  bool noRoom = false;
  roomTest() = [](size_t, size_t) { return false; };
  CHECK(nvsEditsRead(path, &noRoom).empty() && noRoom);
  CHECK(!nvsEditsAdd(path, { add }) && !nvsEditsForget(path, "storage", "slog"));
  CHECK(!parse("erase\tstorage\tslog\t\t\n") && bad == "memory");
  roomTest() = nullptr;
  CHECK(nvsEditsRead(path, &noRoom).size() == 3 && !noRoom);
  // the longest line that is right, and one longer than any
  NvsEdit longest = { false, "namespace_of_15", "a_key_of_15_ch_", "str", std::string(255, 'x') };
  CHECK(nvsEditsAdd(path, { longest }) && nvsEditsRead(path).size() == 4);
  CHECK(nvsEditsForget(path, longest.space, longest.key) && nvsEditsRead(path).size() == 3);
  CHECK(!parse(std::string(5000, 'x')) && bad == "line");
  write(SD_ROOT "/long.edits", "erase\ta\tb\t\t\n" + std::string(5000, 'x') + "\n");
  CHECK(nvsEditsRead(SD_ROOT "/long.edits").empty());
  remove(SD_ROOT "/long.edits");

  CHECK(nvsEditsForget(path, "storage", "videomode") && nvsEditsRead(path).size() == 2);
  CHECK(nvsEditsForget(path, "", "") && nvsEditsRead(path).empty());
  FILE * gone = fopen(path.c_str(), "r");
  CHECK(!gone);
  if (gone) fclose(gone);
}

// The starts that failed in a row (starts.h)
void testStarts() {
  Starts s;
  memset(&s, 0xA5, sizeof(s));  // what the memory has after a power on
  CHECK(s.begin(false) == 0 && s.video == -1);
  s.picture(6, -3, 2, true, 1);
  // faults, one after another: the picture of the first ones is still known
  for (int i = 1; i <= STARTS_FAILED + 3; ++i) CHECK(s.begin(false) == i);
  CHECK(s.video == 6 && s.centerX == -3 && s.centerY == 2 && s.sync == 1 && s.lang == 1);
  s.again();  // a key: one more is enough
  CHECK(s.begin(false) == STARTS_FAILED - 1 && s.begin(false) == STARTS_FAILED);
  s.well();
  CHECK(s.begin(false) == 0 && s.begin(false) == 1);
  // restarts asked for, and faults with the menu working in between: they never add up
  for (int i = 0; i < 10; ++i) {
    s.well();
    CHECK(s.begin(false) == 0);
  }
  s.begin(false);
  CHECK(s.begin(true) == 0 && s.video == -1);  // switched off and on
  s.begin(false);
  s.count = 7;  // an emulator wrote over it
  CHECK(s.begin(false) == 0);
  for (int i = 0; i < 1000; ++i) s.begin(false);
  CHECK(s.begin(false) == 100);
}

// The last fault, kept on the card for the web page: its file read back, and counted
void testFault() {
  std::string path = std::string(SD_ROOT) + "/fault.txt";
  remove(path.c_str());
  FaultInfo f, back;
  CHECK(!faultLoad(back, path));
  f.version = "1.1.3";
  f.elf = "0123456789abcdef";
  f.where = "wifi";
  f.reason = 4;
  f.trace = "core 0, exception 4, at 40081c65 40093739";
  CHECK(faultParse(faultText(f), back) && back.version == "1.1.3" && back.elf == f.elf && back.where == "wifi" &&
        back.reason == 4 && back.trace == f.trace);
  CHECK(faultSave(f, path) && faultLoad(back, path) && back.count == 1);
  f.where = "menu";
  CHECK(faultSave(f, path) && faultLoad(back, path) && back.count == 2 && back.where == "menu");
  CHECK(!faultParse("version=1.1.3\r\nwhere=menu\r\n", back));  // no trace: not a fault
  CHECK(faultParse("# a note\r\ntrace=core 1, exception 2, at 400d1234\r\ncount=7\r\n", back) && back.count == 7 &&
        back.trace == "core 1, exception 2, at 400d1234");
  remove(path.c_str());
}
