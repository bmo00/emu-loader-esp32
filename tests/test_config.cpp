// loader.ini: read, saved, changed by hand, and its passwords.
#include <map>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "catalog.h"
#include "config.h"
#include "layout.h"
#include "offers.h"
#include "releases.h"
#include "secret.h"
#include "store.h"
#include "test.h"
#include "themes.h"
#include "video.h"

// The flash of the board, for config.cpp
static std::map<std::string, std::string> secrets;
static bool secretsFail = false;
std::string secretRead(const char * key) { return secrets.count(key) ? secrets[key] : ""; }
bool secretWrite(const char * key, std::string const & value) {
  if (!secretsFail) secrets[key] = value;
  return !secretsFail;
}

// The passwords of the WiFi: in the flash, or in loader.ini if the user puts them there
void testPasswords() {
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

// Settings the card does not give are not saved over: a folder in its place exists and cannot be read
void testConfigUnread() {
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
void testConfigReplaced() {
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

// The options back to their defaults: the start after it is a first start, without anything of before
void testConfigReset() {
  const std::string ini = SD_ROOT "/loader.ini", tmp = SD_ROOT "/loader.tmp";
  const std::string extra = "extra_emulator3=mine | Mine | Computer ; " + std::string(3000, 'x');
  write(ini, "language=fr\r\nvideo=crt384\r\nwifi_ssid=Home\r\nftp=1\r\nextra_emulator1=\r\n" + extra +
                 "\r\nextra_emulator7=other | Other | | | |\r\n");
  secrets = { { "wifi", "Home\nsecret12" }, { "ftp", "secret34" }, { "ap", "secret56" } };
  Config c;
  c.load();
  c.readPasswords();
  CHECK(!c.created && c.ftpPassword == "secret34");
  write(tmp, "language=it\n");  // of a save that was cut: it does not come back
  CHECK(Config::reset() && exists(ini) && !exists(tmp));
  Config again;
  again.load();
  again.movePasswords();
  again.readPasswords();
  CHECK(again.created && again.lang == LANG_EN && again.videoAuto && !again.ftp && again.wifiSsid.empty());
  CHECK(again.wifiPassword.empty() && again.ftpPassword.empty() && again.apPassword.empty());
  // the built-in file but for the emulators and the language, which is asked until it is chosen
  std::string text = read(ini);
  CHECK(text.find("\nlanguage=\n") != std::string::npos && text.find("\r") == std::string::npos);
  CHECK(text.find("\n" + extra + "\nextra_emulator7=other | Other | | | |\n") != std::string::npos);
  CHECK(text.find("extra_emulator1=\n") == std::string::npos);
  again.lang = LANG_ES;
  CHECK(again.save());
  Config chosen;
  chosen.load();
  CHECK(!chosen.created && chosen.lang == LANG_ES);
  // without a file, and one that is not a text: as built in
  remove(ini.c_str());
  CHECK(Config::reset());
  std::string plain = read(ini);
  CHECK(plain.find("\nextra_emulator1=\n") != std::string::npos && plain.size() > 15000);
  write(ini, std::string("\xFF\xFEl\0", 4));
  CHECK(Config::reset() && read(ini) == plain);
  // of whoever put the attribute: nothing changes, not even the passwords
  write(ini, "language=fr\n");
  secrets = { { "ftp", "secret34" } };
  chmod(ini.c_str(), 0444);
  if (access(ini.c_str(), W_OK) != 0) CHECK(!Config::reset() && exists(ini) && secrets["ftp"] == "secret34");
  chmod(ini.c_str(), 0644);
  // a flash that cannot be written does not stop it
  secretsFail = true;
  CHECK(Config::reset() && read(ini) == plain);
  secretsFail = false;
  remove(ini.c_str());
  c.load();  // no extra emulators for the tests after this one
  secrets.clear();
}

// A loader.ini made elsewhere: other ends of line, the mark of UTF-8, long lines, UTF-16
void testConfigFormats() {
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

void testConfig() {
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

  write(SD_ROOT "/loader.ini", "; my note\r\n[loader]\r\n autoboot = 8 ; slow "
                               "TV\r\nVIDEO=CRT384\r\nlanguage=es\r\nlog=1\r\nserial_control=1\r\n");
  Config d;
  d.load();
  CHECK(d.autoboot == 8 && d.video == V_CRT384 && !d.videoAuto && d.lang == LANG_ES && d.log);
  CHECK(d.serialControl && !fresh.serialControl);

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

  // the number keys: read, and written only those that have something or had their line
  CHECK(text.find("key_") == std::string::npos);
  write(SD_ROOT "/loader.ini", "key_1 = espectrum/1.5 ; mine\nkey_9=cpcesp\nkey_3=\nkey_0=mspx\nkey_12=mspx\n");
  Config k;
  k.load();
  CHECK(k.numberBoot[0] == "espectrum/1.5" && k.numberBoot[8] == "cpcesp");
  for (int i = 1; i < 8; ++i) CHECK(k.numberBoot[i].empty());
  k.numberBoot[8].clear();
  k.numberBoot[4] = "mspx/MSPX 0.28";
  CHECK(k.save());
  text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("key_1=espectrum/1.5\n") != std::string::npos);
  CHECK(text.find("key_9=\n") != std::string::npos && text.find("key_5=mspx/MSPX 0.28\n") != std::string::npos);
  CHECK(text.find("key_2") == std::string::npos && text.find("key_12=mspx\n") != std::string::npos);
  Config back;
  back.load();
  CHECK(back.numberBoot[4] == "mspx/MSPX 0.28" && back.numberBoot[8].empty());
  // and the preset of each one: a name that cannot be one is not taken
  CHECK(text.find("preset_") == std::string::npos);
  write(SD_ROOT "/loader.ini", "key_1=espectrum/1.5\npreset_1 = 128K es ; mine\npreset_2=a[b\npreset_3=\npreset_0=x\n");
  Config pk;
  pk.load();
  CHECK(pk.numberPreset[0] == "128K es" && pk.numberPreset[1].empty() && pk.numberPreset[2].empty());
  pk.numberPreset[0] = "48K";
  pk.numberPreset[6] = "Pentagon";
  CHECK(pk.save());
  text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("preset_1=48K\n") != std::string::npos && text.find("preset_7=Pentagon\n") != std::string::npos);
  // a line that was there stays, with what is in use
  CHECK(text.find("preset_2=\n") != std::string::npos && text.find("preset_3=\n") != std::string::npos);
  CHECK(text.find("preset_4") == std::string::npos && text.find("preset_0=x\n") != std::string::npos);

  // the folders of the games: the ones that cannot be a folder are not taken, and one with nothing has no line
  CHECK(folderTextOk("") && folderTextOk("GAMES/ZX Spectrum") && !folderTextOk("/A") && !folderTextOk("A/"));
  CHECK(!folderTextOk("A//B") && !folderTextOk("A/../B") && !folderTextOk(".loader") && !folderTextOk("A;B"));
  CHECK(!folderTextOk("A/B.") && !folderTextOk("A\\B") && !folderTextOk(std::string(64, 'A')));
  write(SD_ROOT "/loader.ini", "folder_spectrum = ZX/Games\nfolder_cpc=../x\nfolder_roms=\n");
  Config fo;
  fo.load();
  CHECK(fo.folderOf(0) == "ZX/Games" && fo.folderOf(1) == "CPC" && fo.folderOf(2) == "MSX");
  CHECK(fo.folderOf(3) == "SPECTRUM/ROMS" && fo.gameFolder[1].empty());
  fo.gameFolder[2] = "Carts";
  fo.gameFolder[0].clear();
  CHECK(fo.save());
  text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("folder_spectrum=\n") != std::string::npos && text.find("folder_msx=Carts\n") != std::string::npos);
  CHECK(text.find("folder_cpc=\n") != std::string::npos && text.find("folder_roms=\n") != std::string::npos);
  // the video mode of its own of an emulator: empty or wrong is as the menu, and a line is only written if it was
  // there or says something
  write(SD_ROOT "/loader.ini", "video=vga400_60\nvideo_espectrum = CRT384\nvideo_cpcesp=nothing\n");
  Config vo;
  vo.load();
  CHECK(vo.videoOf("espectrum") == V_CRT384 && vo.videoOf("cpcesp") == -1 && vo.videoOf("mspx") == -1);
  CHECK(vo.videoOf("coco") == -1 && vo.video == V_VGA400_60);
  vo.emulatorVideo[0] = -1;
  vo.emulatorVideo[1] = V_VGA720X576_50;
  CHECK(vo.save());
  text = read(SD_ROOT "/loader.ini");
  CHECK(text.find("video_espectrum=\n") != std::string::npos && text.find("video_mspx") == std::string::npos);
  CHECK(text.find("video_cpcesp=vga720x576_50\n") != std::string::npos &&
        text.find("video=vga400_60\n") != std::string::npos);
  vo.emulatorVideo[2] = V_VGA384_50;
  CHECK(vo.save() && read(SD_ROOT "/loader.ini").find("video_mspx=vga384_50\n") != std::string::npos);
}

// What a person writes in loader.ini by hand
void testConfigByHand() {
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
void testConfigReadOnly() {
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
