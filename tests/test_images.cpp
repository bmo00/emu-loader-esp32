// What is inside an image: its app, its fingerprint, the list of known ones and the custom ROMs.
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "binfile.h"
#include "btshare.h"
#include "catalog.h"
#include "config.h"
#include "customrom.h"
#include "emulators.h"
#include "files.h"
#include "fingerprint.h"
#include "layout.h"
#include "sha256.h"
#include "slotstate.h"
#include "store.h"
#include "test.h"
#include "updateskip.h"

// An app image: header, segments, checksum and SHA-256
static std::string appImage(std::vector<std::string> const & segments) {
  std::string a(24, 0);
  a[0] = (char)0xE9;
  a[1] = (char)segments.size();
  a[23] = 1;
  uint8_t sum = 0xEF;
  for (auto const & s : segments) {
    uint32_t head[2] = { 0x3F400000, (uint32_t)s.size() };
    a.append((const char *)head, 8);
    a += s;
    for (char c : s) sum ^= (uint8_t)c;
  }
  a.resize((a.size() / 16 + 1) * 16);
  a.back() = (char)sum;
  Sha256 sha;
  uint8_t digest[32];
  sha.update(a.data(), a.size());
  sha.final(digest);
  return a.append((const char *)digest, 32);
}

static bool goodImage(std::string const & a) {
  std::vector<std::string> segments;
  size_t at = 24;
  for (int i = 0; i < a[1]; ++i) {
    uint32_t size;
    memcpy(&size, a.data() + at + 4, 4);
    segments.push_back(a.substr(at + 8, size));
    at += 8 + size;
  }
  std::string again = appImage(segments);
  return again.size() == a.size() && again.compare(a.size() - 33, 33, a, a.size() - 33, 33) == 0;
}

// Reads the image through a RomPatch, as flashSync does
static bool patched(RomPatch & patch, size_t size, std::string & out) {
  out.assign(size, 0);
  for (size_t o = 0; o < size; o += 4096)
    if (!patch.read(o, (uint8_t *)&out[o], std::min<size_t>(4096, size - o))) return false;
  return true;
}

void testCustomRoms() {
  auto from = [](std::string const & data) {
    return Reader([&data](uint32_t o, uint8_t * d, uint32_t n) {
      if (o + n > data.size()) return false;
      memcpy(d, data.data() + o, n);
      return true;
    });
  };
  auto rom = [](size_t size, int seed) {
    std::string s(size, 0);
    for (size_t i = 0; i < size; ++i) s[i] = (char)(i * seed + i / 251);
    return s;
  };
  std::string rom48 = rom(0x4000, 7), rom128 = rom(0x8000, 11), romTk = rom(9000, 13);
  // the marks and the end of the image over the sectors of 4 KB: every way the first mark can be cut by the end
  // of one (at 3150 to 3160), and some more
  for (int shift = 0; shift < 4096; shift += shift >= 3148 && shift < 3163 ? 1 : 787) {
    std::string one = rom(5000 + shift, 3), two = rom(300, 5), free48(0x4000, '\xFF'), free128(0x8000, '\xFF');
    std::string data = one + "ESPR_TKX" + free48 + "ESPR_128" + free128 + two + "ESPR_48K" + free48;
    std::string image = appImage({ data, "", rom(777 + shift, 9) }), out;
    CHECK(goodImage(image));
    {
      RomPatch none(from(image), image.size());  // nothing chosen: the same image
      CHECK(patched(none, image.size(), out) && out == image && !none.placed(ROM_48K));
    }
    RomPatch all(from(image), image.size());
    all.set(ROM_48K, rom48.size(), from(rom48));
    all.set(ROM_128K, rom128.size(), from(rom128));
    all.set(ROM_TK, romTk.size(), from(romTk));
    CHECK(patched(all, image.size(), out) && goodImage(out) && !all.repeated());
    CHECK(all.placed(ROM_48K) && all.placed(ROM_128K) && all.placed(ROM_TK));
    std::string want = one + "ESPR_TKX" + romTk + std::string(0x4000 - romTk.size(), '\xFF') + "ESPR_128" + rom128 +
                       two + "ESPR_48K" + rom48;
    CHECK(out == appImage({ want, "", rom(777 + shift, 9) }));
  }
  std::string free48(0x4000, '\xFF'), out;
  std::string image = appImage({ rom(100, 3) + "ESPR_48K" + free48, rom(5000, 5) });
  {
    // a place the image does not have: the others still go in
    RomPatch p(from(image), image.size());
    p.set(ROM_TK, romTk.size(), from(romTk));
    CHECK(patched(p, image.size(), out) && out == image && !p.placed(ROM_TK));
  }
  {
    // an image without a SHA-256: only its checksum changes
    std::string bare = image.substr(0, image.size() - 32), want;
    bare[23] = 0;
    RomPatch p(from(bare), bare.size()), q(from(image), image.size());
    p.set(ROM_48K, rom48.size(), from(rom48));
    q.set(ROM_48K, rom48.size(), from(rom48));
    CHECK(patched(p, bare.size(), out) && patched(q, image.size(), want) && p.placed(ROM_48K));
    CHECK(out.compare(24, std::string::npos, want, 24, bare.size() - 24) == 0);
  }
  {
    // a damaged image does not come out as a good one
    std::string bad = image;
    bad[bad.size() - 2000] ^= 1;
    RomPatch p(from(bad), bad.size());
    p.set(ROM_48K, rom48.size(), from(rom48));
    CHECK(patched(p, bad.size(), out) && p.placed(ROM_48K) && !goodImage(out));
  }
  {
    // a ROM that cannot be read stops the flashing
    std::string cut = rom48.substr(0, 5000);
    RomPatch p(from(image), image.size());
    p.set(ROM_48K, rom48.size(), from(cut));
    CHECK(!patched(p, image.size(), out));
  }
  {
    // the place does not fit in its segment, and a mark twice
    std::string small = appImage({ rom(100, 3) + "ESPR_48K" + free48.substr(1), rom(50000, 5) });
    RomPatch p(from(small), small.size());
    p.set(ROM_48K, rom48.size(), from(rom48));
    CHECK(patched(p, small.size(), out) && out == small && !p.placed(ROM_48K));
    std::string two = appImage({ "ESPR_48K" + free48 + "ESPR_48K" + free48 });
    RomPatch q(from(two), two.size());
    q.set(ROM_48K, rom48.size(), from(rom48));
    CHECK(patched(q, two.size(), out) && q.repeated());
  }

  // the ROMs chosen, on the card
  CHECK(romSizeFits(ROM_48K, 1) && romSizeFits(ROM_48K, 0x4000) && !romSizeFits(ROM_48K, 0x4001) &&
        !romSizeFits(ROM_TK, 0));
  CHECK(romSizeFits(ROM_128K, 0x8000) && romSizeFits(ROM_128K, 0x4000) && !romSizeFits(ROM_128K, 0x4001));
  CHECK(romSlotByKey("tk") == ROM_TK && romSlotByKey("48") == -1);
  CHECK(hasCustomRoms("espectrum") && !hasCustomRoms("mspx"));
  CustomRoms none = loadCustomRoms();
  CHECK(!none.any() && !none.damaged && none.id == CustomRoms::NONE);
  std::string dir = SD_ROOT "/roms";
  mkdir(dir.c_str(), 0777);
  mkdir((dir + "/b").c_str(), 0777);
  write(dir + "/Gosh.ROM", rom48);
  write(dir + "/a tk.rom", romTk);
  write(dir + "/128.rom", rom128);
  write(dir + "/game.tap", "x");
  write(dir + "/._Gosh.rom", "x");
  CHECK(romChoose(ROM_48K, dir + "/128.rom") == ROM_FAILED && romChoose(ROM_48K, dir + "/not there.rom") == ROM_FAILED);
  CHECK(romChoose(ROM_48K, dir + "/Gosh.ROM") == ROM_OK && romChosen(ROM_48K).name == "Gosh.ROM");
  CustomRoms first = loadCustomRoms();
  CHECK(first.any() && first.rom[ROM_48K].size == 0x4000 && first.rom[ROM_TK].name.empty());
  // another one takes its place; one that does not fit leaves it
  CHECK(romChoose(ROM_48K, dir + "/a tk.rom") == ROM_OK && romChosen(ROM_48K).name == "a tk.rom");
  CHECK(romChoose(ROM_48K, dir + "/128.rom") == ROM_FAILED && romChosen(ROM_48K).name == "a tk.rom");
  CustomRoms second = loadCustomRoms();
  CHECK(second.any() && second.id != first.id);
  CHECK(romChoose(ROM_128K, dir + "/128.rom") == ROM_OK && loadCustomRoms().id != second.id);
  CHECK(romRemove(ROM_128K) && loadCustomRoms().id == second.id);
  // the same contents in another place are another selection
  CHECK(romRemove(ROM_48K) && romChoose(ROM_TK, dir + "/a tk.rom") == ROM_OK && loadCustomRoms().id != second.id);
  // a copy that was cut is left out
  write(romPath(ROM_TK, "a tk.rom"), "");
  CHECK(loadCustomRoms().damaged && !loadCustomRoms().any());
  CHECK(romRemove(ROM_TK) && !loadCustomRoms().damaged);
  // an upload that stopped is not a ROM
  write(romIncoming(ROM_TK), "x");
  CHECK(romChosen(ROM_TK).name.empty() && romPlace(ROM_TK, "x.rom") == ROM_OK && romChosen(ROM_TK).name == "x.rom");
  CHECK(romRemove(ROM_TK));

  // a 128K ROM of 16 KB is completed with the 48 BASIC of an ESPectrum of the card
  std::string basic = read(ZIPS "/basic48.rom"), plus2 = read(ZIPS "/plus2.rom");
  std::string half = rom(0x4000, 17), other = basic;
  other[5000] ^= 1;  // another ROM that starts the same
  write(dir + "/half.rom", half);
  const char * image1 = FIRMWARES_DIR "/espectrum/1.4.bin";
  write(image1, appImage({ rom(5000, 3) + other + rom(90, 5) }));
  CHECK(romChoose(ROM_128K, dir + "/half.rom") == ROM_NO_BASIC && romChosen(ROM_128K).name.empty());
  write(image1, appImage({ rom(5000, 3) + other + rom(90, 5) + basic + rom(3000, 7) }));
  CHECK(romChoose(ROM_128K, dir + "/half.rom") == ROM_OK);
  CustomRom joined = romChosen(ROM_128K);
  CHECK(joined.name == "half.rom" && joined.size == 0x8000 && joined.joined);
  CHECK(loadCustomRoms().rom[ROM_128K].crc == crc32Update(0, (half + basic).data(), 0x8000));
  // a whole one takes its place, and is not marked
  CHECK(romChoose(ROM_128K, dir + "/128.rom") == ROM_OK && !romChosen(ROM_128K).joined);
  // without the 48 BASIC, the one there stays; so it does with one cut on the card
  sdRemove(image1);
  CHECK(romChoose(ROM_128K, dir + "/half.rom") == ROM_NO_BASIC && romChosen(ROM_128K).name == "128.rom");
  write(romPath(ROM_128K, "128.rom"), half);
  CHECK(loadCustomRoms().damaged);
  CHECK(romRemove(ROM_128K));
  std::vector<uint8_t> got(BASIC48_SIZE);
  auto finds = [&](std::string const & data, uint64_t packed) {
    std::fill(got.begin(), got.end(), 0);
    return findBasic48(from(data), data.size(), got.data(), packed) &&
           memcmp(got.data(), basic.data(), got.size()) == 0;
  };
  // that of the +2, as it is and deflated, from every place of a sector it may be cut at; and one cut by the end
  CHECK(finds(rom(4090, 3) + plus2, BASIC48_PACKED) && !finds(rom(4090, 3) + plus2.substr(1), BASIC48_PACKED));
  CHECK(!finds(rom(90, 3) + plus2.substr(0, 0x3FFF), BASIC48_PACKED));
  for (const char * file : { ZIPS "/basic48.deflate", ZIPS "/plus2.deflate" }) {
    std::string packed = read(file);
    uint64_t start = 0;
    for (int i = 0; i < 8; ++i) start = start << 8 | (uint8_t)packed[i];
    for (int shift = 4080; shift < 4100; ++shift) CHECK(finds(rom(shift, 3) + packed + rom(99, 5), start));
    CHECK(!finds(rom(50, 3) + packed.substr(0, packed.size() - 9), start));
    // damaged: not taken, and the search goes on after it
    std::string bad = packed;
    bad[packed.size() / 2] ^= 4;
    CHECK(!finds(rom(50, 3) + bad, start) && finds(rom(50, 3) + bad + rom(20000, 5) + basic, start));
  }

  std::vector<SdEntry> list;
  CHECK(romEntries(dir, list) && list.size() == 5 && list[0].name == "b" && list[1].name == "128.rom" &&
        list[2].name == "a tk.rom" && list[3].name == "Gosh.ROM" && list[4].name == "half.rom");
  CHECK(!romEntries(dir + "/none", list));
  CHECK(romFolder() == SD_ROOT);
  rememberRomFolder(dir);
  CHECK(romFolder() == dir);
  rememberRomFolder(dir + "/gone");
  CHECK(romFolder() == SD_ROOT);
  sdRemove(dir);
  sdRemove(LOADER_DIR "/roms");
}

static void hex(const uint8_t * d, char * out) {
  for (int i = 0; i < 32; ++i) sprintf(out + i * 2, "%02x", d[i]);
}

void testFingerprint() {
  uint8_t d[32];
  char h[65];
  Sha256 a;
  a.update("abc", 3);
  a.final(d);
  hex(d, h);
  CHECK(std::string(h) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  Sha256 b;
  std::string m(1000000, 'a');
  for (size_t i = 0; i < m.size(); i += 777) b.update(m.data() + i, std::min<size_t>(777, m.size() - i));
  b.final(d);
  hex(d, h);
  CHECK(std::string(h) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

  // CPCESP 1.0 from the database, by its digest
  uint8_t cpc[32];
  const char * x = "cd20f7a06d38189fc9be879b51c40712ca25e1d508fb31348deae5a5e6bda3f8";
  for (int i = 0; i < 32; ++i) {
    unsigned v;
    sscanf(x + i * 2, "%2x", &v);
    cpc[i] = v;
  }
  CHECK(dbFind(cpc) && std::string(dbFind(cpc)->version) == "1.0" && dbFind(cpc)->official);
  Version v = { "cpcesp/copy", "copy", "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  CHECK(classify(v, cpc));
  CHECK(v.check == CHECK_OFFICIAL && v.shown() == "1.0");
  // what it needs and its partition layout come with it: the file is not read for them
  CHECK(v.compat == COMPAT_OK && (v.features & FEATURE_NEEDS_PSRAM) && (v.features & FEATURE_MCP_KEYBOARD));
  Version w = { "mspx/copy", "copy", "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  // a version found on GitHub, before it is downloaded: what the database says of it for a board
  // a board: PSRAM in KB, and an ESPectrum+ (which has a membrane)
  auto board = [](int psramKB, bool espectrumPlus, bool zxBoard = false) {
    HostBoard b;
    b.psramKB = psramKB;
    b.espectrumPlus = espectrumPlus;
    b.zxBoard = zxBoard || espectrumPlus;
    return b;
  };
  CHECK(versionFit("espectrum", "1.5", board(4096, true)) == FIT_OK &&
        versionFit("espectrum", "9.9", board(4096, false)) == FIT_UNKNOWN);
  // ESP-IDF stops 1.5 without PSRAM ("needed for external .bss segment"), not 1.4.15
  CHECK(versionFit("espectrum", "1.5", board(0, false)) == FIT_NO_PSRAM &&
        versionFit("mspx", "0.1", board(0, false)) == FIT_NO_PSRAM &&
        versionFit("espectrum", "1.4.15", board(0, false)) == FIT_OK);
  CHECK(versionFit("cpcesp", "1.0", board(0, false)) == FIT_NO_PSRAM &&
        versionFit("cpcesp", "1.0", board(4096, false)) == FIT_OK);
  CHECK(versionFit("espectrum", "1.4.15", board(4096, true)) == FIT_NO_KEYBOARD &&
        versionFit("espectrum", "1.4.15", board(4096, false)) == FIT_OK);
  CHECK(versionFit("espectrum", "1.0beta1", board(4096, false)) == FIT_OLD_LAYOUT &&
        versionFit("espectrum", "1.0rc1.hotfix1", board(4096, false)) == FIT_OLD_LAYOUT &&  // "1.0rc1.1"
        versionFit("espectrum", "villena.1.0rc1", board(4096, false)) == FIT_OLD_LAYOUT &&
        versionFit("espectrum", "villena.1.0rc1.hotfix1", board(4096, false)) == FIT_OLD_LAYOUT &&
        versionFit("espectrum", "1.0rc1.hotfix9", board(4096, false)) == FIT_UNKNOWN &&
        versionFit("espectrum", "1.0", board(4096, false)) == FIT_OK);  // 1.0 keeps the partition and does not use it
  CHECK(versionFit("cpcesp", "0.84.1", board(4096, false)) == FIT_OK);
  // MSPX does not read the ZX keyboard of any board, ESPectrum the membrane of an ESPectrum board
  CHECK(versionFit("mspx", "0.1", board(4096, true)) == FIT_NO_KEYBOARD &&
        versionFit("mspx", "0.1", board(4096, false, true)) == FIT_NO_KEYBOARD &&
        versionFit("mspx", "0.1", board(4096, false)) == FIT_OK);
  CHECK(versionFit("espectrum", "1.4.15", board(4096, false, true)) == FIT_OK);  // "0.84.1 alpha" in the database
  CHECK(!classify(w, cpc));                                                      // right file, wrong folder
  CHECK(w.check == CHECK_MISMATCH && !w.dbVersion && w.compat < 0);
  Version named = { "cpcesp/CPCESP.0.85", "0.85", "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  classify(named, d);  // name of a known version, other contents
  CHECK(named.check == CHECK_MISMATCH && named.shown() == "0.85");
  // the update file of ESPectrum 1.4.15 on GitHub, named firmware.upg: version and origin from the database
  const uint8_t upg[32] = { 0xa9, 0xf5, 0x63, 0x3c, 0x63, 0x51, 0xa7, 0xa5, 0x71, 0xe6, 0x41,
                            0x1f, 0x22, 0xe5, 0xd7, 0x2b, 0x42, 0xbf, 0x1a, 0xf7, 0xd5, 0xbe,
                            0x89, 0x87, 0x3c, 0x53, 0xd0, 0x0b, 0x59, 0x1a, 0x83, 0xe8 };
  Version app = { "espectrum/firmware", "firmware", "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  classify(app, upg);
  CHECK(app.check == CHECK_OFFICIAL && app.shown() == "1.4.15" && app.origin == ORIGIN_GITHUB);
  const uint8_t rc6[32] = {
    0x2a, 0x42, 0xcf, 0x5d, 0x02, 0xa1, 0x5f, 0xa7, 0x0a, 0x64, 0xd5, 0x40, 0xb3, 0x8f, 0x51, 0x12,
    0x07, 0x61, 0xdd, 0x5a, 0x68, 0xfb, 0x2f, 0x8b, 0x7c, 0xc6, 0x53, 0x9b, 0x84, 0x8b, 0x16, 0x20
  };  // ESPectrum 1.5.rc6, sent privately to the beta testers
  classify(app, rc6);
  CHECK(app.shown() == "1.5.rc6" && app.origin == ORIGIN_PRIVATE);
  CHECK(app.stage == STAGE_RC);  // the kind comes from the database too, not from the name "firmware"
  Version other = { "cpcesp/mine", "9.9", "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  classify(other, d);
  CHECK(other.check == CHECK_UNKNOWN);

  // the worker finishes the files and the cache restores the result
  std::vector<Emulator> list = scanCatalog();
  FingerprintWorker fw;
  int steps = 0;
  while (!fw.idle(list) && steps < 10000) {
    fw.step(list, nullptr, 3);
    ++steps;
  }
  CHECK(fw.idle(list));
  // the test files carry real version names with other contents
  for (auto const & e : list)
    for (auto const & v : e.versions)
      CHECK(v.check == (v.version == "0.0.1" || v.version == "1.4pr3" ? CHECK_UNKNOWN : CHECK_MISMATCH));
  write(list[1].versions[0].path, std::string("changed"));
  std::vector<Emulator> again = scanCatalog();
  loadFingerprints(again);
  CHECK(again[1].versions[0].check == CHECK_PENDING && again[1].versions[1].check == CHECK_MISMATCH);
  CHECK(again[1].versions[1].features == 0);  // restored from the cache too

  // the digest the worker keeps is the one of the file, also when it is read in several steps
  std::string abcPath = SD_ROOT "/.loader/firmwares/mspx/MSPX.8.0.alpha.bin";
  write(abcPath, "abc");
  std::vector<Emulator> withAbc = scanCatalog();
  FingerprintWorker digester;
  for (int i = 0; i < 10000 && !digester.idle(withAbc); ++i) digester.step(withAbc, nullptr, 2);
  CHECK(
      read(CACHE_DIR "/fingerprints.cache").find("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") !=
      std::string::npos);
  remove(abcPath.c_str());

  // what an image needs, found in its text even across two pieces of the read
  std::string dir = SD_ROOT "/.loader/firmwares/mspx";
  std::string image(10000, 'x');
  image.replace(4096 - 4, 8, "MCP23017");  // split over the first 4 KB piece
  image.replace(7000, 28, "Failed to init external RAM!");
  write(dir + "/MSPX.9.0.alpha.bin", image);
  write(dir + "/MSPX.9.1.alpha.bin", std::string(5000, 'y'));
  std::vector<Emulator> scanned = scanCatalog();
  FingerprintWorker worker;
  for (int n = 0; !worker.idle(scanned) && n < 10000; ++n) worker.step(scanned, nullptr, 4096);
  Version const *needs = nullptr, *plain = nullptr;
  for (auto const & v : scanned[2].versions) {
    if (v.version == "9.0.alpha") needs = &v;
    if (v.version == "9.1.alpha") plain = &v;
  }
  CHECK(needs && plain && needs->features == (FEATURE_NEEDS_PSRAM | FEATURE_MCP_KEYBOARD) && plain->features == 0);
  // Bluetooth in an image: Bluepad32, and the joystick slots of ESPectrum 1.5
  write(dir + "/MSPX.9.2.alpha.bin",
        std::string(3000, 'z') + "Bluepad32 (C) 2016" + std::string(3000, 'z') + "btGP1MAC");
  write(dir + "/MSPX.9.3.alpha.bin", std::string(3000, 'z') + "Bluepad32" + std::string(100, 'z'));
  write(dir + "/MSPX.9.4.alpha.bin", std::string(3000, 'z') + "Kbd / DB9 adapter" + std::string(100, 'z'));
  write(dir + "/MSPX.9.5.alpha.bin", std::string(3000, 'z') + "rst_button" + std::string(100, 'z'));
  std::vector<Emulator> bt = scanCatalog();
  FingerprintWorker btWorker;
  for (int n = 0; !btWorker.idle(bt) && n < 10000; ++n) btWorker.step(bt, nullptr, 4096);
  int slots = -1, keys = -1, db9 = -1;
  for (auto const & v : bt[2].versions) {
    if (v.version == "9.2.alpha") slots = v.features;
    if (v.version == "9.3.alpha") keys = v.features;
    if (v.version == "9.4.alpha") db9 = v.features;
    if (v.version == "9.5.alpha") CHECK(v.features == FEATURE_RST_BUTTON);  // the hardware reset button setting
  }
  CHECK(db9 == FEATURE_DB9_ADAPTER);  // the DB9 adapter as second PS/2 device: CPCESP 1.0.rc2 on, MSPX 0.1
  CHECK(slots == (FEATURE_BLUETOOTH | FEATURE_BT_SLOTS) && keys == FEATURE_BLUETOOTH);
  CHECK(btShareWith("mspx", slots) == BT_SHARE_SLOTS && btShareWith("cpcesp", keys) == BT_SHARE_KEYS);
  CHECK(btShareWith("espectrum", 0) == BT_SHARE_NONE && btShareWith("cpcesp", FEATURE_NEEDS_PSRAM) == BT_SHARE_NONE);
  CHECK(btShareWith("espectrum", -1) == BT_SHARE_SLOTS && btShareWith("cpcesp", -1) == BT_SHARE_NONE);  // not read yet
  remove((dir + "/MSPX.9.2.alpha.bin").c_str());
  remove((dir + "/MSPX.9.3.alpha.bin").c_str());
  remove((dir + "/MSPX.9.4.alpha.bin").c_str());
  remove((dir + "/MSPX.9.5.alpha.bin").c_str());
  hostBoard = HostBoard();
  CHECK(problem(*needs) == PROBLEM_NONE && problem(*plain) == PROBLEM_NONE);  // board not known
  hostBoard.psramKB = 0;
  CHECK(problem(*needs) == PROBLEM_PSRAM && !bootable(*needs) && problem(*plain) == PROBLEM_NONE);
  Version cpc84{}, mspx{};  // CPCESP needs PSRAM by the emulator, read or not
  cpc84.id = "cpcesp/CPCESP 0.84";
  cpc84.version = "0.84";
  cpc84.compat = 1;
  cpc84.features = -1;
  mspx = cpc84;
  mspx.id = "mspx/MSPX.0.1.alpha";
  mspx.version = "0.1.alpha";
  CHECK(problem(cpc84) == PROBLEM_PSRAM && problem(mspx) == PROBLEM_NONE);
  cpc84.features = 0;
  cpc84.dbVersion = "1.0";
  CHECK(problem(cpc84) == PROBLEM_PSRAM);
  hostBoard.psramKB = 4096;
  hostBoard.espectrumPlus = hostBoard.zxBoard = true;
  // an ESPectrum+: the images that read its keyboard (the text of the MCP23017), as ESPectrum images
  Version mcp = *needs, noMcp = *plain;
  mcp.id = "espectrum/ESPectrum.9.0";
  noMcp.id = "espectrum/ESPectrum.9.1";
  CHECK(problem(mcp) == PROBLEM_NONE && problem(noMcp) == PROBLEM_KEYBOARD && bootable(noMcp));
  // MSPX reads no ZX keyboard, its text of the MCP23017 included; with another keyboard, no warning
  CHECK(problem(*needs) == PROBLEM_KEYBOARD && problem(mspx) == PROBLEM_KEYBOARD && bootable(*needs));
  hostBoard.otherKeyboard = true;
  CHECK(problem(*needs) == PROBLEM_NONE && problem(noMcp) == PROBLEM_NONE);
  // an ESPectrum: the membrane is read by all but MSPX
  hostBoard.espectrumPlus = hostBoard.otherKeyboard = false;
  CHECK(problem(noMcp) == PROBLEM_NONE && problem(*plain) == PROBLEM_KEYBOARD);
  hostBoard = HostBoard();
  remove((dir + "/MSPX.9.0.alpha.bin").c_str());
  remove((dir + "/MSPX.9.1.alpha.bin").c_str());
}

// The list of known images of the card (/.loader/firmware.db): used when newer than the one built in,
// with only its lines that differ kept. Last of the tests: the list in use stays that of the card.
void testDbFile() {
  std::string list = read("tools/firmware.db"), first, path = std::string(SD_ROOT) + "/firmware.db";
  for (size_t p = 0; p < list.size();) {  // the first line of an image, as it is built in
    size_t e = list.find('\n', p);
    std::string line = list.substr(p, e - p);
    p = e + 1;
    if (!line.empty() && line[0] != '#') {
      first = line;
      break;
    }
  }
  uint32_t built = dbBuiltInRevision();
  CHECK(!first.empty() && dbRevision() == built && !dbFromCard());
  auto head = [](uint32_t revision, int format = DB_FORMAT) {
    return "# emu-loader-esp32 firmware.db format " + std::to_string(format) + " revision " + std::to_string(revision) +
           "\n# sha256,emulator,... " + std::string(900, '.') + "\n";  // the columns: a long comment
  };
  std::string fresh = std::string(64, 'a') + ",mspx,0.2.alpha,known,web,alpha,20270101,psram+bluetooth,ok\n";
  // 1.4.15 now needing PSRAM: a line the built-in list has otherwise
  std::string changed;
  for (int i = 0; i < dbCount(); ++i)
    if (std::string(dbEntry(i).emulator) == "espectrum" && std::string(dbEntry(i).version) == "1.4.15") {
      char hex[65];
      for (int k = 0; k < 32; ++k) snprintf(hex + k * 2, 3, "%02x", dbEntry(i).sha[k]);
      changed = std::string(hex) + ",espectrum,1.4.15,official,github,release,20260301,psram+db9+rstbutton,ok\n";
      break;
    }
  CHECK(!changed.empty());
  write(path, head(built + 1) + first + "\n" + changed + fresh);
  DbFileInfo info;
  CHECK(dbCheckFile(path, info) && info.revision == built + 1 && info.lines == 3 && info.differ == 2);
  // not newer, another format, broken lines: not used
  write(path, head(built) + fresh);
  CHECK(!dbUseFile(path, info) && info.error == "not newer" && !dbFromCard());
  write(path, head(built + 1, DB_FORMAT + 1) + fresh);
  CHECK(!dbCheckFile(path, info) && info.error.find("format") == 0);
  write(path, head(built + 1) + std::string(300, 'x') + "\n");  // a line of an image that long is not one
  CHECK(!dbCheckFile(path, info) && info.error == "line 3 too long");
  write(path, head(built + 1) + "xyz,mspx,0.2\n");
  CHECK(!dbCheckFile(path, info) && info.error == "line 3 not valid");
  write(path, head(built + 1) + std::string(64, 'b') + ",mspx,0.2,known,web,alpha,,laser,ok\n");
  CHECK(!dbCheckFile(path, info));
  write(path, "sha256,emulator\n" + fresh);
  CHECK(!dbCheckFile(path, info) && info.error == "no header");
  write(path, head(built + 1));
  CHECK(!dbCheckFile(path, info) && info.error == "empty");
  // used: the new image is known, the changed one says what it needs now, the rest as built in
  int before = dbCount();
  write(path, head(built + 1) + first + "\n" + changed + fresh);
  CHECK(dbUseFile(path, info) && dbFromCard() && dbRevision() == built + 1 && dbCount() == before + 1);
  uint8_t sha[32];
  memset(sha, 0xaa, sizeof(sha));
  CHECK(dbFind(sha) && std::string(dbFind(sha)->version) == "0.2.alpha" &&
        dbFind(sha)->needs == (FEATURE_NEEDS_PSRAM | FEATURE_BLUETOOTH));
  HostBoard noPsram;
  noPsram.psramKB = 0;
  CHECK(versionFit("mspx", "0.2", noPsram) == FIT_NO_PSRAM &&
        versionFit("espectrum", "1.4.15", noPsram) == FIT_NO_PSRAM);
  CHECK(!dbUseFile(path, info));  // the same revision again: nothing to do
  dbUseBuiltIn();                 // back to the list built in, and the card list can be used again
  CHECK(!dbFromCard() && dbRevision() == built && dbCount() == before && !dbFind(sha));
  CHECK(dbUseFile(path, info) && dbFromCard());
  dbUseBuiltIn();
  // a board without PSRAM keeps only the first new lines of a list with hundreds of them
  std::string many;
  for (int i = 0; i < 300; ++i) {
    char hex[65];
    snprintf(hex, sizeof(hex), "%064x", i + 1);
    many += std::string(hex) + ",mspx,9." + std::to_string(i) + ",known,web,release,20270101,,ok\n";
  }
  write(path, head(built + 1) + many);
  dbKeepMost(DB_KEEP_NO_PSRAM);
  CHECK(dbUseFile(path, info) && info.lines == 300 && info.differ == 300 &&
        dbCount() == before + (int)DB_KEEP_NO_PSRAM);
  memset(sha, 0, sizeof(sha));
  sha[31] = 1;
  CHECK(dbFind(sha) && std::string(dbFind(sha)->version) == "9.0" && std::string(dbFind(sha)->emulator) == "mspx");
  sha[31] = DB_KEEP_NO_PSRAM + 1;
  CHECK(!dbFind(sha));
  dbUseBuiltIn();
  dbKeepMost(100000);
  CHECK(dbUseFile(path, info) && dbCount() == before + 300 && dbFind(sha));
  dbUseBuiltIn();
  remove(path.c_str());
  // what the web installer says of the list it publishes
  DbRemote r;
  std::string hex(64, 'c');
  CHECK(dbRemoteInfo("{\"format\": 1, \"revision\": 2027010101, \"lines\": 158, \"size\": 17000, \"sha256\": \"" + hex +
                         "\"}",
                     r) &&
        r.format == 1 && r.revision == 2027010101u && r.lines == 158 && r.size == 17000 && r.sha256 == hex);
  CHECK(!dbRemoteInfo("{\"format\":1,\"revision\":5}", r) && !dbRemoteInfo("<html>", r));
}

// The app of an image: the good ones are found wherever they are, and the damaged ones are told before the flash
void testFindApp() {
  const std::string path = SD_ROOT "/app.bin";
  auto find = [&](std::string const & data, AppPlace & a, bool checksum = true) {
    write(path, data);
    BinFile f;
    CHECK(f.open(path));
    a = AppPlace();
    return findApp(f, a, checksum);
  };
  std::string desc(256, 0);
  const uint32_t magic = 0xABCD5432;
  memcpy(&desc[0], &magic, 4);
  desc.replace(48, strlen(LOADER_PROJECT), LOADER_PROJECT);
  std::string big;
  for (int i = 0; i < 20000; ++i) big += (char)(i * 7 + i / 251);
  const std::string app = appImage({ desc + big, "abc", big.substr(0, 5001) });
  AppPlace a;
  for (bool checksum : { true, false }) {
    CHECK(find(app, a, checksum) == APP_GOOD && a.start == 0 && a.length == app.size() && a.project == LOADER_PROJECT);
    CHECK(find(app + std::string(9999, (char)0xFF), a, checksum) == APP_GOOD && a.length == app.size());
  }
  // small segments, one that ends inside what is read with the header
  const std::string small = appImage({ "ab", "", "cdefg" });
  CHECK(find(small, a) == APP_GOOD && a.length == small.size() && a.project.empty());
  std::string plain = app.substr(0, app.size() - 32);  // without its SHA-256
  plain[23] = 0;
  CHECK(find(plain, a) == APP_GOOD && a.length == plain.size());

  std::string bad = app;
  bad[9000] ^= 1;
  CHECK(find(bad, a) == APP_BAD && find(bad, a, false) == APP_GOOD);
  bad = app;
  bad[12] = 9;  // ESP32-S3
  CHECK(find(bad, a) == APP_OTHER_CHIP);
  for (int count : { 0, 17, 255 }) {
    bad = app;
    bad[1] = (char)count;
    CHECK(find(bad, a) == APP_BAD);
  }
  for (uint32_t length : { 0xFFFFFFFFu, 0xFFFFFFF0u, 0x80000000u, (uint32_t)app.size() }) {
    bad = app;
    memcpy(&bad[28], &length, 4);  // of the first segment: with 32 bits its end came back to the start
    CHECK(find(bad, a) == APP_BAD && find(bad, a, false) == APP_BAD);
  }
  for (size_t cut : { (size_t)0, (size_t)1, (size_t)31, (size_t)40, (size_t)9000, app.size() - 33, app.size() - 1 })
    CHECK(find(app.substr(0, cut), a) == APP_BAD);

  // merged: a table, the first place empty, and the app in the next one
  auto row = [](uint8_t type, uint8_t subtype, uint32_t at) {
    std::string r(32, 0);
    r[0] = (char)0xAA;
    r[1] = 0x50;
    r[2] = (char)type;
    r[3] = (char)subtype;
    memcpy(&r[4], &at, 4);
    return r;
  };
  std::string flash(0x10000, (char)0xFF);
  auto merged = [&](std::string const & table, std::string const & rest) {
    std::string m = flash;
    m.replace(0x8000, table.size(), table);
    return m + rest;
  };
  CHECK(find(merged(row(1, 2, 0x9000) + row(0, 0, 0x10000), app), a) == APP_GOOD && a.start == 0x10000 &&
        a.length == app.size() && a.project == LOADER_PROJECT);
  // only its project, as before anything else is looked at: also of one that is not whole
  auto project = [&](std::string const & data) {
    write(path, data);
    BinFile f;
    CHECK(f.open(path));
    return imageProject(f);
  };
  CHECK(project(app) == LOADER_PROJECT && project(app.substr(0, 9000)) == LOADER_PROJECT);
  CHECK(project(merged(row(1, 2, 0x9000) + row(0, 0, 0x10000), app)) == LOADER_PROJECT);
  CHECK(project(small).empty() && project("").empty() && project(merged(row(0, 0, 0xFFFFFFF0), app)).empty());
  const std::string two = merged(row(0, 0, 0x10000) + row(0, 16, 0x20000), std::string(0x10000, (char)0xFF) + app);
  CHECK(find(two, a) == APP_GOOD && a.start == 0x20000);
  CHECK(find(merged(row(0, 0, 0xFFFFFFF0), app), a) == APP_BAD);
  // a table without an end: only its place is read, and what comes after it is not a part of it
  std::string endless;
  while (endless.size() < 0x8000) endless += row(1, endless.size() / 32 == 95 ? 0x82 : 2, 0x9000);
  CHECK(find(merged(endless, app), a) == APP_BAD);
  Version v = { "mspx/x", "x", path, STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
  CHECK(isCompatible(v) && v.compat == COMPAT_OK);
  std::string old = merged(row(1, 0x82, 0x9000), app);
  write(path, old);
  v.compat = -1;
  CHECK(!isCompatible(v) && v.compat == COMPAT_SPIFFS);

  // bigger than any flash: neither read nor given a fingerprint
  write(path, app);
  CHECK(truncate(path.c_str(), MAX_IMAGE + 1) == 0);
  BinFile f;
  CHECK(f.open(path) && findApp(f, a, true) == APP_BAD);
  v.compat = -1;
  CHECK(!isCompatible(v) && v.compat == COMPAT_UNREADABLE);
  std::vector<Emulator> list(1);
  list[0].key = "mspx";
  list[0].versions.push_back(v);
  Version zipped = v;
  zipped.path = ZIPS "/huge.zip";
  zipped.entry = "MSPX.0.60.alpha.bin";
  list[0].versions.push_back(zipped);
  FingerprintWorker worker;
  int steps = 0;
  while (!worker.idle(list) && steps < 100) worker.step(list, nullptr, 65536), ++steps;
  CHECK(steps == 2 && list[0].versions[0].check == CHECK_UNKNOWN && list[0].versions[1].check == CHECK_UNKNOWN);
  list[0].versions[1].compat = -1;
  CHECK(!isCompatible(list[0].versions[1]));

  // an update that cannot be deleted is noted down; another one, or the same size with other contents, is not it
  const std::string note = SD_ROOT "/update.skip";
  write(path, app);
  CHECK(!updateSkipped(path, note) && skipUpdate(path, note) && updateSkipped(path, note));
  bad = app;
  bad[200] ^= 1;
  write(path, bad);
  CHECK(!updateSkipped(path, note));
  write(path, app + "x");
  CHECK(!updateSkipped(path, note));
  write(path, "");
  CHECK(skipUpdate(path, note) && updateSkipped(path, note));
  remove(path.c_str());
  CHECK(!updateSkipped(path, note) && !skipUpdate(path, note));
  remove(note.c_str());

  // what macOS adds to a zip is no image
  CHECK(zipImage("a.bin") && zipImage("x.y/A.UPG") && !zipImage("a.txt") && !zipImage("._a.bin") &&
        !zipImage("x/.a.bin") && !zipImage("__MACOSX/a.bin") && !zipImage("x/__MACOSX/a.bin") &&
        zipImage("MY__MACOSX/a.bin") && !zipImage(""));
  const std::string mac = SD_ROOT "/.loader/firmwares/mspx/macos.zip";
  write(mac, read(ZIPS "/macos.zip"));
  Emulator found = scanFile("mspx", mac);
  CHECK(found.versions.size() == 1 && found.versions[0].id == "mspx/MSPX.0.53.alpha");
  CHECK(checkContent(mac, "macos.zip") == CONTENT_OK);
  remove(mac.c_str());
}
