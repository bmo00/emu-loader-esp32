// PC tests of the parts that do not depend on the ESP32: catalogue, loader.ini and card storage.
#include <algorithm>
#include <map>
#include <memory>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

#include "nvsedit.h"
#include "nvsread.h"

#include "binfile.h"
#include "bootrecord.h"
#include "btshare.h"
#include "cardfile.h"
#include "catalog.h"
#include "charset.h"
#include "config.h"
#include "customrom.h"
#include "emulators.h"
#include "fatfree.h"
#include "fatsweep.h"
#include "faultlog.h"
#include "files.h"
#include "fingerprint.h"
#include "flashsync.h"
#include "hid.h"
#include "layout.h"
#include "logos.h"
#include "manifest.h"
#include "menu.h"
#include "net_i18n.h"
#include "offers.h"
#include "osk.h"
#include "pad.h"
#include "ratelimit.h"
#include "releases.h"
#include "resume.h"
#include "room.h"
#include "secret.h"
#include "sha256.h"
#include "slots.h"
#include "slotstate.h"
#include "starts.h"
#include "store.h"
#include "themes.h"
#include "updateskip.h"
#include "versions.h"
#include "video.h"
#include "zipedit.h"

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      printf("FAIL line %d: %s\n", __LINE__, #x);                                                                      \
      ++failures;                                                                                                      \
    }                                                                                                                  \
  } while (0)

static void write(std::string const & path, std::string const & data) {
  FILE * f = fopen(path.c_str(), "wb");
  if (!f) {
    printf("cannot write %s\n", path.c_str());
    exit(2);
  }
  fwrite(data.data(), 1, data.size(), f);
  fclose(f);
}

static std::string read(std::string const & path) {
  std::string s;
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return s;
  int c;
  while ((c = fgetc(f)) != EOF) s += (char)c;
  fclose(f);
  return s;
}

static bool exists(std::string const & path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0;
}

// Versions of an emulator folder, in menu order, separated by '|'
static std::string order(std::vector<Emulator> const & list, const char * key) {
  std::string s;
  for (auto const & e : list)
    if (e.key == key)
      for (auto const & v : e.versions) s += (s.empty() ? "" : "|") + v.version;
  return s;
}

static void files(std::string const & dir, const char * prefix, const char * list) {
  std::stringstream in(list);
  std::string v;
  while (std::getline(in, v, '|')) write(dir + "/" + prefix + v + ".bin", "x");
}

// the heap taken, at the end of this file
static long heapHeld();
static void heapStart();
static long heapTaken(long start);

// Cards with more images than fit in the memory of the board: the newest ones are listed
static void testManyImages() {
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

static void testCatalog() {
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

// The flash of the board, for config.cpp
static std::map<std::string, std::string> secrets;
static bool secretsFail = false;
std::string secretRead(const char * key) { return secrets.count(key) ? secrets[key] : ""; }
bool secretWrite(const char * key, std::string const & value) {
  if (!secretsFail) secrets[key] = value;
  return !secretsFail;
}

// The passwords of the WiFi: in the flash, or in loader.ini if the user puts them there
static void testPasswords() {
  const std::string ini = SD_ROOT "/loader.ini";
  auto has = [&](const char * text) { return read(ini).find(text) != std::string::npos; };
  auto start = [](Config & c) {
    c.load();
    c.movePasswords();
    c.readPasswords();
  };
  // a file of an earlier version, and a flash that cannot be written: nothing is lost
  write(ini, "; mine\nwifi_ssid=Home\nwifi_password=old;pass\nap_password=ownpass12\nlog=1\n");
  secretsFail = true;
  {
    Config c;
    start(c);
    CHECK(c.wifiPassword == "old;pass" && has("\nwifi_password=old;pass\n") && c.save() &&
          has("\nwifi_password=old;pass\n"));
  }
  // moved, with the note, and the rest of the file as it was
  secretsFail = false;
  {
    Config c;
    start(c);
    CHECK(c.wifiPassword == "old;pass" && c.apPassword == "ownpass12" && !has("old;pass") && !has("ownpass12"));
    CHECK(has("; mine\n") && has("\n;wifi_password=\n") && has("\n;ap_password=\n") &&
          has("kept in the flash of the board") && has("\nlog=1\n") && secrets["wifi"] == "Home\nold;pass");
    // another network, typed on the screen
    c.wifiSsid = "Office";
    c.wifiPassword = "typed123";
    c.keepPasswords();
    CHECK(c.save() && !has("typed123") && has("wifi_ssid=Office\n"));
  }
  {
    Config c;
    start(c);
    CHECK(c.wifiPassword == "typed123" && c.apPassword == "ownpass12");
    std::string before = read(ini);
    CHECK(c.save() && read(ini) == before);  // no more notes
  }
  // written by hand in the file: it is the one used, and it stays there, also when it changes
  std::string text = read(ini);
  text.replace(text.find(";wifi_password="), 15, "wifi_password=byhand12");
  write(ini, text);
  {
    Config c;
    start(c);
    CHECK(c.wifiPassword == "byhand12" && has("\nwifi_password=byhand12\n") && secrets["wifi"] == "Office\ntyped123");
    c.wifiPassword = "byhand34";
    c.keepPasswords();
    CHECK(c.save() && has("\nwifi_password=byhand34\n") && secrets["wifi"] == "Office\ntyped123");
  }
  // the password in the flash is of another network: not used
  write(ini, "wifi_ssid=Cafe\n");
  {
    Config c;
    start(c);
    CHECK(c.wifiPassword.empty() && read(ini) == "wifi_ssid=Cafe\n");
  }
  // the file the loader creates: a password goes to the flash; if it cannot, to the file
  remove(ini.c_str());
  {
    Config c;
    start(c);
    CHECK(c.passwordNote && !c.passwordLine);
    c.wifiSsid = "Home";
    c.wifiPassword = "typed123";
    c.keepPasswords();
    CHECK(c.save() && !has("typed123"));
    secretsFail = true;
    c.keepPasswords();
    CHECK(c.save() && has("\nwifi_password=typed123\n"));
    secretsFail = false;
  }
  // the one of the FTP server: the same, typed on the page
  write(ini, "ftp=1\nftp_user=me;too\n;ftp_password=\n");
  {
    Config c;
    start(c);
    CHECK(c.ftp && c.ftpUser == "me;too" && c.ftpPassword.empty());
    c.ftpPassword = "typed123";
    c.keepFtpPassword();
    CHECK(c.save() && !has("typed123") && secrets["ftp"] == "typed123");
    Config d;
    start(d);
    CHECK(d.ftpPassword == "typed123" && d.ftpUser == "me;too");
    d.ftpPassword.clear();
    d.keepFtpPassword();
    Config e;
    start(e);
    CHECK(e.ftpPassword.empty());
  }
  write(ini, "log=1\nftp_password=byhand;12\n");
  {
    Config c;
    start(c);
    CHECK(!c.ftp && c.ftpPassword == "byhand;12" && c.save() && has("\nftp_password=byhand;12\n"));
    c.ftpPassword.clear();
    c.keepFtpPassword();
    CHECK(c.save() && !has("byhand"));
  }
  secrets.clear();
}

void logf_(const char *, ...) {}

// Settings the card does not give are not saved over: a folder in its place exists and cannot be read
static void testConfigUnread() {
  const std::string ini = SD_ROOT "/loader.ini", kept = SD_ROOT "/kept.ini";
  write(ini, "[loader]\nlanguage=es\nwifi_ssid=home\n");
  std::string before = read(ini);
  Config c;
  CHECK(rename(ini.c_str(), kept.c_str()) == 0 && mkdir(ini.c_str(), 0777) == 0);
  c.load();
  CHECK(c.unread && !c.created && c.wifiSsid.empty() && !c.save());
  CHECK(rmdir(ini.c_str()) == 0 && rename(kept.c_str(), ini.c_str()) == 0);
  CHECK(!c.save() && read(ini) == before);  // nor when the card answers again
  c.load();
  CHECK(!c.unread && c.lang == LANG_ES && c.wifiSsid == "home" && c.save());
  remove(ini.c_str());
}

// loader.ini replaced from the web page or by FTP: a save from before it does not bring the old settings back
static void testConfigReplaced() {
  const std::string ini = SD_ROOT "/loader.ini";
  auto has = [&](const char * s) { return read(ini).find(s) != std::string::npos; };
  write(ini, "language=es\nautoboot=5\nwifi_ssid=Home\nlog=1\n");
  Config c;
  c.load();
  c.readPasswords();
  write(ini, "; new\nlanguage=fr ; mine\nautoboot=9\nwifi_ssid=Cafe\nwifi_password=theirs12\n");
  iniReplaced();
  c.theme = 1;
  CHECK(c.save() && has("; new\nlanguage=fr ; mine\nautoboot=9\nwifi_ssid=Cafe\nwifi_password=theirs12\n"));
  CHECK(has((std::string("theme=") + THEME_KEYS[1] + "\n").c_str()) && !has("log=") && !has("filter="));
  // changed again, and back to what it was at first
  c.autoboot = 7;
  CHECK(c.save() && has("\nautoboot=7\n") && has("language=fr ; mine\n"));
  c.autoboot = 5;
  CHECK(c.save() && has("\nautoboot=5\n"));
  // another network typed: its password goes with it
  c.wifiSsid = "Office";
  c.wifiPassword = "typed123";
  c.keepPasswords();
  CHECK(c.save() && has("\nwifi_ssid=Office\n") && !has("theirs12"));
  // a copy goes on with the same, and one read again is as always
  Config copy = c;
  copy.lang = LANG_IT;
  CHECK(copy.save() && has("language=it\n") && !has("filter="));
  Config again;
  again.load();
  CHECK(again.lang == LANG_IT && again.autoboot == 5 && again.save() && has("filter=all\n"));
  // deleted: made again as in a first start, with what is changed
  remove(ini.c_str());
  iniReplaced();
  again.autoboot = 8;
  CHECK(again.save() && has("\nautoboot=8\n") && has("\nlanguage=en\n") && !has("Office") && has("; "));
  remove(ini.c_str());
}

// A loader.ini made elsewhere: other ends of line, the mark of UTF-8, long lines, UTF-16
static void testConfigFormats() {
  const std::string ini = SD_ROOT "/loader.ini";
  auto load = [&](std::string const & text) {
    write(ini, text);
    Config c;
    c.load();
    return c;
  };
  auto starts = [&](std::string const & text) { return read(ini).compare(0, text.size(), text) == 0; };
  // each line keeps its end, and the ones changed get the usual one
  Config c = load("; mine\r\nlanguage=es\r\n\r\nother=1\r\n");
  CHECK(c.lang == LANG_ES && c.save() && starts("; mine\r\nlanguage=es\n\r\nother=1\r\nauto"));
  c = load("; mine\rlanguage=fr\rwifi_ssid=a b \rlog=1");
  CHECK(!c.unread && c.lang == LANG_FR && c.wifiSsid == "a b " && c.log && c.save());
  CHECK(starts("; mine\rlanguage=fr\nwifi_ssid=a b \nlog=1"));
  c = load("\xEF\xBB\xBFlanguage=it\nautoboot=7");
  CHECK(c.lang == LANG_IT && c.autoboot == 7 && c.save() && starts("\xEF\xBB\xBFlanguage=it\nautoboot=7\n"));
  // the piece read at once ends between \r and \n, or in any other place
  for (int n = 240; n < 262; ++n) {
    std::string text = ";" + std::string(n, 'x') + "\r\nautoboot=9\r\n\rlanguage=pt\n";
    c = load(text);
    CHECK(c.autoboot == 9 && c.lang == LANG_PT && c.save() && read(ini).compare(0, n + 3, text, 0, n + 3) == 0);
  }
  // long lines: not held, and not changed. Many of them
  for (size_t n : { 2046, 2047, 2048, 5000, 200000 }) {
    std::string longLine = "; " + std::string(n - 2, 'y'), junk = "junk=" + std::string(n, 'z'),
                text = "autoboot=4 " + longLine + "\nlog=1\n" + junk + "\r\n" + longLine + "\nlanguage=es\n" + longLine;
    write(ini, text);
    long before = heapHeld();
    heapStart();
    Config l;
    l.load();
    bool saved = l.autoboot == 4 && l.log && l.lang == LANG_ES && l.save();
    long took = heapTaken(before);
    std::string after = read(ini);
    CHECK(saved && took < 24 * 1024);
    CHECK(after.find(junk + "\r\n" + longLine + "\nlanguage=es\n" + longLine + "\n") != std::string::npos);
    l.autoboot = 8;
    Config again;
    CHECK(l.save());
    again.load();
    CHECK(again.autoboot == 8 && l.save() && l.save());
    size_t size = read(ini).size();
    CHECK(l.save() && read(ini).size() == size);
  }
  // a number that is not one is ignored; one out of its limits goes to the nearest
  c = load("autoboot=abc\nscan_seconds=\nscreensaver=x5\ncenter_x=-\nsd_khz=fast\naudio_in=ear\n");
  Config usual;
  CHECK(c.autoboot == usual.autoboot && c.scanSeconds == usual.scanSeconds && c.screensaver == usual.screensaver);
  CHECK(c.centerX == 0 && c.sdKHz == usual.sdKHz && c.audioIn == 0);
  c = load("autoboot=9\nautoboot=abc\naudio_in=34\naudio_in=ear\naudio_in=35\n");
  CHECK(c.autoboot == 9 && c.audioIn == 34);
  c = load("autoboot=99999999999\nscan_seconds=0\nscreensaver=-5\ncenter_x=-99\ncenter_y= +7\nsd_khz=1\naudio_in=39\n");
  CHECK(c.autoboot == 600 && c.scanSeconds == 2 && c.screensaver == 0 && c.centerX == -16 && c.centerY == 7);
  CHECK(c.sdKHz == 400 && c.audioIn == 39);
  c = load("autoboot=0\naudio_in=39\naudio_in=0\nscreensaver=0\n");
  CHECK(c.autoboot == 0 && c.audioIn == 0 && c.screensaver == 0);
  // not a text: the default settings, and the file is not touched
  std::string utf16 = "\xFF\xFE", big = "\xFE\xFF", zeros;
  for (char ch : std::string("language=es\r\nautoboot=0\r\n")) {
    utf16 += std::string(1, ch) + '\0';
    big += std::string(1, '\0') + ch;
  }
  zeros = "language=es\n" + std::string(1, '\0') + "autoboot=0\n";
  for (auto const & text : { utf16, big, zeros, utf16.substr(2), std::string(1100000, 'a') }) {
    c = load(text);
    CHECK(c.unread && c.notText && !c.created && c.lang == LANG_EN && c.autoboot == 3 && !c.save());
    CHECK(read(ini) == text);
    // nor by a loader that read another one before it came
    Config was;
    CHECK(!was.save() && read(ini) == text && !exists(SD_ROOT "/loader.tmp"));
  }
  remove(ini.c_str());
}

static void testConfig() {
  Config c;
  c.load();
  CHECK(exists(SD_ROOT "/loader.ini") && c.created && c.videoAuto && c.verify && c.scanSeconds == 4);
  Config c2;
  c2.load();
  CHECK(!c2.created);
  CHECK(c.autoboot == 3 && c.video == VIDEO_VGA && c.lang == LANG_EN && !c.log && c.videoTry < 0);
  // the file created is the reference of the release, and its values are the defaults
  CHECK(read(SD_ROOT "/loader.ini") == read("tools/loader.ini.example"));
  Config fresh;
  CHECK(c.videoSync == fresh.videoSync && c.compositeSync == fresh.compositeSync &&
        c.joystickSync == fresh.joystickSync && c.easterEggs == fresh.easterEggs &&
        c.startMsgOff == fresh.startMsgOff && c.audioIn == fresh.audioIn && c.audioOn == fresh.audioOn &&
        c.loaderOffer == fresh.loaderOffer && c.updateCheck == fresh.updateCheck &&
        c.updatePrereleases == fresh.updatePrereleases && c.bluetooth == fresh.bluetooth &&
        c.screensaver == fresh.screensaver && c.ftp == fresh.ftp && c.filter == fresh.filter);
  for (int e = 0; e < 3; ++e)
    CHECK(c.emulatorWeb[e] == fresh.emulatorWeb[e] && c.emulatorRepo[e] == fresh.emulatorRepo[e]);

  write(SD_ROOT "/loader.ini",
        "; my note\r\n[loader]\r\n autoboot = 8 ; slow TV\r\nVIDEO=CRT384\r\nlanguage=es\r\nlog=1\r\n");
  Config d;
  d.load();
  CHECK(d.autoboot == 8 && d.video == V_CRT384 && !d.videoAuto && d.lang == LANG_ES && d.log);

  // the web installers are always the official ones, in the file too; an empty one stays off
  write(SD_ROOT "/loader.ini",
        "; my note\nweb_espectrum=\nweb_mspx=https://zxespectrum.speccy.org/flash/mspx01.json\nwifi_ssid=a;b\n");
  {
    Config w;
    w.load();
    CHECK(w.emulatorWeb[0].empty() && w.emulatorWeb[1] == OFFICIAL_WEB[1] && w.emulatorWeb[2] == OFFICIAL_WEB[2]);
    std::string saved = read(SD_ROOT "/loader.ini");
    CHECK(saved.find(std::string("\nweb_mspx=") + OFFICIAL_WEB[2] + "\n") != std::string::npos &&
          saved.find("speccy.org") == std::string::npos && saved.find("; my note\nweb_espectrum=\n") == 0 &&
          saved.find("\nwifi_ssid=a;b\n") != std::string::npos);
    // nothing to change: the file is left as it is
    write(SD_ROOT "/loader.ini", std::string("web_mspx=") + OFFICIAL_WEB[2] + "\n");
    w.load();
    CHECK(read(SD_ROOT "/loader.ini") == std::string("web_mspx=") + OFFICIAL_WEB[2] + "\n");
  }
  write(SD_ROOT "/loader.ini",
        "; my note\r\n[loader]\r\n autoboot = 8 ; slow TV\r\nVIDEO=CRT384\r\nlanguage=es\r\nlog=1\r\n");

  // saved line by line: lines longer than the piece read at a time, and a last one without its end
  {
    std::string longLine = "; " + std::string(300, 'x');
    write(SD_ROOT "/loader.ini", longLine + "\nautoboot=8\n; untouched =\nlanguage=es");
    Config s;
    s.load();
    s.autoboot = 5;
    CHECK(s.save());
    std::string saved = read(SD_ROOT "/loader.ini");
    CHECK(saved.compare(0, longLine.size() + 1, longLine + "\n") == 0);
    CHECK(saved.find("\nautoboot=5\n; untouched =\nlanguage=es\n") != std::string::npos);
    CHECK(!exists(SD_ROOT "/loader.tmp"));
    write(SD_ROOT "/loader.ini",
          "; my note\r\n[loader]\r\n autoboot = 8 ; slow TV\r\nVIDEO=CRT384\r\nlanguage=es\r\nlog=1\r\n");
  }
  d.videoTry = VIDEO_VGA;
  CHECK(d.save());
  Config e;
  e.load();
  CHECK(e.videoTry == VIDEO_VGA && e.video == V_CRT384);
  e.videoTry = -1;
  e.lang = LANG_FR;
  CHECK(e.save());
  std::string text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("; my note") != std::string::npos);
  CHECK(text.find("video_try") == std::string::npos);
  CHECK(text.find("language=fr") != std::string::npos);

  write(SD_ROOT "/loader.ini", "autoboot=99999\nvideo=hdmi\nlanguage=xx\n");
  Config f;
  f.load();
  CHECK(f.autoboot == 600 && f.video == VIDEO_VGA && f.videoAuto &&
        f.lang == LANG_EN);  // video=hdmi: invalid, stays auto

  // composite sync, for the CRT modes, is kept when settings are saved in a VGA one; those modes are the only
  // ones of 15 kHz, whose lines are not doubled
  write(SD_ROOT "/loader.ini", "video=vga720x576_50\ncsync=1\n");
  Config sync;
  sync.load();
  sync.autoboot = 5;
  CHECK(!isCrtMode(sync.video) && sync.compositeSync && sync.save());
  CHECK(read(SD_ROOT "/loader.ini").find("csync=1") != std::string::npos);
  for (int m = 0; m < VIDEO_COUNT; ++m)
    CHECK(isCrtMode(m) == !strstr(VIDEO_SIGNAL[m].modeline, "DoubleScan") && isCrtMode(m) == (VIDEO_SIGNAL[m].w > 320));
  write(SD_ROOT "/loader.ini", "video=CRT768\nvideo_sync=0\n");
  Config h;
  h.load();
  CHECK(h.video == V_CRT768 && !h.videoSync);
  h.videoSync = true;
  CHECK(h.save() && read(SD_ROOT "/loader.ini").find("video_sync=1") != std::string::npos);
  write(SD_ROOT "/loader.ini", "video=AUTO\nscan_seconds=1\n");
  h.load();
  CHECK(h.videoAuto && h.scanSeconds == 2);
  CHECK(h.save() && read(SD_ROOT "/loader.ini").find("video=auto") != std::string::npos);
  h.video = V_CRT384;
  h.videoAuto = false;
  CHECK(h.save() && read(SD_ROOT "/loader.ini").find("video=crt384") != std::string::npos);
  write(SD_ROOT "/loader.ini", "video=vga720x576_50\n");
  h.load();
  CHECK(h.video == V_VGA720X576_50);
  write(SD_ROOT "/loader.ini", "video=4\n");
  h.load();
  CHECK(h.video == V_VGA400_50);
  CHECK(h.save() && read(SD_ROOT "/loader.ini").find("video=vga400_50") != std::string::npos);
  // reset_button_off: off by default, read and written back
  CHECK(!h.resetButtonOff);
  write(SD_ROOT "/loader.ini", "reset_button_off=1\n");
  h.load();
  CHECK(h.resetButtonOff);
  h.resetButtonOff = false;
  CHECK(h.save() && read(SD_ROOT "/loader.ini").find("reset_button_off=0") != std::string::npos);

  CHECK(videoFromKeys(1, 'Q') == V_VGA384_60 && videoFromKeys(3, 'Q') == V_VGA720_60);
  CHECK(videoFromKeys(2, 'W') == V_VGA400_50 && videoFromKeys(1, 'E') == 6 && videoFromKeys(2, 'E') == 7);
  CHECK(videoFromKeys(3, 'E') == V_CRT768 && videoFromKeys(4, 'W') == V_VGA720X576_50 && videoFromKeys(4, 'Q') == -1 &&
        videoFromKeys(0, 'Q') == -1 && videoFromKeys(1, 'Z') == -1);
  CHECK(emulatorVideoMode("cpcesp", "1.0", V_CRT768) == 8 && emulatorVideoMode("cpcesp", "1.0", V_VGA720X576_50) == 9);
  // the easter egg kept in the settings: ESPectrum from 1.5, CPCESP from 1.0
  CHECK(emulatorHasEasterEgg("espectrum", "1.5") && !emulatorHasEasterEgg("espectrum", "1.5.rc6") &&
        !emulatorHasEasterEgg("espectrum", "1.4.15") && emulatorHasEasterEgg("cpcesp", "1.0") &&
        !emulatorHasEasterEgg("cpcesp", "0.90.pr9") && !emulatorHasEasterEgg("mspx", "0.1"));
  // the audio input: from which version, and how each one keeps that it is on
  CHECK(emulatorAudioInput("espectrum", "1.4.pr5.1") == AUDIO_INPUT_NONE &&
        emulatorAudioInput("espectrum", "1.4.pr6") == AUDIO_INPUT_TEXT &&
        emulatorAudioInput("espectrum", "1.4.15") == AUDIO_INPUT_TEXT &&
        emulatorAudioInput("espectrum", "1.5.pr3") == AUDIO_INPUT_TEXT &&
        emulatorAudioInput("espectrum", "1.5.pr4") == AUDIO_INPUT_NUMBER &&
        emulatorAudioInput("espectrum", "1.5") == AUDIO_INPUT_NUMBER);
  CHECK(emulatorAudioInput("cpcesp", "0.90.pr9") == AUDIO_INPUT_NONE &&
        emulatorAudioInput("cpcesp", "1.0.rc1") == AUDIO_INPUT_NUMBER &&
        emulatorAudioInput("mspx", "0.1.alpha") == AUDIO_INPUT_NONE &&
        emulatorAudioInput("extra", "1.0") == AUDIO_INPUT_NONE);
  {
    // only the pins of the list; one of the second PS/2 port takes it from the loader
    write(SD_ROOT "/loader.ini", "audio_in=39\naudio_on=1\n");
    Config a;
    a.load();
    CHECK(a.audioIn == 39 && a.audioOn && a.ps2Port2);
    a.audioIn = 26;
    a.audioOn = false;
    CHECK(a.save());
    Config b;
    b.load();
    CHECK(b.audioIn == 26 && !b.audioOn && !b.ps2Port2);
    write(SD_ROOT "/loader.ini", "audio_in=5\n");
    Config d;
    d.load();
    CHECK(d.audioIn == 0 && d.ps2Port2);
  }
  {
    // the boot keys of each emulator: ESPectrum 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT, Q 4:3; CPCESP as the loader
    int mode = -1, aspect = -1;
    CHECK(emulatorBootKeys("espectrum", "1.5", { 3, 'Q' }, mode, aspect) && mode == 2 && aspect == 0);
    CHECK(emulatorBootKeys("espectrum", "1.4.15", { 1, 'W' }, mode, aspect) && mode == 0 && aspect == 1);
    CHECK(emulatorBootKeys("mspx", "0.1", { 2, 'Q' }, mode, aspect) && mode == 1 && aspect == 0);
    CHECK(!emulatorBootKeys("espectrum", "1.5", { 4, 'W' }, mode, aspect));
    CHECK(emulatorBootKeys("cpcesp", "1.0", { 4, 'W' }, mode, aspect) && mode == 9 && aspect == -1);
    CHECK(emulatorBootKeys("cpcesp", "1.0", { 1, 'E' }, mode, aspect) && mode == 6);
    CHECK(!emulatorBootKeys("cpcesp", "1.0", { 1, 'Z' }, mode, aspect) &&
          !emulatorBootKeys("especcy", "1", { 1, 'Q' }, mode, aspect));
  }
  CHECK(!strcmp(emulatorNamespace("espectrum", "1.4.15"), "storage") &&
        !strcmp(emulatorNamespace("espectrum", "1.4.pr1"), "storage"));
  CHECK(!strcmp(emulatorNamespace("espectrum", "1.5.pr4"), "espectrum") &&
        !strcmp(emulatorNamespace("espectrum", "1.5.rc6"), "espectrum"));
  CHECK(!strcmp(emulatorNamespace("cpcesp", "1.0"), "cpcesp") &&
        !strcmp(emulatorNamespace("mspx", "0.1.alpha"), "espectrum"));
  CHECK(emulatorVideoMode("cpcesp", "0.84", V_CRT384) == -1 &&
        emulatorVideoMode("cpcesp", "0.84.1 alpha", V_CRT768) == 8);
  CHECK(emulatorVideoMode("cpcesp", "0.90.pr9", V_VGA720X576_50) == V_VGA720_50 &&
        emulatorVideoMode("cpcesp", "0.90.pr9", 4) == 4);
  // 1.0.rc1 has no 720x576; 0.90.pr4 to pr8 only 384x288 and 400x300 in VGA
  CHECK(emulatorVideoMode("cpcesp", "1.0.rc1", V_VGA720X576_50) == V_VGA720_50 &&
        emulatorVideoMode("cpcesp", "1.0.rc2", V_VGA720X576_50) == 9);
  CHECK(emulatorVideoMode("cpcesp", "0.90.pr8", V_VGA720_60) == V_VGA384_60 &&
        emulatorVideoMode("cpcesp", "0.90.pr4", V_VGA720X576_50) == V_VGA384_50 &&
        emulatorVideoMode("cpcesp", "0.90.pr5", V_CRT768) == -1 &&
        emulatorVideoMode("cpcesp", "0.90.pr8", V_VGA400_50) == V_VGA400_50 &&
        emulatorVideoMode("cpcesp", "0.90.pr3", V_CRT768) == 8 &&
        emulatorVideoMode("cpcesp", "0.90.pr9", V_CRT768) == 8);
  CHECK(sameReleaseLine("1.5.rc5", "1.5.rc6") && !sameReleaseLine("1.4.15", "1.5.rc6"));
  // the settings of a version are only offered to a later one (launch): the order that decides it
  CHECK(compareVersions("1.5.rc5", "1.5.pr1") > 0 && compareVersions("1.5", "1.5.rc5") > 0 &&
        compareVersions("1.5.pr4", "1.5.rc1") < 0 && compareVersions("1.5.rc5", "1.5.rc6") < 0);
  CHECK(settingsCarryOver("espectrum", "1.5.rc6", "1.5") && !settingsCarryOver("espectrum", "1.5", "1.5.rc6"));
  CHECK(!settingsCarryOver("cpcesp", "1.0.rc3", "1.0") && !settingsCarryOver("cpcesp", "1.0.rc3", "1.0.1") &&
        settingsCarryOver("cpcesp", "1.0", "1.0.1") && settingsCarryOver("cpcesp", "1.0.rc2", "1.0.rc3"));
  CHECK(!sameReleaseLine("0.90.pr9", "1.0") && sameReleaseLine("1.0", "1.0.1") && !sameReleaseLine("-", "1.0"));
  CHECK(versionOfId("espectrum/ESPectrum.1.4.15") == "1.4.15" &&
        versionOfId("cpcesp/CPCESP 0.84.1 alpha") == "0.84.1 alpha");
  CHECK(versionBefore("0.90.pr4", "0.90.pr5") && versionBefore("0.90.pr1.2", "0.90.pr5") &&
        versionBefore("0.84.1 alpha", "0.90.pr5") && versionBefore("0.86.pr1", "0.90.pr5"));
  CHECK(!versionBefore("0.90.pr5", "0.90.pr5") && !versionBefore("0.90.pr9", "0.90.pr5") &&
        !versionBefore("0.90", "0.90.pr5") && !versionBefore("1.0", "0.90.pr5") && !versionBefore("-", "1.0"));
  CHECK(std::string(emulatorNamespace("cpcesp", "0.90.pr4")) == "storage" &&
        std::string(emulatorNamespace("cpcesp", "0.84.1 alpha")) == "storage" &&
        std::string(emulatorNamespace("cpcesp", "0.90.pr5")) == "cpcesp" &&
        std::string(emulatorNamespace("cpcesp", "1.0")) == "cpcesp");
  CHECK(releaseBefore("0.84", "0.84.1") && !releaseBefore("0.84.1 alpha", "0.84.1") && !releaseBefore("-", "1.0"));
  CHECK(emulatorVideoMode("espectrum", "1.4.15", V_CRT768) == 2 &&
        emulatorVideoMode("espectrum", "1.4.15", V_VGA720X576_50) == 1);
  CHECK(emulatorVideoMode("espectrum", "1.4.15", V_VGA720_60) == 0 &&
        emulatorVideoMode("espectrum", "1.4.15", V_VGA384_50) == 1);
  CHECK(emulatorVideoMode("mspx", "0.1.alpha", V_CRT384) == 2 && emulatorVideoMode("amiga", "1", 0) == -1);

  // values of the options screen
  {
    Config o;
    o.load();
    o.autoboot = 10;
    o.scanSeconds = 7;
    o.centerX = -5;
    o.centerY = 12;
    o.updatePrereleases = true;
    CHECK(o.save());
    Config o2;
    o2.load();
    CHECK(o2.autoboot == 10 && o2.scanSeconds == 7 && o2.centerX == -5 && o2.centerY == 12 && o2.updatePrereleases);
  }

  // network names and passwords keep ; and #; with the note, the ones in the file stay there
  write(SD_ROOT "/loader.ini", "; kept in the flash of the board\nwifi_ssid=Casa;Wifi "
                               "\nwifi_password=p#a;s=s\nwifi_mode=AP\nhostname=zx\nkeyboard=es\n");
  Config w;
  w.load();
  CHECK(w.wifiSsid == "Casa;Wifi " && w.wifiPassword == "p#a;s=s" && w.wifiAccessPoint && w.hostname == "zx" &&
        w.keyboard == "es");
  w.wifiPassword = "new;pass#1";
  w.wifiAccessPoint = false;
  CHECK(w.save());
  Config w2;
  w2.load();
  CHECK(w2.wifiPassword == "new;pass#1" && !w2.wifiAccessPoint && w2.wifiSsid == "Casa;Wifi ");
  testPasswords();

  // the reference file is larger than 4 KB: keys at its end must survive a save
  {
    std::string ref = read("tools/loader.ini.example");
    CHECK(ref.size() > 4096);
    write(SD_ROOT "/loader.ini", ref);
    Config r;
    r.load();
    CHECK(!r.log);
    r.log = true;
    CHECK(r.save());
    Config r2;
    r2.load();
    CHECK(r2.log && r2.sdKHz == 19000);
    CHECK(read(SD_ROOT "/loader.ini").size() >= ref.size());  // nothing lost
  }
  write(SD_ROOT "/loader.ini",
        "filter=Release\ndefault = cpcesp/CPCESP 0.84.1 alpha ; fixed\ncenter_x=-99\ncenter_y=5\n");
  Config g;
  g.load();
  CHECK(g.filter == FILTER_RELEASE && g.defaultBoot == "cpcesp/CPCESP 0.84.1 alpha");
  CHECK(g.centerX == -16 && g.centerY == 5);
  g.filter = FILTER_RC;
  CHECK(g.save());
  text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("filter=rc") != std::string::npos);
  CHECK(text.find("default = cpcesp/CPCESP 0.84.1 alpha ; fixed") != std::string::npos);
}

static void testMenu() {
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

static SaveResult save(std::string const & path, std::string const & data, bool keep = true) {
  return storeSave(
      path, data.size(),
      [&](uint32_t o, uint8_t * d, uint32_t n) {
        memcpy(d, data.data() + o, n);
        return true;
      },
      keep, [](int) {});
}

static void testStore() {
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

static void testSpaceMark() {
  const uint64_t MB = 1048576, GB = 1024 * MB;
  CHECK(sizeText(1) == "1 KB" && sizeText(640 * 1024) == "640 KB" && sizeText(MB * 3 / 2) == "1.5 MB");
  CHECK(sizeText(32 * MB) == "32 MB" && sizeText(1023 * MB) == "1023 MB" && sizeText(GB * 119) == "119.0 GB");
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

// Simulated NOR flash: erase sets 0xFF, write can only clear bits
struct FakeFlash {
  std::string data;
  int erases = 0, blockErases = 0, writes = 0;
  bool bad = false;
  explicit FakeFlash(size_t size) : data(size, (char)0xFF) {}
  FlashIo io() {
    return {
      (uint32_t)data.size(),
      [this](uint32_t o, void * d, uint32_t n) {
        memcpy(d, data.data() + o, n);
        return true;
      },
      [this](uint32_t o, uint32_t n) {
        if (o % 4096 || n % 4096) bad = true;
        memset(&data[o], 0xFF, n);
        ++erases;
        if (n == 65536) ++blockErases;
        return true;
      },
      [this](uint32_t o, const void * d, uint32_t n) {
        for (uint32_t i = 0; i < n; ++i) data[o + i] &= ((const char *)d)[i];
        ++writes;
        return true;
      },
    };
  }
};

static SyncResult sync(FakeFlash & f, std::string const & src, SyncStats & st) {
  st = SyncStats();
  return flashSync(
      f.io(), src.size(),
      [&](uint32_t o, uint8_t * d, uint32_t n) {
        memcpy(d, src.data() + o, n);
        return true;
      },
      [](int) {}, st);
}

static void testFlashSync() {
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

static void testSlots() {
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

static void testSlotChoice() {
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

static void testCustomRoms() {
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

static void testFingerprint() {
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

// The card read without stdio (cardfile.h)
static void testCardFile() {
  std::string path = SD_ROOT "/cardfile.bin", data(10000, 0);
  for (size_t i = 0; i < data.size(); ++i) data[i] = (char)(i * 31 + i / 256);
  write(path, data);
  CardFile f(path);
  std::string got(4096, 0);
  CHECK(f.isOpen() && f.size() == 10000);
  CHECK(f.read(0, &got[0], 4096) && data.compare(0, 4096, got) == 0);
  CHECK(f.read(4096, &got[0], 4096) && data.compare(4096, 4096, got) == 0);  // on from there
  CHECK(!f.read(8192, &got[0], 4096) && f.readSome(8192, &got[0], 4096) == 1808);
  CHECK(f.readSome(10000, &got[0], 4096) == 0);
  CHECK(f.read(100, &got[0], 50) && data.compare(100, 50, got, 0, 50) == 0);  // back
  CHECK(f.size() == 10000 && f.read(150, &got[0], 50) && data.compare(150, 50, got, 0, 50) == 0);
  CHECK(!f.open(SD_ROOT "/nothing.bin") && !f.isOpen() && f.size() == -1 && f.readSome(0, &got[0], 1) == -1);
  // written over the longer file that was there
  CardWriter w(path);
  CHECK(w.isOpen() && w.write(data.data(), 4096) && w.write(data.data() + 4096, 904));
  CHECK(w.close() && w.close() && read(path) == data.substr(0, 5000));
  CHECK(!w.write(data.data(), 1) && !w.close());
  CardWriter none(SD_ROOT "/nothing/file.bin");
  CHECK(!none.isOpen() && !none.write(data.data(), 1) && !none.close());
  remove(path.c_str());
}

static bool zipEntries(std::string const & zip, std::vector<ZipEntry> & entries) {
  entries.clear();
  ZipDir dir;
  if (!dir.open(zip)) return false;
  for (ZipEntry e; dir.next(e);) entries.push_back(e);
  return dir.whole();
}

static void testZip() {
  std::string dir = ZIPS, data = read(dir + "/image.bin"), other = read(dir + "/other.bin");
  std::vector<ZipEntry> entries;
  CHECK(!zipEntries(dir + "/broken.zip", entries) && !zipEntries(dir + "/missing.zip", entries));
  CHECK(zipEntries(dir + "/deflated.zip", entries) && entries.size() == 3);
  CHECK(entries[1].name == "1.0/MSPX.0.30.alpha.bin" && entries[1].method == 8 && zipSupported(entries[1]));
  CHECK(zipEntries(dir + "/encrypted.zip", entries) && entries.size() == 1 && !zipSupported(entries[0]));

  // the same bytes as the original, read in order, skipping ahead and going back
  for (const char * zip : { "stored.zip", "deflated.zip" }) {
    BinFile f;
    std::string entry = std::string(zip) == "stored.zip" ? "image.bin" : "1.0/MSPX.0.30.alpha.bin";
    CHECK(f.open(dir + "/" + zip, entry) && f.size() == data.size());
    std::string got(data.size(), '\0');
    bool ok = true;
    for (uint32_t o = 0; o < data.size(); o += 4096) {
      uint32_t n = std::min<uint32_t>(4096, data.size() - o);
      ok = ok && f.read(o, &got[o], n);
    }
    CHECK(ok && got == data);
    char a[100], b[100];
    CHECK(f.read(250000, a, 100) && !memcmp(a, data.data() + 250000, 100));
    CHECK(f.read(0x8000, b, 100) && !memcmp(b, data.data() + 0x8000, 100));  // back
    CHECK(f.read(299990, a, 10) && !memcmp(a, data.data() + 299990, 10));    // the end
    CHECK(!f.read(299995, a, 10) && !f.read(400000, a, 1));                  // past it
  }
  BinFile g;
  CHECK(g.open(dir + "/deflated.zip", "MSPX.0.31.alpha.bin") && g.size() == other.size());
  std::string got(other.size(), '\0');
  CHECK(g.read(0, &got[0], other.size()) && got == other);
  CHECK(!g.open(dir + "/deflated.zip", "nothing.bin") && !g.open(dir + "/encrypted.zip", "image.bin"));
  BinFile plain;
  CHECK(plain.open(dir + "/image.bin") && plain.size() == data.size() && plain.read(1000, &got[0], 50) &&
        !memcmp(got.data(), data.data() + 1000, 50));

  // flash written straight from a compressed entry
  FakeFlash flash(512 * 1024);
  SyncStats st;
  BinFile src;
  CHECK(src.open(dir + "/deflated.zip", "1.0/MSPX.0.30.alpha.bin"));
  CHECK(flashSync(
            flash.io(), data.size(), [&](uint32_t o, uint8_t * d, uint32_t n) { return src.read(o, d, n); }, [](int) {},
            st) == SYNC_OK);
  CHECK(flash.data.compare(0, data.size(), data) == 0);

  // in the catalogue each .bin of a zip is a version, named after the .bin
  std::string mspx = SD_ROOT "/.loader/firmwares/mspx/";
  write(mspx + "pack.zip", read(dir + "/deflated.zip"));
  write(mspx + "locked.zip", read(dir + "/encrypted.zip"));
  std::vector<Emulator> list = scanCatalog();
  Emulator const & m = list[2];
  int found = 0;
  for (auto const & v : m.versions) {
    if (v.version == "0.31.alpha") {
      ++found;
      CHECK(v.entry == "MSPX.0.31.alpha.bin" && v.id == "mspx/MSPX.0.31.alpha");
    }
    if (v.version == "0.30.alpha") {
      ++found;
      CHECK(v.entry == "1.0/MSPX.0.30.alpha.bin" && isCompatible(v));
    }
    if (v.id == "mspx/image") {
      ++found;
      CHECK(v.compat == COMPAT_UNREADABLE && !isCompatible(v) && layoutBlocked(v));
    }  // encrypted: listed, not usable
  }
  CHECK(found == 3 && m.versions[0].version == "0.31.alpha");
  remove((mspx + "pack.zip").c_str());
  remove((mspx + "locked.zip").c_str());
}

// The explorer of the card on the page
static void testSdExplorer() {
  const std::string S = SD_ROOT;
  CHECK(sdPath("", false) == S && sdPath("", true).empty());  // the root is read, never written as such
  CHECK(sdPath("games/Spectrum/x.tap", true) == S + "/games/Spectrum/x.tap");
  CHECK(sdPath(".p/x.tzx", true) == S + "/.p/x.tzx");  // hidden folders of the emulators are fine
  CHECK(sdPath(".loader/firmwares/espectrum/a.bin", false) == S + "/.loader/firmwares/espectrum/a.bin");
  CHECK(sdPath(".loader/x", true).empty() && sdPath(".LOADER", true).empty());  // the files of the loader: read only
  // FAT drops the dots a name ends with: these would be /.loader itself
  CHECK(sdPath(".loader.", true).empty() && sdPath(".loader./x", true).empty() && sdPath("a/b.", true).empty());
  CHECK(sdPath("../x", false).empty() && sdPath("a/../b", false).empty() && sdPath("a//b", false).empty());
  CHECK(sdPath("a/b:c", true).empty() && sdPath("a/x" UPLOAD_SUFFIX, true).empty() && sdPath("a/b ", true).empty());
  CHECK(sdPath("1/2/3/4/5/6/7/8/9/10", true) == S + "/1/2/3/4/5/6/7/8/9/10" &&
        sdPath("1/2/3/4/5/6/7/8/9/10/11", true).empty());
  // folders made, listed folders first, removed with what they hold
  std::string game = sdPath("Games/Spectrum/Manic Miner.tap", true);
  CHECK(sdMakeParents(game));
  write(game, "x");
  write(S + "/Games/Spectrum/a.tzx", "yy");
  write(S + "/Games/Spectrum/half" UPLOAD_SUFFIX, "z");
  mkdir((S + "/Games/Spectrum/Zeta").c_str(), 0777);
  std::vector<SdEntry> in;
  CHECK(sdList(S + "/Games/Spectrum", in) && in.size() == 3);
  CHECK(in[0].dir && in[0].name == "Zeta" && in[1].name == "a.tzx" && in[1].size == 2 &&
        in[2].name == "Manic Miner.tap");
  std::vector<SdEntry> none;
  CHECK(!sdList(S + "/nowhere", none));
  CHECK(sdRemove(S + "/Games"));
  struct stat st;
  CHECK(stat((S + "/Games").c_str(), &st) != 0);
  CHECK(!sdRemove(S + "/Games"));
}

static void testFiles() {
  const std::string F = SD_ROOT "/.loader/firmwares";
  CHECK(firmwarePath("espectrum/a.bin", true) == F + "/espectrum/a.bin");
  CHECK(firmwarePath("mspx/a/b/c/x.ZIP", true) == F + "/mspx/a/b/c/x.ZIP");
  CHECK(firmwarePath("mspx/a/b/c/d/x.bin", true).empty());  // 4 folders
  CHECK(firmwarePath("other/x.bin", true).empty());
  CHECK(firmwarePath("espectrum/../x.bin", true).empty());
  CHECK(firmwarePath("espectrum/.x.bin", true).empty());
  CHECK(firmwarePath("espectrum//x.bin", true).empty());
  CHECK(firmwarePath("espectrum/x.txt", true).empty());
  CHECK(firmwarePath("espectrum/x.txt", false) == F + "/espectrum/x.txt");
  CHECK(firmwarePath("espectrum/a:b.bin", true).empty());
  CHECK(firmwarePath("espectrum/x.bin" UPLOAD_SUFFIX, false).empty());
  CHECK(firmwarePath("espectrum", false).empty());
  // as long as the card takes with the suffix of an upload
  CHECK(!firmwarePath("mspx/" + std::string(MAX_NAME - 4, 'x') + ".bin", true).empty());
  CHECK(firmwarePath("mspx/" + std::string(MAX_NAME - 3, 'x') + ".bin", true).empty());
  CHECK(MAX_NAME + strlen(UPLOAD_SUFFIX) == 255);

  const std::string S = SD_ROOT;
  // a file replaced; a power cut at each step, and the next start
  {
    std::string to = S + "/x.txt", part = to + UPLOAD_SUFFIX, old = to + REPLACED_SUFFIX,
                note = LOADER_DIR "/replace.pending";
    auto state = [&](const char * now, const char * aside, const char * arrived, bool pending) {
      for (auto const & f : { to, old, part, note }) remove(f.c_str());
      if (now) write(to, now);
      if (aside) write(old, aside);
      if (arrived) write(part, arrived);
      if (pending) write(note, part + "\n" + to + "\n");
      replaceRecover();
      std::string left = exists(to) ? read(to) : "none";
      CHECK(!exists(old) && !exists(note));
      return left;
    };
    CHECK(state("old", nullptr, "new", true) == "old");
    CHECK(state(nullptr, "old", "new", true) == "new" && !exists(part));
    CHECK(state("new", "old", nullptr, true) == "new");
    CHECK(state(nullptr, "old", nullptr, true) == "old");  // the new one could not be put in its place
    CHECK(state("new", nullptr, nullptr, true) == "new" && state("new", nullptr, nullptr, false) == "new");
    write(note, part);  // cut while it was written
    replaceRecover();
    CHECK(read(to) == "new" && !exists(note));
    write(part, "newer");
    CHECK(replaceFile(part, to) && read(to) == "newer" && !exists(part) && !exists(old) && !exists(note));
    CHECK(!replaceFile(part, to) && read(to) == "newer" && !exists(old) && !exists(note));
    remove(to.c_str());
    write(part, "first");
    CHECK(replaceFile(part, to) && read(to) == "first" && !exists(part));
    CHECK(sdPath("x.txt" REPLACED_SUFFIX, false).empty());
    // never a folder: it would be hidden with all that is in it
    std::string folder = S + "/replaced";
    mkdir(folder.c_str(), 0777);
    write(folder + "/kept", "x");
    write(part, "file");
    CHECK(!replaceFile(part, folder) && read(folder + "/kept") == "x" && !exists(part));
    CHECK(!exists(folder + REPLACED_SUFFIX) && !exists(note));
    remove((folder + "/kept").c_str());
    rmdir(folder.c_str());
    remove(to.c_str());
  }
  // a folder with thousands of files, some of them in the way
  {
    std::string big = S + "/big", deep = big;
    mkdir(big.c_str(), 0777);
    for (int i = 0; i < 2000; ++i) write(big + "/" + std::to_string(i) + (i % 7 ? "" : UPLOAD_SUFFIX), "x");
    for (int i = 0; i < 8; ++i) mkdir((deep += "/d").c_str(), 0777);
    write(deep + "/end", "x");
    long held = heapHeld();
    heapStart();
    bool gone = sdRemove(big);
    CHECK(gone && !exists(big) && heapTaken(held) < 48 * 1024);
    deep = big;  // too deep: what is there stays, and the rest goes
    mkdir(big.c_str(), 0777);
    for (int i = 0; i < 40; ++i) write(big + "/" + std::to_string(i), "x");
    for (int i = 0; i < 14; ++i) mkdir((deep += "/d").c_str(), 0777);
    CHECK(!sdRemove(big) && exists(deep) && !exists(big + "/0") && !exists(big + "/39"));
    CHECK(sdRemove(big + "/d/d/d") && sdRemove(big) && !exists(big));
  }
  // a folder into itself, with the names FAT takes for the same
  mkdir((S + "/Mis Juegos").c_str(), 0777);
  mkdir((S + "/Mis Juegos/A").c_str(), 0777);
  CHECK(sdInside(S + "/Mis Juegos/A/b", S + "/Mis Juegos") && sdInside(S + "/MIS juegos/x", S + "/Mis Juegos"));
  CHECK(sdInside(S + "/Mis Juegos", S + "/Mis Juegos") && sdInside(S + "/mis juegos/a/x/y", S + "/Mis Juegos/A"));
  CHECK(!sdInside(S + "/Mis Juegos 2/x", S + "/Mis Juegos") && !sdInside(S + "/Mis Juegos", S + "/Mis Juegos/A"));
  CHECK(!sdInside(S + "/A/Mis Juegos", S + "/Mis Juegos") && !sdInside(S + "/new", S + "/Mis Juegos"));
  sdRemove(S + "/Mis Juegos");

  std::string p = firmwarePath("cpcesp/new/deep/x.bin", true);
  CHECK(makeParents(p));
  write(p, std::string("\xE9\x04\x02\x20", 4) + std::string(300, 'x'));
  CHECK(checkContent(p, "x.bin") == CONTENT_OK);
  write(p + UPLOAD_SUFFIX, "partial");
  bool cut = true;
  std::vector<FileInfo> l = listFirmwares("cpcesp", cut);
  CHECK(!cut);
  bool seen = false, partial = false;
  for (auto const & i : l) {
    seen |= i.path == "cpcesp/new/deep/x.bin" && i.size == 304;
    partial |= i.path.find(UPLOAD_SUFFIX) != std::string::npos;
  }
  CHECK(seen && !partial);
  removePartial("cpcesp");
  CHECK(!exists(p + UPLOAD_SUFFIX));
  // in the rest of the card, only where something was being sent
  const std::string games = SD_ROOT "/sent", other = SD_ROOT "/other";
  mkdir(games.c_str(), 0777);
  mkdir(other.c_str(), 0777);
  for (const char * name : { "/a.tap" UPLOAD_SUFFIX, "/b.tap" UPLOAD_SUFFIX, "/c.tap" }) {
    write(games + name, "x");
    write(other + name, "x");
    noteUpload(games + name);
  }
  CHECK(read(LOADER_DIR "/uploads.pending") == games + "\n");
  removeNotedUploads();
  CHECK(!exists(games + "/a.tap" UPLOAD_SUFFIX) && !exists(games + "/b.tap" UPLOAD_SUFFIX) && exists(games + "/c.tap"));
  CHECK(exists(other + "/a.tap" UPLOAD_SUFFIX) && !exists(LOADER_DIR "/uploads.pending"));
  noteUpload(games + "/d.tap" UPLOAD_SUFFIX);  // again after a start
  CHECK(exists(LOADER_DIR "/uploads.pending"));
  removeNotedUploads();
  CHECK(sdRemove(games) && sdRemove(other));
  CHECK(remove(p.c_str()) == 0);
  removeEmptyParents(p);
  CHECK(!exists(F + "/cpcesp/new") && exists(F + "/cpcesp"));

  std::string bad = F + "/mspx/bad.bin";
  write(bad, "hello");
  CHECK(checkContent(bad, "bad.bin") == CONTENT_NOT_FIRMWARE);
  std::string merged(0x9000, '\xFF');
  merged[0x1000] = '\xE9';
  merged[0x8000] = '\xAA';
  merged[0x8001] = '\x50';
  write(bad, merged);
  CHECK(checkContent(bad, "bad.bin") == CONTENT_OK);
  remove(bad.c_str());
  CHECK(checkContent(ZIPS "/deflated.zip", "deflated.zip") == CONTENT_OK);
  CHECK(checkContent(ZIPS "/broken.zip", "broken.zip") == CONTENT_NOT_FIRMWARE);
  CHECK(checkContent(ZIPS "/encrypted.zip", "e.zip") == CONTENT_NO_BIN_IN_ZIP);

  // a small app image: header, two segments, padding with the checksum, digest
  std::string app(24, 0);
  app[0] = (char)0xE9;
  app[1] = 2;
  app[23] = 1;
  std::string desc(256, 0);
  desc[0] = 0x32;
  desc[1] = 0x54;
  desc[2] = (char)0xCD;
  desc[3] = (char)0xAB;
  memcpy(&desc[16], "1.2.3", 5);
  memcpy(&desc[48], "loader-network", 14);
  auto segment = [](std::string const & data) {
    uint32_t h[2] = { 0x3f400020, (uint32_t)data.size() };
    return std::string((char *)h, 8) + data;
  };
  app += segment(desc) + segment(std::string(1000, 'x'));
  app += std::string((app.size() / 16 + 1) * 16 - app.size(), 0);
  auto checksum = [](std::string const & a) {
    uint8_t sum = 0xEF;
    for (size_t at = 24, i = 0; i < 2; ++i) {
      uint32_t n;
      memcpy(&n, &a[at + 4], 4);
      for (at += 8; n; --n) sum ^= (uint8_t)a[at++];
    }
    return (char)sum;
  };
  app.back() = checksum(app);
  Sha256 sh;
  uint8_t dg[32];
  sh.update(app.data(), app.size());
  sh.final(dg);
  std::string image = app + std::string((char *)dg, 32);
  std::string ap = SD_ROOT "/app.bin";
  write(ap, image + std::string(500, (char)0xFF));  // padded, as when read back from flash
  AppInfo ai;
  CHECK(checkApp(ap, ai) && ai.project == "loader-network" && ai.version == "1.2.3" && ai.length == image.size());
  // the same check for what is downloaded without a SHA-256: the app alone, or the whole flash
  CHECK(wholeImage(ap));
  std::string flash(0x10000, (char)0xFF);
  flash[0x1000] = (char)0xE9;
  const uint8_t TABLE[64] = { 0xAA, 0x50, 1, 2, 0, 0x90, 0, 0, 0, 0x60, 0, 0, 'n', 'v', 's', 0,
                              0,    0,    0, 0, 0, 0,    0, 0, 0, 0,    0, 0, 0,   0,   0,   0,
                              0xAA, 0x50, 0, 0, 0, 0,    1, 0, 0, 0,    1, 0, 'a', 'p', 'p', 0 };
  memcpy(&flash[0x8000], TABLE, sizeof(TABLE));
  write(ap, flash + image);
  CHECK(checkContent(ap, "x.bin") == CONTENT_OK && wholeImage(ap) && !checkApp(ap, ai));
  write(ap, flash + image + std::string(5000, (char)0xFF));
  CHECK(wholeImage(ap));
  std::string second = flash;  // the first place empty, the app in the next one
  second.replace(0x8040, 32, second, 0x8020, 32);
  second[0x8040 + 6] = 2;
  write(ap, second + std::string(0x10000, (char)0xFF) + image);
  CHECK(wholeImage(ap));
  write(ap, second + std::string(0x10000, (char)0xFF));
  CHECK(!wholeImage(ap));
  for (size_t length : { image.size() - 1, (size_t)700, (size_t)0 }) {  // cut
    write(ap, flash + image.substr(0, length));
    CHECK(checkContent(ap, "x.bin") == CONTENT_OK && !wholeImage(ap));
    write(ap, image.substr(0, length));
    CHECK(!wholeImage(ap));
  }
  write(ap, flash.substr(0, 0x8000));
  CHECK(!wholeImage(ap));
  // an image without its SHA-256: the checksum
  std::string plain = app;
  plain[23] = 0;
  write(ap, plain);
  CHECK(wholeImage(ap) && !checkApp(ap, ai));
  plain[700] ^= 4;
  write(ap, plain);
  CHECK(!wholeImage(ap));
  image[300] ^= 1;
  write(ap, image);
  CHECK(!checkApp(ap, ai) && !wholeImage(ap));
  write(ap, image.substr(0, 600));
  CHECK(!checkApp(ap, ai));
  remove(ap.c_str());

  // one entry of a zip renamed or deleted; the others copied as they are
  {
    std::string src = ZIPS "/deflated.zip", a = SD_ROOT "/a.zip", b = SD_ROOT "/b.zip";
    std::string data = read(ZIPS "/image.bin"), other = read(ZIPS "/other.bin");
    int last = -1;
    CHECK(zipRewrite(src, "MSPX.0.31.alpha.bin", "beta/MSPX.0.32.bin", a, [&](int pc) { last = pc; }) && last == 100);
    std::vector<ZipEntry> z;
    CHECK(zipEntries(a, z) && z.size() == 3 && z[2].name == "beta/MSPX.0.32.bin" && z[0].name == "notes.txt");
    BinFile f;
    std::string got(other.size(), 0);
    CHECK(f.open(a, "beta/MSPX.0.32.bin") && f.size() == other.size() && f.read(0, &got[0], got.size()) &&
          got == other);
    f.close();
    CHECK(zipRewrite(a, "notes.txt", "", b, nullptr));
    CHECK(zipEntries(b, z) && z.size() == 2 && z[0].name == "1.0/MSPX.0.30.alpha.bin");
    got.assign(data.size(), 0);
    CHECK(f.open(b, "1.0/MSPX.0.30.alpha.bin") && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    CHECK(!zipRewrite(b, "missing.bin", "", a, nullptr));
    CHECK(!zipRewrite(b, "1.0/MSPX.0.30.alpha.bin", "beta/MSPX.0.32.bin", a, nullptr));  // name taken
    CHECK(!zipRewrite(ZIPS "/broken.zip", "x", "", a, nullptr));
    CHECK(zipEntries(ZIPS "/comment.zip", z) && z.size() == 1 && z[0].name == "a/MSPX.0.40.alpha.bin");
    CHECK(zipRewrite(ZIPS "/comment.zip", "a/MSPX.0.40.alpha.bin", "b.bin", a, nullptr) && zipEntries(a, z) &&
          z.size() == 1 && z[0].name == "b.bin" &&
          read(a).substr(read(a).size() - 3000) ==
              read(ZIPS "/comment.zip").substr(read(ZIPS "/comment.zip").size() - 3000));
    CHECK(zipRewrite(ZIPS "/stored.zip", "image.bin", "", a, nullptr) && zipEntries(a, z) && z.empty());
    // nothing that grows with the zip is held: a directory of 500 KB with extra fields, comments and a long name
    {
      std::string big = read(ZIPS "/big.zip");
      long held = heapHeld();
      heapStart();
      bool ok = zipRewrite(ZIPS "/big.zip", "400.bin", "new/name.bin", a, nullptr) &&
                zipRewrite(a, "new/name.bin", "400.bin", b, nullptr) && zipRewrite(b, "000.bin", "", a, nullptr);
      long took = heapTaken(held);
      CHECK(ok && took < 24 * 1024);
      CHECK(read(b).size() == big.size() && read(a).size() == big.size() - (30 + 46 + 7 * 2 + 500 * 3 + 7));
      CHECK(zipEntries(a, z) && z.size() == 498 && z[0].name == "001.bin");  // the long name is passed over
      char text[9];
      CHECK(f.open(a, "499.bin") && f.size() == 9 && f.read(0, text, 9) && !memcmp(text, "image 499", 9));
      f.close();
      CHECK(read(a).find(std::string(3000, 'n')) != std::string::npos &&
            read(a).substr(read(a).size() - 60000) == std::string(60000, 'z'));
      // damaged half way: no new file, and the old one as it was
      std::string bad = big;
      bad[big.find("PK\x03\x04", big.size() / 6)] = 'x';
      write(b, bad);
      CHECK(!zipRewrite(b, "400.bin", "x.bin", a, nullptr) && !exists(a) && read(b) == bad);
    }
    // names of old zips (codepage 437): read as UTF-8, found by that name, renamed in UTF-8
    std::string name = "Año/Nº1 ESPectrum.1.4.bin";
    CHECK(zipEntries(ZIPS "/utf8.zip", z) && z.size() == 1 && z[0].name == name);
    CHECK(zipEntries(ZIPS "/cp437.zip", z) && z.size() == 1 && z[0].name == name);
    CHECK(f.open(ZIPS "/cp437.zip", name) && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    CHECK(zipRewrite(ZIPS "/cp437.zip", name, "España.bin", a, nullptr) && zipEntries(a, z) && z.size() == 1 &&
          z[0].name == "España.bin" && (z[0].flags & 0x800));
    CHECK(f.open(a, "España.bin") && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    remove(a.c_str());
    remove(b.c_str());
    CHECK(zipEntryName("a/b.bin") && !zipEntryName("../b.bin") && !zipEntryName("/b.bin") &&
          !zipEntryName("a//b.bin") && !zipEntryName("a\\b.bin") && !zipEntryName(""));
  }
  CHECK(decimal(0) == "0" && decimal(7948206080LL) == "7948206080" && decimal(-1735000000) == "-1735000000");
  CHECK(urlDecode("a%20b+c%2Fd%zz") == "a b c/d%zz");
  CHECK(jsonString("a\"b\\c\n") == "\"a\\\"b\\\\c\\u000a\"");
}

static void testReleases() {
  // the parts of a GitHub answer that matter, with others around that use the same keys
  std::string json = R"([
    {"url":"https://api.github.com/x","tag_name":"v1.5.0-rc1","name":"ignored \"quoted\" \u00e9",
     "author":{"name":"someone","size":3},"draft":false,"prerelease":true,"published_at":"2026-03-01T11:30:05Z",
     "assets":[{"url":"u","name":"ESPectrum.1.5.0.bin","uploader":{"name":"bot"},"size":1878064,
                "digest":"sha256:2a42cf5d","browser_download_url":"https://github.com/o/r/releases/download/v1.5.0-rc1/ESPectrum.1.5.0.bin"},
               {"name":"firmware.upg","size":12,"digest":null,"browser_download_url":"https://x/f.upg"}],
     "body":"notes with [brackets] and {braces}, \n escaped"},
    {"tag_name":"0.84.1","prerelease":false,"draft":true,"assets":[]}
  ])";
  for (size_t piece : { (size_t)1, (size_t)7, json.size() }) {
    ReleaseParser p;
    for (size_t i = 0; i < json.size(); i += piece) p.feed(json.data() + i, std::min(piece, json.size() - i));
    CHECK(p.ok() && p.releases.size() == 2);
    if (p.releases.size() != 2) continue;
    Release const & r = p.releases[0];
    CHECK(r.tag == "v1.5.0-rc1" && r.prerelease && !r.draft && r.assets.size() == 2 && r.published == "2026-03-01");
    if (r.assets.size() == 2) {
      CHECK(r.assets[0].name == "ESPectrum.1.5.0.bin" && r.assets[0].size == 1878064 &&
            r.assets[0].sha256 == "2a42cf5d");
      CHECK(r.assets[1].name == "firmware.upg" && r.assets[1].sha256.empty());
    }
    CHECK(p.releases[1].tag == "0.84.1" && p.releases[1].draft && p.releases[1].assets.empty());
  }

  // a release with files for everything: only those that serve stay, and never more than MOST_ASSETS
  std::string many = "[";
  for (int r = 0; r < 40; ++r) {
    many += std::string(r ? "," : "") + "{\"tag_name\":\"v" + std::to_string(99 - r) + "\",\"assets\":[";
    for (int a = 0; a < 300; ++a)
      many += std::string(a ? "," : "") + "{\"uploader\":{\"name\":\"ESPectrum\"},\"size\":7,\"name\":\"" +
              (a % 100 == 0 ? "ESPectrum." : "tool-linux-") + std::to_string(a) + ".bin\"}";
    many += "]}";
  }
  many += "]";
  ReleaseParser some([](std::string const & name) { return offersAsset(TARGET_ESPECTRUM, name); });
  some.feed(many.data(), many.size());
  CHECK(some.ok() && some.releases.size() == ReleaseParser::MOST_RELEASES && some.releases[0].tag == "v99");
  size_t kept = 0;
  for (auto const & r : some.releases) kept += r.assets.size();
  CHECK(kept == ReleaseParser::MOST_ASSETS && some.releases[0].assets.size() == 3);
  if (some.releases[0].assets.size() == 3)
    CHECK(some.releases[0].assets[1].name == "ESPectrum.100.bin" && some.releases[0].assets[1].size == 7);
  CHECK(some.releases.back().assets.empty());
  // containers without end inside others
  ReleaseParser deep;
  std::string levels(100000, '[');
  deep.feed(levels.data(), levels.size());
  CHECK(!deep.ok());
  ReleaseParser inside;
  levels = "[{\"tag_name\":\"v1\",\"x\":" + std::string(28, '[') + std::string(28, ']') + ",\"draft\":true}]";
  inside.feed(levels.data(), levels.size());
  CHECK(inside.ok() && inside.releases.size() == 1 && inside.releases[0].draft);

  ReleaseParser bad;
  bad.feed("{\"message\":\"Not Found\"}", 25);  // an error answer is an object
  CHECK(!bad.ok());
}

static void testRateLimit() {
  const uint32_t NOW = 1800000000;
  auto answer = [&](std::initializer_list<const char *> headers, int status) {
    RateLimit l;
    for (auto h = headers.begin(); h != headers.end(); h += 2) l.header(h[0], h[1]);
    uint32_t until = l.until(status, NOW);
    return until ? (int)(until - NOW) : 0;
  };
  // what GitHub answers without quota, and with the last question of it
  CHECK(answer({ "X-RateLimit-Remaining", "0", "X-RateLimit-Reset", "1800002520" }, 403) == 2520);
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1800000100" }, 200) == 100);
  CHECK(answer({ "x-ratelimit-remaining", "12", "x-ratelimit-reset", "1800002520" }, 200) == 0);
  // another 403, and too many questions in a moment
  CHECK(answer({ "x-ratelimit-remaining", "12", "x-ratelimit-reset", "1800002520" }, 403) == 0 && answer({}, 403) == 0);
  CHECK(answer({ "x-ratelimit-remaining", "12", "Retry-After", "90" }, 403) == 90 && answer({}, 429) == 60);
  CHECK(answer({ "Retry-After", "90" }, 200) == 0);
  // a reset that has passed, or a clock that is wrong: never more than an hour
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1799999000" }, 403) == 60);
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1900000000" }, 403) == 3600);
  CHECK(RateLimit::minutes(NOW + 61, NOW) == 2 && RateLimit::minutes(NOW + 60, NOW) == 1);
  CHECK(RateLimit::minutes(NOW, NOW) == 0 && RateLimit::minutes(0, NOW) == 0);

  // the sources of an emulator told as one
  auto together = [](std::initializer_list<StepState> all, bool found) {
    bool has[4] = {};
    for (StepState s : all) has[s] = true;
    return stepsTogether(has, found);
  };
  CHECK(together({ STEP_DONE, STEP_DONE }, false) == STEP_DONE && together({ STEP_WAITING }, false) == STEP_WAITING);
  CHECK(together({ STEP_FAILED, STEP_WAITING }, false) == STEP_WORKING);
  CHECK(together({ STEP_DONE, STEP_WAITING }, true) == STEP_WORKING);
  CHECK(together({ STEP_FAILED, STEP_WORKING }, true) == STEP_WORKING);
  CHECK(together({ STEP_FAILED, STEP_DONE }, true) == STEP_DONE);
  CHECK(together({ STEP_FAILED, STEP_DONE }, false) == STEP_FAILED);
}

static void testResume() {
  uint32_t first = 0, total = 0;
  CHECK(parseContentRange("bytes 1000-1079071/1079072", first, total) && first == 1000 && total == 1079072);
  for (const char * bad : { "", "bytes */233", "bytes 5-4/10", "bytes 5-10/10", "bytes 5-9/*", "items 1-2/3" })
    CHECK(!parseContentRange(bad, first, total));
  // the end of an answer: with its length, in pieces, and one that nobody says where it ends
  CHECK(cutAt(100, 100, true).empty() && cutAt(100, 0, true).empty());
  CHECK(cutAt(90, 100, false) == "cut at 90 of 100" && cutAt(90, 100, true) == "cut at 90 of 100");
  CHECK(cutAt(90, 0, false) == "cut at 90" && worthRetry(cutAt(90, 0, false), 200));
  CHECK(!worthRetry("size 90, not 100", 200));
  CHECK(worthRetry("cut at 8214 of 1441216", 200) && worthRetry("connect 0x7002 (hop 1)", 0) &&
        worthRetry("read", 206));
  CHECK(worthRetry("HTTP -1", -1) && worthRetry("HTTP 503", 503) && worthRetry("not resumed at 5, HTTP 200", 200));
  CHECK(!worthRetry("HTTP 404", 404) && !worthRetry("stopped", 200) && !worthRetry("redirected nowhere", 302));
  // nothing comes: longer waits each time, and it gives up
  Retries none;
  for (int ms : { 1000, 2000, 4000, 8000, 15000, 15000 }) CHECK(none.wait(0, 0) == ms);
  CHECK(none.wait(0, 0) == -1 && none.count == Retries::MOST);
  // something comes each time: it goes on, until it takes too long
  Retries slow;
  for (uint32_t i = 1; i <= 20; ++i) CHECK(slow.wait(i * Retries::PROGRESS, i * 1000) == 1000);
  CHECK(slow.wait(21 * Retries::PROGRESS, Retries::LONGEST) == -1 && slow.count == 20);
  // a server that never gives the rest: the same bytes once more are not progress
  Retries again;
  int tries = 0;
  while (tries < 100 && again.wait(tries % 2 ? 0 : 500000, 0) >= 0) ++tries;
  CHECK(tries == Retries::MOST);
}

static void testOffers() {
  CHECK(compareVersions("1.2", "1.2.0") == 0 && compareVersions("1.2.0-beta1", "1.2") < 0 &&
        !releaseBefore("1.2", "1.2.0"));
  CHECK(compareVersions("1.1.2-arcade", "1.1.2") == 0 && compareVersions("1.1.2-arcade-rc1", "1.1.2") < 0);
  CHECK(compareVersions("v1.4.15", "1.4.11") > 0 && compareVersions("1.2.0-beta1", "1.2.0") < 0);
  // prereleases of a release candidate (Patreon, 2023), builds named by date, and versions such as 1.0.4
  CHECK(compareVersions("1.0rc2.pr1", "1.0rc2") < 0 && compareVersions("1.0rc2.pr3", "1.0rc2.pr1.hotfix1") > 0 &&
        compareVersions("1.0rc2.pr3.hotfix1", "1.0rc2.pr3") > 0 && compareVersions("1.0rc2", "1.0rc3.pr1") < 0 &&
        compareVersions("1.0rc3.pr4", "1.0rc3") < 0);
  CHECK(compareVersions("1.0pr1.231027", "1.0pr1") > 0 && compareVersions("1.0pr1.231212.2", "1.0pr1.231212") > 0 &&
        compareVersions("1.0.0.240112", "1.0") > 0 && compareVersions("1.0.0.240112", "1.0.4") < 0 &&
        compareVersions("1.0.7", "1.1") < 0 && compareVersions("1.4.pr6.11", "1.4.pr6") > 0 &&
        compareVersions("1.4.pr6.12", "1.4.pr6.11") > 0);
  CHECK(compareVersions("1.2.0-beta2", "1.2.0-beta1") > 0 && compareVersions("v1.1.0", "1.1.0") == 0);
  CHECK(versionOfAsset("ESPectrum.1.4.15.bin", "espectrum") == "1.4.15" &&
        versionOfAsset("CPCESP-1.0.zip", "cpcesp") == "1.0");
  CHECK(versionOfAsset("other.bin", "cpcesp") == "other" &&
        versionOfAsset("ESPectrum1.0rc1.hotfix1.bin", "espectrum") == "1.0rc1.hotfix1");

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
  have.loader = "1.4.0";
  have.files[TARGET_ESPECTRUM].insert("espectrum.1.4.11.bin");
  // one file per version, loader-<version>.bin; the files of the versions with two apps (before
  // 1.4.0: loader-update-, network-) and the full image are for another partition table or for USB
  std::vector<Release> mine = {
    release("v1.5.0-beta1", true, { "loader-1.5.0-beta1.bin", "loader-full-1.5.0-beta1.bin", "sd.zip" }),
    release("v1.4.0", false, { "loader-full-1.4.0.bin", "loader-1.4.0.bin" }),
    release("v1.3.1", false, { "loader-full-1.3.1.bin", "loader-update-1.3.1.bin", "network-1.3.1.bin" })
  };
  std::vector<Offer> o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, false, have);
  if (!o.empty()) {
    std::string packed;
    Offer back;
    packOffer(o[0], packed);
    CHECK(unpackOffer(packed, back) && offerUrl(back) == offerUrl(o[0]) && back.sha256 == o[0].sha256);
    CHECK(back.size == o[0].size && back.state == o[0].state && back.file == o[0].file);
    packed.resize(packed.size() - 1);
    CHECK(!unpackOffer(packed, back));
  }
  CHECK(o.size() == 1 && o[0].target == TARGET_LOADER && o[0].version == "1.4.0" && o[0].state == OFFER_INSTALLED);
  o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, true, have);
  CHECK(o.size() == 2 && o[0].version == "1.5.0-beta1" && o[0].state == OFFER_NEW && o[0].prerelease &&
        o[1].state == OFFER_INSTALLED);
  have.loader = "1.5.0";
  o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, true, have);
  CHECK(o.size() == 2 && o[0].state == OFFER_OLDER && o[1].state == OFFER_OLDER);
  std::vector<Release> zx = { release("v1.4.15", false, { "ESPectrum.1.4.15.bin", "firmware.upg", "firmware.bin" }),
                              release("v1.4.11", false, { "ESPectrum.1.4.11.bin", "firmware.upg" }) };
  zx[1].draft = true;
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, zx, false, have);
  CHECK(o.size() == 1 && o[0].version == "1.4.15" && o[0].state == OFFER_NEW && o[0].asset == "ESPectrum.1.4.15.bin");
  CHECK(o.size() == 1 &&
        offerUrl(o[0]) == "https://github.com/EremusOne/ESPectrum/releases/download/v1.4.15/ESPectrum.1.4.15.bin");
  zx[1].draft = false;
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, zx, false, have);
  CHECK(o.size() == 2 && o[1].state == OFFER_ON_CARD);

  // a web installer: the manifest of its Install button (ESP Web Tools)
  WebManifest m;
  const std::string MANIFEST = "https://example.com/firmware/espectrum/manifest.json";
  CHECK(parseManifest("{\n  \"name\": \"ESPectrum\",\n  \"version\": \"1.5\",\n  \"new_install_improv_wait_time\": 0,\n"
                      "  \"builds\": [ { \"chipFamily\": \"ESP32\",\n"
                      "    \"parts\": [ { \"path\": \"ESPectrum-1.5.bin?via=flasher\", \"offset\": 0 } ] } ]\n}",
                      m) &&
        m.name == "ESPectrum" && m.version == "1.5" && m.path == "ESPectrum-1.5.bin?via=flasher" && m.offset == 0);
  CHECK(manifestFileUrl(MANIFEST, m.path) == "https://example.com/firmware/espectrum/ESPectrum-1.5.bin");
  CHECK(manifestFileUrl(MANIFEST, "/bin/a.bin") == "https://example.com/bin/a.bin" &&
        manifestFileUrl(MANIFEST, "https://cdn.example.org/a.bin#x") == "https://cdn.example.org/a.bin" &&
        manifestFileUrl("https://example.com", "a.bin") == "https://example.com/a.bin");
  // several parts: the app; another chip only: nothing; not JSON or no version: nothing
  CHECK(parseManifest("{\"version\":\"v2\",\"builds\":[{\"chipFamily\":\"ESP32-S3\",\"parts\":[{\"path\":\"s3.bin\","
                      "\"offset\":0}]},{\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"boot.bin\",\"offset\":4096},"
                      "{\"path\":\"app.bin\",\"offset\":65536}]}]}",
                      m) &&
        m.path == "app.bin" && m.offset == 0x10000);
  CHECK(!parseManifest("{\"version\":\"1\",\"builds\":[{\"chipFamily\":\"ESP32-C3\",\"parts\":[{\"path\":\"c3.bin\","
                       "\"offset\":0}]}]}",
                       m) &&
        !parseManifest("<html>404</html>", m) && !parseManifest("{\"builds\":[]}", m) &&
        !parseManifest("{\"version\":\"1\",\"builds\":[", m));
  CHECK(parseManifest("{\"version\":\"v1.5\",\"builds\":[{\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"x.bin\","
                      "\"offset\":0}]}]}",
                      m));
  {
    // whatever else it has is not kept, and what is used has an end
    std::string much = "{\"version\":\"1.6\",\"other\":[0";
    for (int i = 0; i < 3000; ++i) much += ",0";
    const std::string build = "],\"builds\":[{\"x\":{\"path\":1},\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"";
    const std::string end = "\",\"offset\":0}]}]}";
    WebManifest w;
    CHECK(parseManifest(much + build + "y.bin" + end, w) && w.version == "1.6" && w.path == "y.bin");
    CHECK(!parseManifest(much + build + std::string(2000, 'y') + end, w));
  }
  o = offersOfManifest(MANIFEST, TARGET_ESPECTRUM, m, have);
  CHECK(o.size() == 1 && o[0].version == "1.5" && o[0].file == "ESPectrum.1.5.bin" && o[0].asset == "x.bin" &&
        o[0].state == OFFER_NEW && offerUrl(o[0]) == "https://example.com/firmware/espectrum/x.bin");
  have.files[TARGET_ESPECTRUM].insert("espectrum.1.5.bin");
  CHECK(offersOfManifest(MANIFEST, TARGET_ESPECTRUM, m, have)[0].state == OFFER_ON_CARD);
  CHECK(offersOfManifest(MANIFEST, TARGET_LOADER, m, have).empty());
  // a version with a space takes the name of the file names: the copy on the card is found
  m.version = "0.1 alpha";
  have.files[TARGET_MSPX].insert("mspx.0.1.alpha.bin");
  o = offersOfManifest(MANIFEST, TARGET_MSPX, m, have);
  CHECK(o.size() == 1 && o[0].version == "0.1.alpha" && o[0].file == "MSPX.0.1.alpha.bin" &&
        o[0].state == OFFER_ON_CARD);
}

static void testHid() {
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

static void testBtShare() {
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
}

static void testPads() {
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
static void testCharset() {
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

// The starts that failed in a row (starts.h)
static void testStarts() {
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

static void testTextWidths() {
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
    for (Str s : { S_H_INFO, S_H_CREDITS, S_H_SLOTS }) fits("option", l, textOf(s, l), (300 - 106) / 6);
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
                   S_HELP_CREDITS,     S_HELP_SLOTS }) {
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
    for (Str s : { S_Q_FORCE, S_BT_Q_RESTART, S_FTP_Q_ANON })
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

// Extra emulators of loader.ini: parsed, kept by Config, in the catalogue, on the web page, offered
static void testExtraEmulators() {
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
static void testLogos() {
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

// the settings of an NVS partition made by ESP-IDF (tests/data/nvs-sample.csv)
static void testNvsRead() {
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
static void testSettingsRoundTrip() {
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
static void testNvsEdit() {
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

// Versions in the order they were published: an undated one keeps its place next to the one under it
static void testSortByDate() {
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

// A version on the card known by the fingerprint the cache has of its file, whatever its name
// The free clusters of a table of 1000 (8 sectors: two pieces of 4)
static void testFatFree() {
  std::vector<uint32_t> fat(1024, 0x0FFFFFFF);
  int reads = 0;
  auto find = [&](uint32_t first, uint32_t run) {
    uint8_t buffer[4 * 512];
    reads = 0;
    return fatFindFree<4>(first, 1000, run, buffer, [&](uint32_t sector, uint8_t * to) {
      ++reads;
      for (uint32_t i = 0; i < 512; ++i) {  // past the end of the table there is something else
        uint32_t at = sector * 128 + i, e = at < fat.size() ? fat[at] : 0;
        memcpy(to + i * 4, &e, 4);
      }
      return true;
    });
  };
  CHECK(find(2, 4) == 0);
  fat[300] = 0;
  CHECK(find(2, 4) == 300);    // only one: better than nothing
  CHECK(find(301, 4) == 300);  // before where it starts
  for (int c = 700; c < 720; ++c) fat[c] = 0;
  CHECK(find(2, 4) == 700);
  CHECK(find(705, 4) == 705 && reads == 1);
  CHECK(find(718, 4) == 700);  // two left there, and the whole run from the beginning
  CHECK(find(718, 2) == 718);
  fat[700] = 0xF0000000;  // the 4 high bits are not of the entry
  CHECK(find(690, 20) == 700);
  for (int c = 0; c < 2; ++c) fat[c] = 0;  // these two are not clusters
  for (int c = 998; c < 1024; ++c) fat[c] = 0;
  CHECK(find(998, 4) == 700);  // a run does not go over the end
  CHECK(find(5000, 4) == 700 && find(0, 4) == 700);
  CHECK(fatFindFree<4>(2, 1000, 4, (uint8_t *)&fat[0], [](uint32_t, uint8_t *) { return false; }) == 0);
}

static void testFileFit() {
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

// The keyboard on the screen of the WiFi mode: every printable character, the cursor, the keys
static void testOsk() {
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

// The last fault, kept on the card for the web page: its file read back, and counted
static void testFault() {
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

// The list of known images of the card (/.loader/firmware.db): used when newer than the one built in,
// with only its lines that differ kept. Last of the tests: the list in use stays that of the card.
static void testDbFile() {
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

// The heap the code under test takes: tests/run.sh links with -Wl,--wrap for malloc and its family
// (TEST_MEMORY), and new and delete go through them. Each test reports the most it held at once, on
// a PC of 64 bits: more than on the ESP32, but it shows which change made a test take more.
#ifdef TEST_MEMORY
#include <malloc.h>
#include <new>
extern "C" {
void * __real_malloc(size_t);
void * __real_calloc(size_t, size_t);
void * __real_realloc(void *, size_t);
void __real_free(void *);
static long heapNow = 0, heapPeak = 0;
static void * taken(void * p) {
  if (p) heapNow += (long)malloc_usable_size(p);
  if (heapNow > heapPeak) heapPeak = heapNow;
  return p;
}
static void given(void * p) {
  if (p) heapNow -= (long)malloc_usable_size(p);
}
void * __wrap_malloc(size_t n) { return taken(__real_malloc(n)); }
void * __wrap_calloc(size_t n, size_t size) { return taken(__real_calloc(n, size)); }
void * __wrap_realloc(void * p, size_t n) {
  long before = p ? (long)malloc_usable_size(p) : 0;
  void * q = __real_realloc(p, n);
  if (q || !n) heapNow -= before;
  return taken(q);
}
void __wrap_free(void * p) {
  given(p);
  __real_free(p);
}
}
void * operator new(size_t n) {
  void * p = malloc(n ? n : 1);
  if (!p) abort();
  return p;
}
void * operator new[](size_t n) { return operator new(n); }
void operator delete(void * p) noexcept { free(p); }
void operator delete[](void * p) noexcept { free(p); }
void operator delete(void * p, size_t) noexcept { free(p); }
void operator delete[](void * p, size_t) noexcept { free(p); }
static void heapStart() { heapPeak = heapNow; }
static long heapTaken(long start) { return heapPeak - start; }
static long heapHeld() { return heapNow; }
#else
static void heapStart() {}
static long heapTaken(long) { return -1; }
static long heapHeld() { return 0; }
#endif

struct Test {
  const char * name;
  void (*run)();
};

// Runs every test and prints its time, its checks failed and the heap it took; the same table goes, as
// Markdown, to the file named by TEST_REPORT (the job summary in CI).
// The app of an image: the good ones are found wherever they are, and the damaged ones are told before the flash
static void testFindApp() {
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

// The search of a video mode: every mode the same times, the first one VGA, and it ends
static void testVideoScan() {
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

// What a person writes in loader.ini by hand
static void testConfigByHand() {
  const std::string ini = SD_ROOT "/loader.ini";
  auto load = [&](std::string const & text) {
    write(ini, text);
    Config c;
    c.load();
    return c;
  };
  // on and off, in words too; what is neither leaves the default one
  for (const char * on : { "1", "true", "Yes", "ON", "2" })
    CHECK(load(std::string("log = ") + on + " ; mine\n").log && load(std::string("wifi_start=") + on + "\n").wifiStart);
  for (const char * off : { "0", "False", "no", "Off", "00" })
    CHECK(!load(std::string("verify=") + off + "\n").verify && !load(std::string("ps2_port2=") + off + "\n").ps2Port2);
  for (const char * other : { "", "maybe", "-", "auto" })
    CHECK(load(std::string("verify=") + other + "\n").verify && !load(std::string("log=") + other + "\n").log &&
          load(std::string("ps2_port2=") + other + "\n").ps2Port2);
  // names in capitals, and the short ones of the video
  Config c = load("theme=NOCHE\nmenu=Carousel\nkeyboard=ES\nvideo=CRT\n");
  CHECK(c.theme == 1 && c.menu == 1 && c.keyboard == "es" && c.video == V_CRT384 && !c.videoAuto);
  c = load("video = vga\n");
  CHECK(c.video == V_VGA400_60 && !c.videoAuto && c.save() && read(ini).find("video=vga400_60\n") == 0);
  // networks: with a space before the '=' the ones round the value are not of it; without it, they are
  const std::string note = "; kept in the flash of the board\n";
  c = load(note + "wifi_ssid = MyNet \r\nwifi_password\t=\tkey;1 2#\r\nap_password =   \nftp_user = me\n");
  CHECK(c.wifiSsid == "MyNet" && c.wifiPassword == "key;1 2#" && c.apPassword.empty() && c.ftpUser == "me");
  CHECK(c.save());
  c = load(read(ini));
  CHECK(c.wifiSsid == "MyNet" && c.wifiPassword == "key;1 2#");
  c = load(note + "wifi_ssid= My Net \nwifi_password= a b \n");
  CHECK(c.wifiSsid == " My Net " && c.wifiPassword == " a b " && c.save());
  c = load(read(ini));
  CHECK(c.wifiSsid == " My Net " && c.wifiPassword == " a b ");
  // the longest ones, whole: 32 bytes and 64 digits
  c.wifiSsid = std::string(32, 'n');
  c.wifiPassword = std::string(64, 'a');
  CHECK(c.save());
  c = load(read(ini));
  CHECK(c.wifiSsid.size() == 32 && c.wifiPassword.size() == 64);
  // a line end in a value writes no other setting, and what was there stays
  for (const char * bad : { "x\nautoboot=0", "x\rautoboot=0" }) {
    c = load("wifi_ssid=Home\nautoboot=7\n");
    c.wifiSsid = bad;
    c.log = true;
    CHECK(!iniTextOk(bad) && !c.save());
    Config d;
    d.load();
    CHECK(d.wifiSsid == "Home" && d.autoboot == 7 && d.log);
  }
  // far more extra emulators than there can be, and one with thousands of files
  std::string text;
  for (int i = 1; i <= 2000; ++i)
    text += "extra_emulator" + std::to_string(i % 32 + 1) + "=emu" + std::to_string(i) + " | E\n";
  load(text);
  CHECK(emulators().size() == 3 + MAX_EXTRA_EMULATORS);
  std::string files, bars(2000, '|');
  for (int i = 0; i < 500; ++i) files += "a,";
  load("extra_emulator1=one | One | | | | " + files + "\nextra_emulator2=two" + bars + "\n");
  CHECK(emulators().size() == 5 && emulators()[3].files.size() == MAX_EXTRA_FILES && emulators()[4].key == "two");
  setExtraEmulators({});
  remove(ini.c_str());
}

// A loader.ini with the read-only attribute is not replaced, and nothing is left half done
static void testConfigReadOnly() {
  const std::string ini = SD_ROOT "/loader.ini", text = "autoboot=7\nvideo=auto\n";
  write(ini, text);
  Config c;
  c.load();
  CHECK(c.autoboot == 7 && c.videoAuto && !Config::readOnly());
  // the mode used after a search nobody answered is not saved with the rest
  c.video = V_VGA400_60;
  c.autoboot = 9;
  CHECK(c.save() && read(ini).find("\nvideo=auto\n") != std::string::npos);
  if (geteuid() != 0) {  // root writes everything
    chmod(ini.c_str(), 0444);
    const std::string before = read(ini);
    c.autoboot = 3;
    CHECK(Config::readOnly() && !c.save() && read(ini) == before);
    CHECK(access(SD_ROOT "/loader.tmp", F_OK) != 0);
    chmod(ini.c_str(), 0644);
    CHECK(!Config::readOnly() && c.save() && read(ini).find("autoboot=3\n") != std::string::npos);
  }
  remove(ini.c_str());
}

// The sectors of a folder being emptied that the card is not asked for (fatsweep.h)
static void testFatSweep() {
  std::unique_ptr<DeletedSectors> d(new DeletedSectors);
  uint8_t is[512], got[512], empty[512];
  memset(is, 7, sizeof(is));
  memset(empty, DeletedSectors::ENTRY, sizeof(empty));
  for (uint32_t s : { 100, 101, 102, 200 }) d->add(s, 0);
  CHECK(d->size() == 2 && d->has(100) && d->has(102) && d->has(200) && !d->has(99) && !d->has(103) && !d->has(201));
  CHECK(d->read(101, got) && memcmp(got, empty, 512) == 0 && !d->read(103, got));
  // a folder inside: its own go when it is done, also the ones next to those of the other
  int before = d->size();
  d->add(201, before);
  CHECK(d->size() == 3 && d->has(201));
  d->cut(before);
  CHECK(d->has(200) && !d->has(201));
  // written since, whole or in part of what is known
  d->written(101, 1);
  CHECK(!d->has(100) && !d->has(101) && d->has(200));
  d->written(150, 51);
  CHECK(!d->has(200));
  d->cut(0);
  // more groups than there is room for: the rest is read from the card
  for (int i = 0; i < DeletedSectors::RUNS + 5; ++i) d->add(1000 + i * 2, 0);
  CHECK(d->size() == DeletedSectors::RUNS && d->has(1000) && !d->has(1000 + DeletedSectors::RUNS * 2));
  // the last sector of the table of clusters, as it was read or written
  d->wasRead(40, is);
  CHECK(!d->read(40, got));  // it is not known where the table is
  d->tableAt(32, 64);
  d->wasRead(64, is);
  CHECK(!d->read(64, got));
  d->wasRead(40, is);
  CHECK(d->read(40, got) && memcmp(got, is, 512) == 0 && !d->read(41, got));
  d->written(33, 8);
  CHECK(!d->read(40, got));
  CHECK(DeletedSectors::only(empty) && !DeletedSectors::only(is));
  empty[511 - 31] = 0;
  CHECK(!DeletedSectors::only(empty));
}

// The long texts and names of the screen, over several lines (layout.h)
static void testWrapText() {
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

int main() {
  static const Test tests[] = {
    { "videoScan", testVideoScan },
    { "config read-only", testConfigReadOnly },
    { "config by hand", testConfigByHand },
    { "catalog", testCatalog },
    { "config", testConfig },
    { "wrapText", testWrapText },
    { "many images", testManyImages },
    { "config unread", testConfigUnread },
    { "config formats", testConfigFormats },
    { "config replaced", testConfigReplaced },
    { "menu", testMenu },
    { "store", testStore },
    { "flashSync", testFlashSync },
    { "settingsRoundTrip", testSettingsRoundTrip },
    { "fatFree", testFatFree },
    { "fatSweep", testFatSweep },
    { "slots", testSlots },
    { "slotChoice", testSlotChoice },
    { "customRoms", testCustomRoms },
    { "card file", testCardFile },
    { "fingerprint", testFingerprint },
    { "zip", testZip },
    { "findApp", testFindApp },
    { "files", testFiles },
    { "releases", testReleases },
    { "rateLimit", testRateLimit },
    { "resume", testResume },
    { "offers", testOffers },
    { "extraEmulators", testExtraEmulators },
    { "logos", testLogos },
    { "nvsRead", testNvsRead },
    { "nvsEdit", testNvsEdit },
    { "sortByDate", testSortByDate },
    { "pads", testPads },
    { "btShare", testBtShare },
    { "sdExplorer", testSdExplorer },
    { "hid", testHid },
    { "charset", testCharset },
    { "starts", testStarts },
    { "textWidths", testTextWidths },
    { "fileFit", testFileFit },
    { "spaceMark", testSpaceMark },
    { "osk", testOsk },
    { "fault", testFault },
    { "dbFile", testDbFile },
  };
  FILE * report = getenv("TEST_REPORT") ? fopen(getenv("TEST_REPORT"), "a") : nullptr;
  if (report) fprintf(report, "### PC tests\n\n| test | result | ms | heap taken (KB) |\n|---|---|--:|--:|\n");
  double total = 0;
  for (auto const & t : tests) {
    struct timespec a, b;
    int before = failures;
    long held = heapHeld();
    heapStart();
    clock_gettime(CLOCK_MONOTONIC, &a);
    t.run();
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    long heap = heapTaken(held);
    total += ms;
    char kb[24] = "-";
    if (heap >= 0) snprintf(kb, sizeof kb, "%.1f", heap / 1024.0);
    printf("%-20s %7.1f ms  %8s KB  %s\n", t.name, ms, kb, failures == before ? "ok" : "FAILED");
    if (report) fprintf(report, "| %s | %s | %.1f | %s |\n", t.name, failures == before ? "ok" : "**failed**", ms, kb);
  }
  int count = (int)(sizeof tests / sizeof tests[0]);
  if (report) {
    fprintf(report, "\n%d tests in %.0f ms: %s\n", count, total,
            failures ? "**checks failed**, see the log" : "all passed");
    fclose(report);
  }
  printf(failures ? "%d checks failed\n" : "all tests passed\n", failures);
  return failures != 0;
}
