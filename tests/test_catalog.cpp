// The images of the card as the menu shows them: the list, the versions and their names.
#include <algorithm>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "nvsedit.h"
#include "nvsread.h"

#include "catalog.h"
#include "charset.h"
#include "config.h"
#include "emulators.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "hidden.h"
#include "layout.h"
#include "logos.h"
#include "menu.h"
#include "offers.h"
#include "releases.h"
#include "room.h"
#include "store.h"
#include "test.h"
#include "video.h"

static void files(std::string const & dir, const char * prefix, const char * list) {
  std::stringstream in(list);
  std::string v;
  while (std::getline(in, v, '|')) write(dir + "/" + prefix + v + ".bin", "x");
}

// Cards with more images than fit in the memory of the board: the newest ones are listed
void testManyImages() {
  std::string dir = SD_ROOT "/.loader/firmwares/many";
  mkdir(dir.c_str(), 0777);
  int made = 0;
  for (int count : { 150, 500, 2000 }) {
    for (; made < count; ++made) {
      write(dir + "/MANY.1." + std::to_string(made) + ".bin", "x");
      write(dir + "/MANY.1." + std::to_string(made) + ".txt", "x");  // the others do not take a place
    }
    for (bool psram : { true, false }) {
      roomTest() = psram ? nullptr : +[](size_t, size_t) { return true; };
      long before = heapHeld();
      std::vector<Emulator> list = scanCatalog("many");
      long took = heapHeld() - before;
      size_t most = psram ? CATALOG_PSRAM : CATALOG_NO_PSRAM;
      size_t want = std::min<size_t>(count, most * 2 / 3);
      printf("  %d images%s: %d listed, %d KB\n", count, psram ? "" : " without PSRAM",
             list.empty() ? 0 : (int)list[0].versions.size(), (int)(took / 1024));
      CHECK(list.size() == 1 && list[0].versions.size() == want && catalogCut() == (want < (size_t)count));
      CHECK(list[0].versions[0].version == "1." + std::to_string(count - 1));
      CHECK(list[0].versions.back().version == "1." + std::to_string(count - want));
    }
  }
  // memory for 40 images and no more: stopped there, and the others of the card have their place too
  static int left;
  left = 200;
  roomTest() = [](size_t bytes, size_t) { return bytes < 4096 && --left > 0; };
  std::vector<Emulator> list = scanCatalog();
  CHECK(catalogCut() && !list.empty());
  // the list of the web page has every file
  std::string moved = SD_ROOT "/.loader/firmwares/mspx/many";
  rename(dir.c_str(), moved.c_str());
  bool cut = false;
  left = 0;
  CHECK(listFirmwares("mspx", cut).empty() && cut);
  roomTest() = nullptr;
  CHECK(listFirmwares("mspx", cut).size() == 2000 && cut);
  rename(moved.c_str(), dir.c_str());
  // one asked for by its id is found whatever its place
  roomTest() = [](size_t, size_t) { return true; };
  list = scanCatalog("many", "many/MANY.1.3");
  CHECK(list.size() == 1 && list[0].versions.size() == 1 && list[0].versions[0].version == "1.3" && !catalogCut());
  roomTest() = nullptr;
  for (int i = 0; i < made; ++i)
    for (const char * end : { ".bin", ".txt" }) remove((dir + "/MANY.1." + std::to_string(i) + end).c_str());
  rmdir(dir.c_str());
}

void testCatalog() {
  createFolders();
  std::string emu = SD_ROOT "/.loader/firmwares";
  CHECK(exists(emu + "/espectrum") && exists(emu + "/cpcesp") && exists(emu + "/mspx"));
  mkdir((emu + "/espectrum/Releases").c_str(), 0777);
  mkdir((emu + "/espectrum/Prereleases").c_str(), 0777);
  const char * pre = "1.0beta1|1.0beta2|1.0beta3|1.0beta4|1.0beta5.1|1.0beta5.2|1.0beta5.3|1.0beta5|1.0rc1|"
                     "1.0rc1.1.villena|1.0rc1.villena|1.0rc2|1.0rc2.pr1|1.0rc2.pr3|1.0rc2.pr3.1|1.0rc3|1.3.pr3|1."
                     "3.pr6|1.4.pr1|1.5.pr1|1.5.pr2|"
                     "1.5.pr3|1.5.pr4|1.5.rc1|1.5.rc2.1|1.5.rc3|1.5.rc4|1.5.rc5|1.5.rc6";
  files(emu + "/espectrum/Prereleases", "ESPectrum.", pre);
  files(emu + "/espectrum/Releases", "ESPectrum.", "1.0|1.1|1.2|1.3.2|1.4.11");
  write(emu + "/espectrum/Prereleases/firmware-1.4pr2-1.4pr3.upg", "x");
  files(emu + "/cpcesp", "CPCESP.",
        "0.84.1 alpha|0.85|0.85.pr1|0.85.pr2|0.85.pr3|0.86.pr1|0.90.pr1.1|0.90.pr1.2|"
        "0.90.pr1|0.90.pr2|0.90.pr3|0.90.pr4|0.90.pr5|0.90.pr8|0.90.pr9");
  write(emu + "/cpcesp/CPCESP 0.84.bin", "x");
  files(emu + "/mspx", "MSPX.", "0.1.alpha|0.27.683.1.alpha|0.27.683.alpha");

  std::vector<Emulator> list = scanCatalog();
  CHECK(list.size() == 3);
  CHECK(list[0].key == "espectrum" && list[1].key == "cpcesp" && list[2].key == "mspx");
  CHECK(order(list, "espectrum") ==
        "1.5.rc6|1.5.rc5|1.5.rc4|1.5.rc3|1.5.rc2.1|1.5.rc1|1.5.pr4|1.5.pr3|1.5.pr2|1.5.pr1|1.4.11|1.4pr3|1.4.pr1|1.3.2|"
        "1.3.pr6|1.3.pr3|1.2|1.1|1.0|1.0rc3|1.0rc2|1.0rc2.pr3.1|1.0rc2.pr3|1.0rc2.pr1|1.0rc1.1.villena|1.0rc1|1."
        "0rc1.villena|1.0beta5.3|"
        "1.0beta5.2|1.0beta5.1|1.0beta5|1.0beta4|1.0beta3|1.0beta2|1.0beta1");
  CHECK(order(list, "cpcesp") ==
        "0.90.pr9|0.90.pr8|0.90.pr5|0.90.pr4|0.90.pr3|0.90.pr2|0.90.pr1.2|0.90.pr1.1|0.90.pr1|0.86.pr1|0.85|"
        "0.85.pr3|0.85.pr2|0.85.pr1|0.84.1 alpha|0.84");
  CHECK(order(list, "mspx") == "0.27.683.1.alpha|0.27.683.alpha|0.1.alpha");
  CHECK(list[0].versions[defaultVersion(list[0])].version == "1.4.11");
  CHECK(list[1].versions[defaultVersion(list[1])].version == "0.85");
  CHECK(list[2].versions[defaultVersion(list[2])].version == "0.27.683.1.alpha");
  CHECK(list[2].versions[0].stage == STAGE_ALPHA && list[0].versions[defaultVersion(list[0])].stage == STAGE_RELEASE);
  // an update file named after its jump installs the last version
  Version const & jump = list[0].versions[11];
  CHECK(jump.version == "1.4pr3" && jump.app() && jump.stage == STAGE_PRERELEASE);
  CHECK(jump.id == "espectrum/firmware-1.4pr2-1.4pr3" && !list[0].versions[10].app());
  // one named as the images, and one without a version that takes the one of its folder
  mkdir((emu + "/espectrum/Patreon").c_str(), 0777);
  mkdir((emu + "/espectrum/Patreon/1.5.pr3").c_str(), 0777);
  write(emu + "/espectrum/Patreon/1.5.pr3/firmware.upg", "x");
  write(emu + "/espectrum/ESPectrum.1.4.15.upg", "x");
  write(emu + "/espectrum/firmware.upg", "x");
  {
    std::vector<Emulator> more = scanCatalog();
    std::string got;
    for (auto const & v : more[0].versions)
      if (v.app()) got += v.version + "=" + v.id + "|";
    CHECK(
        got ==
        "1.5.pr3=espectrum/1.5.pr3.firmware|1.4.15=espectrum/ESPectrum.1.4.15|1.4pr3=espectrum/firmware-1.4pr2-1.4pr3|"
        "firmware=espectrum/firmware|");
  }
  // names too long for the state record: listed, with an id of its size that tells them apart
  {
    std::string start = "/espectrum/ESPectrum.1.4.11 compilación de Año Nuevo con todos los parches y ñññññññññññññ ";
    write(emu + start + "uno.bin", "x");
    write(emu + start + "dos.bin", "x");
    std::string exact = "ESPectrum.1.4.12." + std::string(63 - 10 - 17, 'x');  // the longest that stays as it is
    write(emu + "/espectrum/" + exact + ".bin", "x");
    std::vector<Emulator> more = scanCatalog();
    std::vector<std::string> ids;
    bool same = false;
    for (auto const & v : more[0].versions) {
      if (v.path.find(start) != std::string::npos) ids.push_back(v.id);
      same = same || v.id == "espectrum/" + exact;
    }
    CHECK(same && ids.size() == 2 && ids[0] != ids[1]);
    for (auto const & id : ids) {
      CHECK(id.size() <= 63 && id[id.size() - 9] == '~' && emulatorKey(id) == "espectrum");
      CHECK(latin1(id).find('?') == std::string::npos);  // no letter cut in two
    }
    remove((emu + start + "uno.bin").c_str());
    remove((emu + start + "dos.bin").c_str());
    remove((emu + "/espectrum/" + exact + ".bin").c_str());
  }
  // names FAT does not take, as a zip can have them: an id that can be a folder, one for each
  {
    CHECK(fatName("ESPectrum 1.4 ñ (1).x ") == "ESPectrum 1.4 ñ (1).x " && fatName("a:b?") == "a_b_");
    CHECK(fatName("a\x7F\n\xFF\xC3") == "a____" && fatName("\xED\xA0\x80") == "___" && fatName("..") == ".._");
    std::string zips = ZIPS;
    std::string from = zips + "/names.zip", to = emu + "/espectrum/names.zip";
    write(to, read(from));
    std::vector<Emulator> more = scanCatalog();
    std::vector<std::string> ids;
    for (auto const & v : more[0].versions)
      if (v.path == to) {
        ids.push_back(v.id);
        std::string stem = v.id.substr(v.id.find('/') + 1);
        CHECK(fatName(stem) == stem && v.id.size() <= 63);
        // what an earlier loader left in the flash gives the same one
        std::string base = v.entry.substr(v.entry.rfind('/') + 1);
        std::string old = "espectrum/" + base.substr(0, base.size() - 4);
        if (old.size() <= 63)
          CHECK(safeId(old) == v.id);
        else
          CHECK(safeId(utf8Cut(old, 54) + v.id.substr(v.id.size() - 9)) == v.id);
        CHECK(safeId(v.id) == v.id);
      }
    std::sort(ids.begin(), ids.end());
    // one of the six starts with a dot: hidden
    CHECK(ids.size() == 5 && std::unique(ids.begin(), ids.end()) == ids.end());
    CHECK(safeId("espectrum/ESPectrum.1.5 .x.") == "espectrum/ESPectrum.1.5 .x." && safeId("") == "");
    remove(to.c_str());
  }
  remove((emu + "/espectrum/Patreon/1.5.pr3/firmware.upg").c_str());
  rmdir((emu + "/espectrum/Patreon/1.5.pr3").c_str());
  rmdir((emu + "/espectrum/Patreon").c_str());
  remove((emu + "/espectrum/ESPectrum.1.4.15.upg").c_str());
  remove((emu + "/espectrum/firmware.upg").c_str());

  // a file in a subfolder joins the same emulator
  mkdir(SD_ROOT "/.loader/firmwares/cpcesp/Betas", 0777);
  write(SD_ROOT "/.loader/firmwares/cpcesp/Betas/CPCESP.1.1.beta2.bin", "x");
  list = scanCatalog();
  CHECK(list.size() == 3 && list[1].key == "cpcesp" && list[1].versions.size() == 17);
  CHECK(list[1].versions[0].version == "1.1.beta2" && list[1].versions[0].stage == STAGE_BETA);
  CHECK(list[1].versions[0].id == "cpcesp/CPCESP.1.1.beta2");
  remove(SD_ROOT "/.loader/firmwares/cpcesp/Betas/CPCESP.1.1.beta2.bin");
  list = scanCatalog();
  CHECK(list[1].versions[0].id == "cpcesp/CPCESP.0.90.pr9");
  CHECK(emulatorKey(list[1].versions[0].id) == "cpcesp");

  // a partition table with SPIFFS marks the image as not compatible
  std::string old(0x8040, '\0');
  const char entry[4] = { (char)0xAA, 0x50, 0x01, (char)0x82 };
  old.replace(0x8000, 4, entry, 4);
  write(emu + "/mspx/MSPX.0.0.1.bin", old);
  list = scanCatalog();
  CHECK(!isCompatible(list[2].versions.back()));
  CHECK(isCompatible(list[2].versions.front()));
  // blocked only when the program uses SPIFFS (ESPectrum 1.0 betas), not when it keeps the partition
  // in its table without mounting it (1.0 rc2, rc3, 1.0); not read yet: blocked
  Version const & spiffs = list[2].versions.back();
  CHECK(spiffs.compat == COMPAT_SPIFFS && spiffs.features < 0 && layoutBlocked(spiffs) &&
        problem(spiffs) == PROBLEM_LAYOUT);
  spiffs.features = FEATURE_USES_SPIFFS;
  CHECK(layoutBlocked(spiffs));
  spiffs.features = 0;
  CHECK(!layoutBlocked(spiffs) && problem(spiffs) == PROBLEM_NONE);
  spiffs.features = -1;
  // an image that cannot be read now (gone, no memory to decompress it) is not marked unusable
  Version gone = list[2].versions.front();
  gone.path += ".gone";
  gone.compat = -1;
  CHECK(isCompatible(gone) && gone.compat == -1);
}

void testMenu() {
  std::vector<Emulator> list = scanCatalog();  // the files created by testCatalog
  // a few files alone, as the web page asks for them: each version as in the whole catalog
  for (auto const & e : list)
    for (auto const & v : e.versions) {
      Emulator one = scanFiles(e.key, { { v.path, v.fileSize, v.fileTime } });
      bool same = false;
      for (auto const & x : one.versions)
        same = same || (x.id == v.id && x.version == v.version && x.entry == v.entry && x.fileSize == v.fileSize);
      CHECK(same && one.key == e.key && one.title == e.title);
    }
  CHECK(scanFiles("espectrum", {}).versions.empty());
  Emulator const & zx = list[0];
  Emulator const & msx = list[2];

  CHECK(visibleVersions(zx, FILTER_ALL, "", "").size() == zx.versions.size());
  {
    // hidden versions: kept in a file of the card, out of the menu until all are asked for or one is kept in view
    const std::string a = zx.versions[0].id, b = zx.versions[1].id;
    const size_t all = zx.versions.size();
    CHECK(hiddenIds().empty() && markHidden(list) == 0);
    CHECK(setHidden(a, true) && setHidden(b, true) && setHidden(a, true));  // twice is once
    CHECK(read(HIDDEN_FILE) == a + "\n" + b + "\n" && markHidden(list) == 2);
    CHECK(zx.versions[0].hidden && zx.versions[1].hidden && !zx.versions[2].hidden);
    std::vector<int> shown = visibleVersions(zx, FILTER_ALL, a, b);  // loaded or default=: hidden all the same
    CHECK(shown.size() == all - 2 && shown[0] == 2);
    CHECK(snapVersion(shown, 0) == 2 && quickVersion(zx, FILTER_ALL, a, "") == 0);  // not listed, but it still boots
    hiddenKeep(a);
    CHECK(visibleVersions(zx, FILTER_ALL, "", "").size() == all - 1 && versionShown(zx.versions[0]));
    hiddenKeep("");
    hiddenView(true);
    CHECK(hiddenViewAll() && visibleVersions(zx, FILTER_ALL, "", "").size() == all);
    hiddenView(false);
    // an emulator with all of them hidden is not shown
    for (auto const & v : msx.versions) CHECK(setHidden(v.id, true));
    markHidden(list);
    CHECK(!emulatorShown(msx) && emulatorShown(zx) && visibleVersions(msx, FILTER_ALL, "", "").empty());
    hiddenKeep(msx.versions[0].id);
    CHECK(emulatorShown(msx));
    hiddenKeep("");
    for (auto const & v : msx.versions) CHECK(setHidden(v.id, false));
    CHECK(setHidden(b, false) && read(HIDDEN_FILE) == a + "\n");
    CHECK(setHidden(a, false) && !exists(HIDDEN_FILE) && setHidden(a, false));
    CHECK(!setHidden("", true) && !setHidden("a\nb", true));
    CHECK(markHidden(list) == 0 && visibleVersions(zx, FILTER_ALL, "", "").size() == all);
  }
  std::vector<int> stable = visibleVersions(zx, FILTER_RELEASE, "", "");
  CHECK(stable.size() == 5 && zx.versions[stable[0]].version == "1.4.11");
  CHECK(visibleVersions(zx, FILTER_RELEASE, zx.versions[0].id, "").size() == 6);  // the loaded one stays
  CHECK(visibleVersions(msx, FILTER_RELEASE, "", "").size() == 1);                // only the test file 0.0.1
  CHECK(visibleVersions(msx, FILTER_RC, "", "").empty());                         // nothing of that kind: nothing shown
  CHECK(visibleVersions(msx, FILTER_RC, msx.versions[0].id, "").size() == 1);     // but the loaded one
  CHECK(visibleVersions(msx, FILTER_ALPHA, "", "").size() == msx.versions.size() - 1);  // 0.0.1 is a release
  std::vector<int> rc = visibleVersions(zx, FILTER_RC, "", "");
  CHECK(rc.size() == 11 && zx.versions[rc[0]].version == "1.5.rc6" &&
        zx.versions[rc.back()].version == "1.0rc1.villena");
  CHECK(visibleVersions(zx, FILTER_PRERELEASE, "", "").size() == 11 &&
        visibleVersions(zx, FILTER_BETA, "", "").size() == 8);
  CHECK(zx.versions[0].stage == STAGE_RC && list[1].versions[0].stage == STAGE_PRERELEASE);

  std::vector<int> v = { 2, 5, 9 };
  CHECK(snapVersion(v, 5) == 5 && snapVersion(v, 3) == 5 && snapVersion(v, 0) == 2 && snapVersion(v, 20) == 9);
  CHECK(stepVersion(v, 9, 1, true) == 2 && stepVersion(v, 2, -1, true) == 9);
  CHECK(stepVersion(v, 5, 10, false) == 9 && stepVersion(v, 5, -10, false) == 2);

  int e = -1, n = -1;
  CHECK(findVersion(list, "CPCESP", e, n) && e == 1 && n == -1);
  CHECK(findVersion(list, "espectrum/1.4.11", e, n) && e == 0 && zx.versions[n].version == "1.4.11");
  CHECK(findVersion(list, "espectrum/espectrum.1.2", e, n) && zx.versions[n].version == "1.2");
  CHECK(!findVersion(list, "espectrum/9.9", e, n) && !findVersion(list, "amiga", e, n));

  CHECK(rememberedVersion(zx) == -1);
  rememberVersion(zx.versions[7].id);
  CHECK(rememberedVersion(zx) == 7 && rememberedVersion(msx) == -1);

  // number keys: default= of the emulator, then the loaded one, the last booted, the default
  std::string other = msx.versions[0].id;
  CHECK(quickVersion(zx, FILTER_ALL, zx.versions[3].id, zx.versions[5].id) == 5);
  CHECK(quickVersion(zx, FILTER_ALL, zx.versions[3].id, other) == 3);
  CHECK(quickVersion(zx, FILTER_ALL, other, "") == 7);
  CHECK(quickVersion(msx, FILTER_ALL, "", "") == defaultVersion(msx));
  int shown = quickVersion(zx, FILTER_RELEASE, "", "");
  CHECK(std::find(stable.begin(), stable.end(), shown) != stable.end());

  // a number key with something of its own: a version, or an emulator with the version above
  CHECK(numberVersion(list, "espectrum/1.4.11", other, "", e, n) && e == 0 && zx.versions[n].version == "1.4.11");
  CHECK(numberVersion(list, zx.versions[2].id, other, "", e, n) && e == 0 && n == 2);
  CHECK(numberVersion(list, "ESPectrum", zx.versions[3].id, "", e, n) && e == 0 && n == 3);
  CHECK(!numberVersion(list, "espectrum/9.9", other, "", e, n) && !numberVersion(list, "amiga", other, "", e, n));
  CHECK(!numberVersion(list, "", other, "", e, n) && !numberVersion({}, "espectrum", other, "", e, n));

  // without anything: 1 ESPectrum, 2 CPCESP and 3 MSPX, wherever they are in the list, and nothing the others
  CHECK(numberEmulator(list, 0) == 0 && list[numberEmulator(list, 1)].key == "cpcesp");
  std::vector<Emulator> some = { msx, zx };
  some[0].key = "coco";
  CHECK(numberEmulator(some, 0) == 1 && numberEmulator(some, 1) == -1 && numberEmulator(some, 2) == -1);
  for (int i : { -1, 3, 8, 99 }) CHECK(numberEmulator(list, i) == -1);
  CHECK(numberEmulator({}, 0) == -1);

  NumberKeys numbers;
  CHECK(!numbers.key(5, true) && numbers.key(5, false) == 5 && !numbers.key(5, false));          // when let go, once
  CHECK(!numbers.key(5, true) && !numbers.idle(5) && numbers.idle(0) == 5 && !numbers.idle(0));  // release lost
  numbers.key(1, true), numbers.key(0, true);  // a letter with it: the boot keys
  CHECK(!numbers.key(0, false) && !numbers.key(1, false));
  numbers.ignore(2);  // held since power on, repeated by the keyboard
  CHECK(!numbers.key(2, true) && !numbers.idle(2) && !numbers.key(2, false));
  CHECK(!numbers.key(2, true) && numbers.key(2, false) == 2);
  numbers.ignore(2);  // let go unseen
  CHECK(!numbers.idle(0) && !numbers.key(2, true) && numbers.key(2, false) == 2);

  isCompatible(msx.versions.front());
  isCompatible(msx.versions.back());
  saveCompatCache(list);
  std::vector<Emulator> again = scanCatalog();
  CHECK(again[2].versions.back().compat == 0 && again[2].versions.front().compat == 1);
  // an image that could not be read is not remembered as such: another one may come with its name
  again[2].versions.front().compat = COMPAT_UNREADABLE;
  again[2].versions.back().compat = -1;
  isCompatible(again[2].versions.back());
  saveCompatCache(again);
  again = scanCatalog();
  CHECK(again[2].versions.front().compat == -1 && again[2].versions.back().compat == 0);
}

// Extra emulators of loader.ini: parsed, kept by Config, in the catalogue, on the web page, offered
void testExtraEmulators() {
  EmulatorInfo e;
  CHECK(!parseExtraEmulator("", e) && !parseExtraEmulator("my emu", e) && !parseExtraEmulator("ESPectrum|x", e));
  CHECK(parseExtraEmulator(" MyEmu ", e) && e.key == "myemu" && e.title == "MyEmu" && e.extra && e.files.empty());
  CHECK(parseExtraEmulator(
            "myemu | My Emu | ZX Spectrum | 48K · 128K | someone/myemu | full.bin, full_lite.bin : lite ,", e) &&
        e.key == "myemu" && e.title == "My Emu" && e.system == "ZX Spectrum" && e.models == "48K · 128K" &&
        e.repo == "someone/myemu" && e.files.size() == 2 && e.files[0].first == "full.bin" &&
        e.files[0].second.empty() && e.files[1].first == "full_lite.bin" && e.files[1].second == "lite");
  CHECK(parseExtraEmulator("coupesp | CoupESP | SAM Coupé | | | | https://example.com/coupesp/manifest.json", e) &&
        e.repo.empty() && e.files.empty() && e.web == "https://example.com/coupesp/manifest.json" &&
        parseExtraEmulator("myemu", e) && e.web.empty());

  write(SD_ROOT "/loader.ini",
        "extra_emulator1=myemu|My Emu|ZX Spectrum|48K|someone/myemu|full.bin,full_lite.bin:lite\n"
        "extra_emulator2=other\nextra_emulator3=myemu|again\nextra_emulator33=toomany\nextra_emulator05=zero\nextra_"
        "emulator32=last\nextra_emulator4=bad name\n");
  Config c;
  c.load();
  // the web installers of the built-in emulators: given unless loader.ini says otherwise
  CHECK(c.emulatorWeb[0].find("/espectrum/manifest.json") != std::string::npos &&
        c.emulatorWeb[2].find("/mspx/manifest.json") != std::string::npos);
  CHECK(emulators().size() == 6 && emulators()[3].key == "myemu" && emulators()[5].key == "last" &&
        emulators()[4].key == "other" && emulatorIndex("MYEMU") == 3 && findEmulator("toomany") == nullptr);
  CHECK(c.save() && read(SD_ROOT "/loader.ini").find("extra_emulator1=myemu|My Emu") != std::string::npos);

  // the catalogue: its folder, after the built-in ones; the version after its name or its folder
  std::string dir = std::string(FIRMWARES_DIR) + "/myemu";
  mkdir(dir.c_str(), 0777);
  write(dir + "/My Emu.2606232359.bin", "x");
  write(dir + "/myemu-1.2.bin", "x");
  std::vector<Emulator> list = scanCatalog();
  auto m = std::find_if(list.begin(), list.end(), [](Emulator const & x) { return x.key == "myemu"; });
  CHECK(m != list.end() && m->title == "My Emu" && m->system == "ZX Spectrum" && m->models == "48K" &&
        m->versions.size() == 2 && m - list.begin() == (int)list.size() - 1);
  CHECK(versionOfId("myemu/My Emu.2606232359") == "2606232359" && versionOfId("myemu/myemu-1.2") == "1.2");
  CHECK(!firmwarePath("myemu/x.bin", true).empty() && firmwarePath("nothing/x.bin", true).empty());

  // the known images of the extra emulators: in a folder with another name too, when theirs is not there
  const DbEntry * coco = nullptr;
  for (int i = 0; i < dbCount(); ++i)
    if (std::string(dbEntry(i).emulator) == "coco" && std::string(dbEntry(i).version) == "0.24.0") coco = &dbEntry(i);
  CHECK(coco && coco->official && coco->origin == ORIGIN_GITHUB && coco->date == 20261126);
  auto check = [](const char * id, const uint8_t * sha) {
    Version v = { id, versionOfId(id), "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
    classify(v, sha);
    return std::make_pair((int)v.check, v.shown());
  };
  CHECK(check("myemu/firmware", coco->sha) == std::make_pair((int)CHECK_OFFICIAL, std::string("0.24.0")));
  CHECK(check("espectrum/firmware", coco->sha).first == CHECK_MISMATCH);
  std::vector<EmulatorInfo> more(emulators().begin() + 3, emulators().end());
  for (const char * line : { "coco|CoCo", "nes|NES", "amiga|Amiga 500" }) {
    EmulatorInfo e;
    CHECK(parseExtraEmulator(line, e));
    more.push_back(e);
  }
  std::vector<EmulatorInfo> before(emulators().begin() + 3, emulators().end());
  setExtraEmulators(std::move(more));
  CHECK(check("coco/firmware", coco->sha).first == CHECK_OFFICIAL &&
        check("myemu/firmware", coco->sha).first == CHECK_MISMATCH);
  const uint8_t changedImage[32] = { 1, 2, 3 };
  CHECK(check("coco/CoCo.0.24.0", changedImage).first == CHECK_MISMATCH);
  // a release its author replaces, always with the same name
  CHECK(check("nes/NES.#last", changedImage) == std::make_pair((int)CHECK_UNKNOWN, std::string("#last")));
  CHECK(versionOfId("amiga/Amiga 500.build-20261105-8c5ad37") == "build-20261105-8c5ad37");
  setExtraEmulators(std::move(before));

  // offers: the files of the list, the version from the tag, saved with it in the name
  auto release = [](const char * tag, bool pre, std::vector<std::string> names) {
    Release r;
    r.tag = tag;
    r.prerelease = pre;
    for (auto const & n : names) {
      ReleaseAsset a;
      a.name = n;
      a.size = 1;
      r.assets.push_back(a);
    }
    return r;
  };
  Installed have;
  have.files[4].insert("my emu.2606232359.bin");
  std::vector<Release> rel = { release("v2606232359", false, { "full.bin", "full_lite.bin", "firmware.upg" }) };
  std::vector<Offer> o = offersOf("someone/myemu", 4, rel, false, have);
  CHECK(o.size() == 2 && o[0].version == "2606232359" && o[0].file == "My Emu.2606232359.bin" &&
        o[0].state == OFFER_ON_CARD && o[0].asset == "full.bin" && o[1].version == "2606232359.lite" &&
        o[1].file == "My Emu.2606232359.lite.bin" && o[1].state == OFFER_NEW && targetKey(4) == "myemu" &&
        targetTitle(4) == "My Emu");
  // without a list: the .bin and .zip files named after it
  rel = { release("v3", false, { "other-3.bin", "other-3.zip", "firmware.bin" }) };
  o = offersOf("someone/other", 5, rel, false, have);
  CHECK(o.size() == 2 && o[0].version == "3" && o[0].file == "other-3.bin");

  remove((dir + "/My Emu.2606232359.bin").c_str());
  remove((dir + "/myemu-1.2.bin").c_str());
  rmdir(dir.c_str());
  remove(SD_ROOT "/loader.ini");
  setExtraEmulators({});
  CHECK(emulators().size() == 3);
}

// Logos on the card: checked whole before the menu uses them
void testLogos() {
  std::string ok = std::string("IMG2") + std::string("\x03\x00\x02\x00", 4) + std::string("\x04\xC3\x02\x00", 4);
  int w = 0, h = 0;
  CHECK(checkLogo((const uint8_t *)ok.data(), ok.size(), w, h) && w == 3 && h == 2);
  std::string shortOne = ok.substr(0, ok.size() - 2), zero = ok;
  zero[8] = 0;
  std::string big = std::string("IMG2") + std::string("\x61\x00\x01\x00", 4) + std::string("\x61\xC3", 2);  // 97 wide
  CHECK(!checkLogo((const uint8_t *)shortOne.data(), shortOne.size(), w, h) &&
        !checkLogo((const uint8_t *)zero.data(), zero.size(), w, h) &&
        !checkLogo((const uint8_t *)big.data(), big.size(), w, h) && !checkLogo(nullptr, 0, w, h));
  CHECK(logoPath("myemu") == LOGOS_DIR "/myemu.img" && logoPath("../x").empty() && logoPath("").empty());
  mkdir(LOGOS_DIR, 0777);
  write(LOGOS_DIR "/myemu.img", ok);
  write(LOGOS_DIR "/bad.img", shortOne);
  CHECK(readLogo("myemu") == ok && readLogo("bad").empty() && readLogo("none").empty());
  bool noRoom = false;
  roomTest() = [](size_t, size_t) { return false; };
  CHECK(readLogo("myemu", &noRoom).empty() && noRoom);
  roomTest() = nullptr;
  CHECK(readLogo("myemu", &noRoom) == ok && !noRoom);
  remove(LOGOS_DIR "/myemu.img");
  remove(LOGOS_DIR "/bad.img");
  rmdir(LOGOS_DIR);
}

// Versions in the order they were published: an undated one keeps its place next to the one under it
void testSortByDate() {
  auto v = [](const char * version, uint32_t date) {
    Version x = { std::string("e/") + version, version, "", STAGE_RELEASE, -1, CHECK_PENDING, nullptr };
    x.date = date;
    return x;
  };
  // sorted by version as scanCatalog leaves them: MSPX 0.27.683 was published before 0.1
  std::vector<Version> list = { v("0.27.683.1", 20260604), v("0.27.683", 20260602), v("0.1", 20260628) };
  sortByDate(list);
  CHECK(list[0].version == "0.1" && list[1].version == "0.27.683.1" && list[2].version == "0.27.683");
  std::vector<Version> zx = { v("1.5", 20261208), v("1.5.pr4", 20260405), v("1.5.pr3", 0),
                              v("1.5.pr2", 0),    v("1.4.15", 20260301),  v("1.4.14", 20251116) };
  sortByDate(zx);
  CHECK(zx[0].version == "1.5" && zx[2].version == "1.5.pr3" && zx[3].version == "1.5.pr2" &&
        zx[4].version == "1.4.15" && zx[5].version == "1.4.14");
}

void testFileFit() {
  std::string dir = std::string(SD_ROOT) + "/.loader", cache = dir + "/cache";
  mkdir(dir.c_str(), 0777);
  mkdir(cache.c_str(), 0777);
  std::string file = std::string(SD_ROOT) + "/ESPectrum.1.0rc1.hotfix1.bin";
  write(file, "an image");
  struct stat st;
  CHECK(stat(file.c_str(), &st) == 0);
  char hex[65] = "";
  for (int i = 0; i < dbCount(); ++i)  // 1.4.15 in the database: it does not read the ESPectrum+ keyboard
    if (std::string(dbEntry(i).emulator) == "espectrum" && std::string(dbEntry(i).version) == "1.4.15") {
      for (int k = 0; k < 32; ++k) snprintf(hex + k * 2, 3, "%02x", dbEntry(i).sha[k]);
      break;
    }
  std::string old = read(cache + "/fingerprints.cache");
  write(cache + "/fingerprints.cache", old + std::to_string((unsigned long)st.st_size) + " " +
                                           std::to_string((unsigned long)st.st_mtime) + " " + hex + " 0 " + file +
                                           "\n");
  HostBoard plain, plus;
  plus.zxBoard = plus.espectrumPlus = true;
  uint8_t sha[32];
  CHECK(cachedDigest(file, sha) && fileFit("espectrum", file, plain) == FIT_OK);
  CHECK(fileFit("espectrum", file, plus) == FIT_NO_KEYBOARD && fileFit("cpcesp", file, plain) == FIT_UNKNOWN);
  write(file, "another image, of another size");  // not the file the cache knows any more
  CHECK(!cachedDigest(file, sha) && fileFit("espectrum", file, plain) == FIT_UNKNOWN);
  write(cache + "/fingerprints.cache", old);
  remove(file.c_str());
}

// The search of a video mode: every mode the same times, the first one VGA, and it ends
void testVideoScan() {
  VideoScan scan;
  int times[VIDEO_COUNT] = {}, shown = 0;
  VideoMode first = scan.mode();
  CHECK(first == V_VGA400_60 && !isCrtMode(first));
  do ++times[scan.mode()], ++shown;
  while (scan.next() && shown < 1000);
  CHECK(shown == VideoScan::COUNT * 3);
  for (int m = 0; m < VIDEO_COUNT; ++m) CHECK(times[m] == (m == V_CRT384_2E ? 0 : 3));  // 2+E is the same as 1+E
  CHECK(scan.mode() == first);
}
