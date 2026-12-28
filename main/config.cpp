#include "config.h"

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "binfile.h"
#include "catalog.h"
#include "logger.h"
#include "secret.h"
#include "text.h"
#include "themes.h"

#define INI SD_ROOT "/loader.ini"
#define TMP SD_ROOT "/loader.tmp"

static const char * const FILTER_KEY[FILTER_COUNT] = { "all", "release", "rc", "prerelease", "beta", "alpha" };

// Web installers of the built-in emulators, in the order of OFFICIAL_WEB
static const char * const WEB_KEY[WEB_COUNT] = { "web_espectrum", "web_cpcesp", "web_mspx" };

// The loader.ini written on a card without one: tools/loader.ini.example (tools/make_ini.py)
#include "loader_ini.inc"

// Keys whose value is everything after the =, comment characters included (network names and passwords)
static bool rawKey(std::string const & key) {
  return key == "wifi_ssid" || key == "wifi_password" || key == "ap_password" || key == "ftp_user" ||
         key == "ftp_password";
}

// Written over the line of a password that is in the flash. NOTE_MARK tells load() that the user knows, so
// a password without the ';' was put there on purpose
static const char NOTE_MARK[] = "kept in the flash of the board";
static const char NOTE[] = "; This password is kept in the flash of the board, not on the card. To keep it in\n"
                           "; this file instead, remove the ';' and write it after the '=':\n";

static bool passwordKey(std::string const & key) {
  return key == "wifi_password" || key == "ap_password" || key == "ftp_password";
}

bool ftpTextOk(std::string const & s) {
  for (unsigned char c : s)
    if (c < 32 || c == 127) return false;
  return s.size() <= 63;
}

// Splits "key = value ; comment"; false for comments, sections and empty lines
static bool parse(std::string const & line, std::string & key, std::string & value) {
  std::string s = trim(line.substr(0, line.find_first_of(";#")));
  size_t eq = s.find('=');
  if (eq == std::string::npos) return false;
  key = trim(s.substr(0, eq));
  key = toLower(key);
  if (rawKey(key)) {
    value = line.substr(line.find('=') + 1);
    while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) value.pop_back();
  } else
    value = trim(s.substr(eq + 1));
  return true;
}

// False if the card did not give it whole
static bool readAll(const char * path, std::string & s) {
  s.clear();
  FILE * f = fopen(path, "rb");
  if (!f) return false;
  // in one piece: growing on its own it takes three times the file, and with two dozen emulators and the picture
  // kept from the WiFi mode there was no room for that (ESPectrum without PSRAM)
  struct stat st;
  if (stat(path, &st) == 0 && st.st_size > 0) s.reserve(std::min<size_t>(st.st_size, 65536));
  char b[128];
  size_t r;
  while ((r = fread(b, 1, sizeof(b), f)) > 0 && s.size() < 65536) s.append(b, r);
  bool ok = !ferror(f);
  fclose(f);
  return ok;
}

// Whether a file is not on the card: not the same as a card that does not answer
static bool missing(const char * path) {
  struct stat st;
  return stat(path, &st) != 0 && errno == ENOENT;
}

// A mode by its name in loader.ini, or by the number CPCESP uses for it; -1 if it is none
static int videoIndex(std::string const & v) {
  for (int i = 0; i < VIDEO_COUNT; ++i)
    if (strcasecmp(v.c_str(), VIDEO_INFO[i].key) == 0) return i;
  if (v.size() == 1 && v[0] >= '0' && v[0] <= '9' && v[0] - '0' < VIDEO_COUNT) return v[0] - '0';
  return -1;
}

static int offset(std::string const & v) {
  int n = atoi(v.c_str());
  return n < -16 ? -16 : (n > 16 ? 16 : n);
}

void Config::load() {
  // Read before anything is decided: a card that failed for a moment looked like one without settings, and the next
  // save wrote the default ones over those of the user
  std::string text, key, value;
  unread = false;
  bool found = false;
  for (int i = 0; i < 3 && !found && !missing(INI); ++i) {
    if (i) usleep(100000);
    found = readAll(INI, text);
  }
  if (!found) {
    // recover from an interrupted save, or start from the template
    if (!missing(INI))
      unread = true;
    else if (!missing(TMP))
      unread = rename(TMP, INI) != 0 || !readAll(INI, text);
    else {
      // without memory for it the defaults are used, and the next start tries again
      FILE * f = inflateText(INI_DEFLATED, sizeof(INI_DEFLATED), INI_SIZE, text) ? fopen(INI, "wb") : nullptr;
      if (f) {
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
      }
      created = true;
      absent = !f;
    }
  }
  std::vector<EmulatorInfo> extraEmulators;  // kept once, in emulators(): two dozen take 9 KB
  wifiPasswordInIni = apPasswordInIni = ftpPasswordInIni = passwordNote = passwordLine = false;
  bool otherWeb = false;  // an address that is not the official one: the file is written again
  if (unread) {
    LOG("loader.ini could not be read, error %d", errno);
    text.clear();
  }
  passwordNote = text.find(NOTE_MARK) != std::string::npos;
  for (size_t p = 0; p < text.size();) {
    size_t e = text.find('\n', p);
    if (e == std::string::npos) e = text.size();
    if (parse(text.substr(p, e - p), key, value)) {
      passwordLine = passwordLine || passwordKey(key);
      if (key == "autoboot") {
        int n = atoi(value.c_str());
        autoboot = n < 0 ? 0 : (n > 600 ? 600 : n);
      } else if (key == "video") {
        if (videoIndex(value) >= 0) {
          video = (VideoMode)videoIndex(value);
          videoAuto = false;
        } else if (strcasecmp(value.c_str(), "auto") == 0)
          videoAuto = true;
      } else if (key == "video_try") {
        videoTry = videoIndex(value);
      } else if (key == "scan_seconds") {
        int n = atoi(value.c_str());
        scanSeconds = n < 2 ? 2 : (n > 10 ? 10 : n);
      } else if (key == "verify") {
        verify = atoi(value.c_str()) != 0;
      } else if (key == "joystick_sync") {
        joystickSync = atoi(value.c_str()) != 0;
      } else if (key == "reset_button_off") {
        resetButtonOff = atoi(value.c_str()) != 0;
      } else if (key == "csync") {
        compositeSync = atoi(value.c_str()) != 0;
      } else if (key == "easter_eggs") {
        easterEggs = atoi(value.c_str()) != 0;
      } else if (key == "menu") {
        int m = menuIndex(value);
        if (m >= 0) menu = m;
      } else if (key == "theme") {
        int t = themeIndex(value);
        if (t >= 0) theme = t;
      } else if (key == "board_sync") {
        boardSync = atoi(value.c_str()) != 0;
      } else if (key == "start_msg_off") {
        startMsgOff = atoi(value.c_str()) != 0;
      } else if (key == "audio_in") {
        audioIn = 0;
        for (int pin : AUDIO_PINS)
          if (atoi(value.c_str()) == pin) audioIn = pin;
      } else if (key == "audio_on") {
        audioOn = atoi(value.c_str()) != 0;
      } else if (key == "loader_offer") {
        loaderOffer = atoi(value.c_str()) != 0;
      } else if (key == "wifi_start") {
        wifiStart = atoi(value.c_str()) != 0;
      } else if (key == "bluetooth") {
        bluetooth = atoi(value.c_str()) != 0;
      } else if (key == "bluetooth_share") {
        bluetoothShare = atoi(value.c_str()) != 0;
      } else if (key == "screensaver") {
        screensaver = std::max(0, std::min(60, atoi(value.c_str())));
      } else if (key == "ps2_port2") {
        ps2Port2 = value != "off" && value != "0";
      } else if (key == "video_sync") {
        videoSync = atoi(value.c_str()) != 0;
      } else if (key == "log") {
        log = atoi(value.c_str()) != 0;
      } else if (key == "filter") {
        for (int i = 0; i < FILTER_COUNT; ++i)
          if (strcasecmp(value.c_str(), FILTER_KEY[i]) == 0) filter = (Filter)i;
      } else if (key == "default") {
        defaultBoot = value;
      } else if (key == "center_x") {
        centerX = offset(value);
      } else if (key == "center_y") {
        centerY = offset(value);
      } else if (key == "wifi_ssid") {
        wifiSsid = value;
      } else if (key == "wifi_password") {
        wifiPassword = value;
        wifiPasswordInIni = !value.empty();
      } else if (key == "wifi_mode") {
        wifiAccessPoint = strcasecmp(value.c_str(), "ap") == 0;
      } else if (key == "ap_password") {
        apPassword = value;
        apPasswordInIni = !value.empty();
      } else if (key == "hostname") {
        // letters, digits and '-' only, as mDNS names
        std::string h;
        for (char c : value)
          if (isalnum((unsigned char)c) || c == '-') h += tolower((unsigned char)c);
        if (!h.empty()) hostname = h.substr(0, 32);
      } else if (key == "update_repo") {
        if (!value.empty()) updateRepo = value;
      } else if (key == "repo_espectrum") {
        emulatorRepo[0] = value;
      } else if (key == "repo_cpcesp") {
        // its name until 1.0, which GitHub redirects
        emulatorRepo[1] = value == "EremusOne/CPCESP_alpha" ? "EremusOne/CPCESP" : value;
      } else if (key == "repo_mspx") {
        emulatorRepo[2] = value;
      } else if (key.compare(0, 4, "web_") == 0) {
        for (int i = 0; i < WEB_COUNT; ++i)
          if (key == WEB_KEY[i]) {
            emulatorWeb[i] = value.empty() ? "" : OFFICIAL_WEB[i];
            otherWeb = otherWeb || value != emulatorWeb[i];
          }
      } else if (key.compare(0, 14, "extra_emulator") == 0 && key.size() >= 15 && key.size() <= 16 &&
                 key.find_first_not_of("0123456789", 14) == std::string::npos && key[14] != '0' &&
                 atoi(key.c_str() + 14) <= MAX_EXTRA_EMULATORS && !value.empty()) {
        EmulatorInfo e;
        if (parseExtraEmulator(value, e)) extraEmulators.push_back(std::move(e));
      } else if (key == "update_channel") {
        updatePrereleases = strcasecmp(value.c_str(), "prerelease") == 0;
      } else if (key == "update_check") {
        updateCheck = atoi(value.c_str()) != 0;
      } else if (key == "db_update") {
        dbUpdate = atoi(value.c_str()) != 0;
      } else if (key == "ftp") {
        ftp = atoi(value.c_str()) != 0;
      } else if (key == "ftp_user") {
        if (ftpTextOk(value)) ftpUser = value;
      } else if (key == "ftp_password") {
        ftpPassword = ftpTextOk(value) ? value : "";
        ftpPasswordInIni = !ftpPassword.empty();
      } else if (key == "keyboard") {
        keyboard = value;
      } else if (key == "sd_khz") {
        int n = atoi(value.c_str());
        sdKHz = n < 400 ? 400 : (n > 40000 ? 40000 : n);
      } else if (key == "language") {
        for (int i = 0; i < LANG_COUNT; ++i)
          if (strcasecmp(value.c_str(), LANG_CODE[i]) == 0) lang = (Lang)i;
      }
    }
    p = e + 1;
  }
  if (!boardSync) startMsgOff = false;  // without the board, some emulators find it at their start message
  if (audioIn == 26 || audioIn == 27) ps2Port2 = false;  // its circuit is on that port
  setExtraEmulators(std::move(extraEmulators));
  if (otherWeb) {
    std::string().swap(text);  // its room, for the save
    save();
  }
}

void Config::keepPasswords() {
  wifiPasswordInIni = wifiPasswordInIni && !wifiPassword.empty();
  apPasswordInIni = apPasswordInIni && !apPassword.empty();
  if (!wifiPasswordInIni && !wifiSsid.empty())
    wifiPasswordInIni = !secretWrite(SECRET_WIFI, wifiSsid + "\n" + wifiPassword);
  if (!apPasswordInIni && !apPassword.empty()) apPasswordInIni = !secretWrite(SECRET_AP, apPassword);
}

void Config::keepFtpPassword() {
  ftpPasswordInIni = ftpPasswordInIni && !ftpPassword.empty();
  if (!ftpPasswordInIni) ftpPasswordInIni = !secretWrite(SECRET_FTP, ftpPassword) && !ftpPassword.empty();
}

void Config::movePasswords() {
  if (passwordNote || !passwordLine) return;
  bool any = wifiPasswordInIni || apPasswordInIni;
  if (wifiPasswordInIni) wifiPasswordInIni = !secretWrite(SECRET_WIFI, wifiSsid + "\n" + wifiPassword);
  if (apPasswordInIni) apPasswordInIni = !secretWrite(SECRET_AP, apPassword);
  // not written: loader.ini is left as it is, and the next start tries again
  if (any && (wifiPasswordInIni || apPasswordInIni)) return;
  save();
}

void Config::readPasswords() {
  if (!wifiPasswordInIni) {
    // of another network: another card, or its name changed by hand
    std::string s = secretRead(SECRET_WIFI);
    size_t end = s.rfind('\n');
    bool same = end != std::string::npos && s.compare(0, end, wifiSsid) == 0;
    wifiPassword = same ? s.substr(end + 1) : "";
  }
  if (!apPasswordInIni) apPassword = secretRead(SECRET_AP);
  readFtpPassword();
}

void Config::readFtpPassword() {
  if (!ftpPasswordInIni) ftpPassword = secretRead(SECRET_FTP);
}

bool Config::save() const {
  const int KEYS = 37 + WEB_COUNT;
  const char * keys[KEYS] = { "autoboot",
                              "video",
                              "video_try",
                              "language",
                              "log",
                              "filter",
                              "video_sync",
                              "verify",
                              "wifi_ssid",
                              "wifi_password",
                              "wifi_mode",
                              "ap_password",
                              "keyboard",
                              "scan_seconds",
                              "center_x",
                              "center_y",
                              "update_channel",
                              "joystick_sync",
                              "screensaver",
                              "wifi_start",
                              "bluetooth",
                              "bluetooth_share",
                              "reset_button_off",
                              "easter_eggs",
                              "csync",
                              "theme",
                              "menu",
                              "board_sync",
                              "start_msg_off",
                              "audio_in",
                              "audio_on",
                              "loader_offer",
                              "update_check",
                              "db_update",
                              "ftp",
                              "ftp_user",
                              "ftp_password",
                              WEB_KEY[0],
                              WEB_KEY[1],
                              WEB_KEY[2] };
  char number[12], scan[12], cx[12], cy[12], saver[12], audio[12];
  snprintf(audio, sizeof(audio), "%d", audioIn);
  snprintf(saver, sizeof(saver), "%d", screensaver);
  snprintf(number, sizeof(number), "%d", autoboot);
  snprintf(scan, sizeof(scan), "%d", scanSeconds);
  snprintf(cx, sizeof(cx), "%d", centerX);
  snprintf(cy, sizeof(cy), "%d", centerY);
  const char * values[KEYS] = { number,
                                videoAuto ? "auto" : VIDEO_INFO[video].key,
                                videoTry >= 0 ? VIDEO_INFO[videoTry].key : nullptr,
                                LANG_CODE[lang],
                                log ? "1" : "0",
                                FILTER_KEY[filter],
                                videoSync ? "1" : "0",
                                verify ? "1" : "0",
                                wifiSsid.c_str(),
                                wifiPasswordInIni ? wifiPassword.c_str() : nullptr,
                                wifiAccessPoint ? "ap" : "station",
                                apPasswordInIni ? apPassword.c_str() : nullptr,
                                keyboard.c_str(),
                                scan,
                                cx,
                                cy,
                                updatePrereleases ? "prerelease" : "release",
                                joystickSync ? "1" : "0",
                                saver,
                                wifiStart ? "1" : "0",
                                bluetooth ? "1" : "0",
                                bluetoothShare ? "1" : "0",
                                resetButtonOff ? "1" : "0",
                                easterEggs ? "1" : nullptr,
                                compositeSync ? "1" : "0",
                                THEME_KEYS[theme],
                                MENU_KEYS[menu],
                                boardSync ? "1" : "0",
                                startMsgOff ? "1" : "0",
                                audio,
                                audioOn ? "1" : "0",
                                loaderOffer ? "1" : "0",
                                updateCheck ? "1" : "0",
                                dbUpdate ? "1" : "0",
                                ftp ? "1" : "0",
                                ftpUser.c_str(),
                                ftpPasswordInIni ? ftpPassword.c_str() : nullptr,
                                emulatorWeb[0].c_str(),
                                emulatorWeb[1].c_str(),
                                emulatorWeb[2].c_str() };
  bool done[KEYS] = {};

  if (unread || (absent && !missing(INI))) return false;
  // line by line from loader.ini to loader.tmp: a copy of the whole file (13 KB, and more while it
  // grows) did not fit next to Bluetooth on a board without PSRAM, and the loader stopped there
  FILE * f = fopen(TMP, "wb");
  if (!f) return false;
  FILE * in = fopen(INI, "rb");
  bool ok = in || missing(INI);
  std::string line, key, value;
  auto put = [&](std::string const & text) { ok = ok && fwrite(text.data(), 1, text.size(), f) == text.size(); };
  auto copy = [&]() {
    int found = -1;
    if (parse(line, key, value))
      for (int i = 0; i < KEYS; ++i)
        if (key == keys[i]) found = i;
    if (found < 0)
      put(line + "\n");
    else if (!done[found]) {
      done[found] = true;
      if (values[found])
        put(std::string(keys[found]) + "=" + values[found] + "\n");
      else if (passwordKey(key))
        put((passwordNote ? "" : NOTE) + (";" + key) + "=\n");
    }
    line.clear();
  };
  if (in) {
    char b[128];
    while (fgets(b, sizeof(b), in)) {
      size_t n = strlen(b);
      bool end = n && b[n - 1] == '\n';
      line.append(b, end ? n - 1 : n);
      if (end) copy();
    }
    if (!line.empty()) copy();
    ok = ok && !ferror(in);
    fclose(in);
  }
  for (int i = 0; i < KEYS; ++i)
    if (!done[i] && values[i]) put(std::string(keys[i]) + "=" + values[i] + "\n");
  ok = (fclose(f) == 0) && ok;
  if (!ok) {
    remove(TMP);
    return false;
  }
  remove(INI);
  ok = rename(TMP, INI) == 0;
  if (ok) absent = false;
  return ok;
}
