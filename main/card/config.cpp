#include "config.h"

#include <algorithm>
#include <atomic>
#include <ctype.h>
#include <errno.h>
#include <memory>
#include <new>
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
#include "presets.h"
#include "room.h"
#include "secret.h"
#include "store.h"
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

static std::atomic<uint32_t> iniRevision{ 0 };
void iniReplaced() { ++iniRevision; }

static bool passwordKey(std::string const & key) {
  return key == "wifi_password" || key == "ap_password" || key == "ftp_password";
}

bool iniTextOk(std::string const & s) { return s.find_first_of(std::string("\r\n\0", 3)) == std::string::npos; }

bool ftpTextOk(std::string const & s) {
  for (unsigned char c : s)
    if (c < 32 || c == 127) return false;
  return s.size() <= 63;
}

bool folderTextOk(std::string const & s) {
  if (s.size() > 63) return false;
  for (size_t from = 0; from < s.size();) {
    size_t to = std::min(s.find('/', from), s.size());
    // FAT drops the spaces and the dots a name ends with
    if (to == from || to + 1 == s.size() || s[from] == '.' || s[from] == ' ' || s[to - 1] == '.' || s[to - 1] == ' ')
      return false;
    from = to + 1;
  }
  for (unsigned char c : s)
    if (c < 32 || c == 127 || strchr("\\:*?\"<>|;#", c)) return false;
  return true;
}

// Splits "key = value ; comment"; false for comments, sections and empty lines
static bool parse(std::string const & line, std::string & key, std::string & value) {
  std::string s = trim(line.substr(0, line.find_first_of(";#")));
  size_t eq = s.find('=');
  if (eq == std::string::npos) return false;
  key = trim(s.substr(0, eq));
  key = toLower(key);
  if (rawKey(key)) {
    size_t at = line.find('=');
    value = line.substr(at + 1);
    while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) value.pop_back();
    // "key = value", with a space before the '=', is how a person writes it: the ones round the value are not of it.
    // The loader writes key=value, and there every space counts, as a name or a password may start or end in one
    if (at && (line[at - 1] == ' ' || line[at - 1] == '\t')) value = trim(value);
  } else
    value = trim(s.substr(eq + 1));
  return true;
}

// The lines of loader.ini one by one, as they end: with \n, \r\n or \r alone. One longer than LONGEST comes cut, and
// its rest in pieces if it is asked for. Of a file, or of a text
class IniReader {
public:
  static constexpr size_t LONGEST = 2048;
  static constexpr uint32_t MOST = 1024 * 1024;  // a file with more is not a loader.ini
  explicit IniReader(FILE * f) : f(f) { start(); }
  explicit IniReader(std::string const & text) : p(text.data()), n(text.size()) { start(); }

  bool next(std::string & line) {
    while (cut) rest(line);
    line.clear();
    end = "";
    int c = get();
    if (c < 0) return false;
    piece(line, c);
    return true;
  }
  // More of a line that came cut
  void rest(std::string & line) {
    line.clear();
    piece(line, get());
  }

  const char * end = "";  // what ended the line; nothing at the end of the file
  bool cut = false;
  bool bom = false;      // it starts with the mark of UTF-8
  bool notText = false;  // UTF-16, bytes no text has or far too many: nothing more is read
  bool whole() const { return !notText && (!f || !ferror(f)); }

private:
  FILE * f = nullptr;
  const char * p = nullptr;
  size_t n = 0, at = 0;
  uint32_t taken = 0;
  char b[256];

  void start() {
    int first = peek();
    if (n >= 3 && memcmp(p, "\xEF\xBB\xBF", 3) == 0) {
      bom = true;
      at = 3;
    } else
      notText = (first == 0xFF && n > 1 && (uint8_t)p[1] == 0xFE) || (first == 0xFE && n > 1 && (uint8_t)p[1] == 0xFF);
  }
  int peek() {
    if (at == n && f) {
      n = fread(b, 1, sizeof(b), f);
      p = b;
      at = 0;
      taken += n;
    }
    if ((at < n && !p[at]) || taken > MOST) notText = true;
    return at < n && !notText ? (uint8_t)p[at] : -1;
  }
  int get() {
    int c = peek();
    if (c >= 0) ++at;
    return c;
  }
  void piece(std::string & line, int c) {
    for (; c >= 0; c = get()) {
      if (c == '\n' || c == '\r') {
        end = c == '\n' ? "\n" : peek() == '\n' ? "\r\n" : "\r";
        if (end[1]) get();
        break;
      }
      line += (char)c;
      if (line.size() == LONGEST) {
        cut = true;
        return;
      }
    }
    cut = false;
  }
};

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
  if (strcasecmp(v.c_str(), "vga") == 0) return V_VGA400_60;
  if (strcasecmp(v.c_str(), "crt") == 0) return V_CRT384;
  return -1;
}

// A setting that is on or off: 1/0, or a word. Anything else is ignored: it stays as it is
static bool isOn(std::string const & v, bool now) {
  static const char * const WORDS[2][3] = { { "no", "off", "false" }, { "yes", "on", "true" } };
  for (int on = 0; on < 2; ++on)
    for (const char * word : WORDS[on])
      if (strcasecmp(v.c_str(), word) == 0) return on;
  return !v.empty() && v.find_first_not_of("0123456789") == std::string::npos ? atoi(v.c_str()) != 0 : now;
}

// A number, kept between two others. What does not start with one is ignored: the setting stays as it is
static void readNumber(std::string const & v, int & to, int low, int high) {
  char * end;
  long n = strtol(v.c_str(), &end, 10);
  if (end != v.c_str()) to = n < low ? low : (n > high ? high : (int)n);
}

// A line that came cut: only the comment after its value can be what is missing
static bool parseCut(std::string const & line, std::string & key, std::string & value) {
  return line.find_first_of(";#") != std::string::npos && parse(line, key, value) && !rawKey(key);
}

// extra_emulator1 to extra_emulator32
static bool extraKey(std::string const & key) {
  return key.compare(0, 14, "extra_emulator") == 0 && key.size() >= 15 && key.size() <= 16 &&
         key.find_first_not_of("0123456789", 14) == std::string::npos && key[14] != '0' &&
         atoi(key.c_str() + 14) <= MAX_EXTRA_EMULATORS;
}

// False without memory for it, or if the card does not take it
static bool writeTemplate(std::string & text) {
  FILE * f = inflateText(INI_DEFLATED, sizeof(INI_DEFLATED), INI_SIZE, text) ? fopen(INI, "wb") : nullptr;
  if (!f) return false;
  bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
  ok = fclose(f) == 0 && ok;
  if (!ok) remove(INI);  // half of it is worse than none
  return ok;
}

void Config::load() {
  unread = notText = false;
  created = false;
  // Read before anything is decided: a card that failed for a moment looked like one without settings, and the next
  // save wrote the default ones over those of the user
  std::unique_ptr<Config> was(new (std::nothrow) Config(*this));  // out of the stack
  if (!was) {
    unread = true;
    return;
  }
  if (missing(INI) && !missing(TMP)) {
    if (rename(TMP, INI) != 0) unread = true;  // recovered from an interrupted save
  }
  bool otherWeb = false;
  const uint32_t now = iniRevision;
  if (!unread && !missing(INI)) {
    unread = true;
    for (int i = 0; i < 3 && unread && !notText; ++i) {
      if (i) {
        *this = *was;
        usleep(100000);
      }
      FILE * f = fopen(INI, "rb");
      if (!f) continue;
      IniReader in(f);
      otherWeb = read(in);
      unread = !in.whole();
      notText = in.notText;
      fclose(f);
    }
    if (unread) {
      if (notText)
        LOG("loader.ini is not a text in UTF-8: not used");
      else
        LOG("loader.ini could not be read, error %d", errno);
      bool text = notText;
      *this = *was;
      unread = true;
      notText = text;
    }
  } else if (!unread) {
    // start from the template; without memory for it the defaults are used, and the next start tries again
    std::string text;
    bool written = writeTemplate(text);
    IniReader in(text);
    otherWeb = read(in);
    created = true;
    absent = !written;
  }
  if (!boardSync) startMsgOff = false;  // without the board, some emulators find it at their start message
  if (audioIn == 26 || audioIn == 27) ps2Port2 = false;  // its circuit is on that port
  if (unread) return;
  revision = now;
  remember();
  if (otherWeb) save();
}

// Which number key a setting is of, from 0; -1: another setting
static int numberKey(std::string const & key) {
  bool is = key.size() == 5 && key.compare(0, 4, "key_") == 0 && key[4] >= '1' && key[4] < '1' + NUMBER_KEYS;
  return is ? key[4] - '1' : -1;
}

// Which number key a setting is the preset of, from 0; -1: another setting
static int presetKey(std::string const & key) {
  bool is = key.size() == 8 && key.compare(0, 7, "preset_") == 0 && key[7] >= '1' && key[7] < '1' + NUMBER_KEYS;
  return is ? key[7] - '1' : -1;
}

// Which emulator a setting is the video mode of; -1: another setting
static int videoKey(std::string const & key) {
  for (int i = 0; i < VIDEO_EMULATORS; ++i)
    if (key == VIDEO_KEY[i]) return i;
  return -1;
}

int Config::videoOf(std::string const & emulator) const {
  for (int i = 0; i < VIDEO_EMULATORS; ++i)
    if (emulator == VIDEO_EMULATOR[i]) return emulatorVideo[i];
  return -1;
}

// Which folder of the games a setting is of; -1: another setting
static int folderKey(std::string const & key) {
  for (int i = 0; i < GAME_FOLDERS; ++i)
    if (key == FOLDER_KEY[i]) return i;
  return -1;
}

// The settings of the lines. True if one of them has an address that is not the official one: the file is written again
bool Config::read(IniReader & in) {
  std::string line, key, value;
  std::vector<EmulatorInfo> extraEmulators;  // kept once, in emulators(): two dozen take 9 KB
  wifiPasswordInIni = apPasswordInIni = ftpPasswordInIni = passwordNote = passwordLine = false;
  bool otherWeb = false;
  while (in.next(line)) {
    passwordNote = passwordNote || line.find(NOTE_MARK) != std::string::npos;
    if (in.cut ? parseCut(line, key, value) : parse(line, key, value)) {
      passwordLine = passwordLine || passwordKey(key);
      if (key == "autoboot") {
        readNumber(value, autoboot, 0, 600);
      } else if (key == "video") {
        if (videoIndex(value) >= 0) {
          video = (VideoMode)videoIndex(value);
          videoAuto = false;
        } else if (strcasecmp(value.c_str(), "auto") == 0)
          videoAuto = true;
      } else if (key == "video_try") {
        videoTry = videoIndex(value);
      } else if (key == "scan_seconds") {
        readNumber(value, scanSeconds, 2, 10);
      } else if (key == "verify") {
        verify = isOn(value, verify);
      } else if (key == "joystick_sync") {
        joystickSync = isOn(value, joystickSync);
      } else if (key == "reset_button_off") {
        resetButtonOff = isOn(value, resetButtonOff);
      } else if (key == "csync") {
        compositeSync = isOn(value, compositeSync);
      } else if (key == "easter_eggs") {
        easterEggs = isOn(value, easterEggs);
      } else if (key == "menu") {
        int m = menuIndex(value);
        if (m >= 0) menu = m;
      } else if (key == "theme") {
        int t = themeIndex(value);
        if (t >= 0) theme = t;
      } else if (key == "board_sync") {
        boardSync = isOn(value, boardSync);
      } else if (key == "start_msg_off") {
        startMsgOff = isOn(value, startMsgOff);
      } else if (key == "audio_in") {
        int n = -1;
        readNumber(value, n, -1, 99);
        for (int pin : AUDIO_PINS)
          if (n == pin) audioIn = pin;
      } else if (key == "audio_on") {
        audioOn = isOn(value, audioOn);
      } else if (key == "loader_offer") {
        loaderOffer = isOn(value, loaderOffer);
      } else if (key == "wifi_start") {
        wifiStart = isOn(value, wifiStart);
      } else if (key == "bluetooth") {
        bluetooth = isOn(value, bluetooth);
      } else if (key == "bluetooth_share") {
        bluetoothShare = isOn(value, bluetoothShare);
      } else if (key == "screensaver") {
        readNumber(value, screensaver, 0, 60);
      } else if (key == "ps2_port2") {
        ps2Port2 = isOn(value, true);  // auto is on
      } else if (key == "video_sync") {
        videoSync = isOn(value, videoSync);
      } else if (key == "log") {
        log = isOn(value, log);
      } else if (key == "filter") {
        for (int i = 0; i < FILTER_COUNT; ++i)
          if (strcasecmp(value.c_str(), FILTER_KEY[i]) == 0) filter = (Filter)i;
      } else if (key == "default") {
        defaultBoot = value;
      } else if (numberKey(key) >= 0) {
        numberBoot[numberKey(key)] = value;
      } else if (presetKey(key) >= 0) {
        if (value.empty() || presetNameOk(value)) numberPreset[presetKey(key)] = value;
      } else if (videoKey(key) >= 0) {
        // empty, or a mode that is not one: as the menu
        emulatorVideo[videoKey(key)] = videoIndex(value);
      } else if (folderKey(key) >= 0) {
        if (folderTextOk(value)) gameFolder[folderKey(key)] = value;
      } else if (key == "center_x") {
        readNumber(value, centerX, -16, 16);
      } else if (key == "center_y") {
        readNumber(value, centerY, -16, 16);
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
      } else if (extraKey(key) && !value.empty() && extraEmulators.size() < MAX_EXTRA_EMULATORS) {
        EmulatorInfo e;
        // no room for one: the rest are left out, a `new` that fails restarts the board
        if (parseExtraEmulator(value, e)) addWithRoom(extraEmulators, std::move(e), 4096, value.size());
      } else if (key == "update_channel") {
        updatePrereleases = strcasecmp(value.c_str(), "prerelease") == 0;
      } else if (key == "update_check") {
        updateCheck = isOn(value, updateCheck);
      } else if (key == "db_update") {
        dbUpdate = isOn(value, dbUpdate);
      } else if (key == "serial_control") {
        serialControl = isOn(value, serialControl);
      } else if (key == "ftp") {
        ftp = isOn(value, ftp);
      } else if (key == "ftp_user") {
        if (ftpTextOk(value)) ftpUser = value;
      } else if (key == "ftp_password") {
        ftpPassword = ftpTextOk(value) ? value : "";
        ftpPasswordInIni = !ftpPassword.empty();
      } else if (key == "keyboard") {
        keyboard = toLower(value);
      } else if (key == "sd_khz") {
        readNumber(value, sdKHz, 400, 40000);
      } else if (key == "language") {
        created = created || value.empty();  // to be chosen, as in a first start: reset()
        for (int i = 0; i < LANG_COUNT; ++i)
          if (strcasecmp(value.c_str(), LANG_CODE[i]) == 0) lang = (Lang)i;
      }
    }
  }
  if (in.whole()) setExtraEmulators(std::move(extraEmulators));
  return otherWeb;
}

// The text of the first start in loader.tmp, with the extra emulators of loader.ini and the language to be chosen
static bool writeReset() {
  std::string text, line, key, value;
  if (!inflateText(INI_DEFLATED, sizeof(INI_DEFLATED), INI_SIZE, text)) return false;
  FILE * f = fopen(TMP, "wb");
  if (!f) return false;
  bool ok = true, extras = false;
  auto put = [&](std::string const & s) { ok = ok && fwrite(s.data(), 1, s.size(), f) == s.size(); };
  auto copyExtras = [&]() {
    FILE * in = fopen(INI, "rb");
    if (!in) {
      ok = ok && missing(INI);
      return;
    }
    IniReader lines(in);
    while (ok && lines.next(line)) {
      if (!(lines.cut ? parseCut(line, key, value) : parse(line, key, value)) || !extraKey(key) || value.empty())
        continue;
      extras = true;
      put(line);
      while (ok && lines.cut) {
        lines.rest(line);
        put(line);
      }
      put("\n");
    }
    ok = ok && (lines.whole() || lines.notText);  // what is not a text has none to keep
    fclose(in);
  };
  IniReader builtIn(text);
  while (ok && builtIn.next(line)) {
    bool setting = parse(line, key, value);
    if (setting && extraKey(key)) {
      std::string empty = line;
      copyExtras();
      if (!extras) put(empty + "\n");
    } else
      put((setting && key == "language" ? "language=" : line) + "\n");
  }
  ok = fclose(f) == 0 && ok;
  if (!ok) remove(TMP);
  return ok;
}

bool Config::reset() {
  if (readOnly() || !writeReset()) return false;
  if (remove(INI) != 0 && !missing(INI)) {
    remove(TMP);
    return false;
  }
  iniReplaced();
  if (rename(TMP, INI) != 0) LOG("reset: loader.ini is taken from loader.tmp at the next start");
  for (const char * key : { SECRET_WIFI, SECRET_AP, SECRET_FTP })
    if (!secretWrite(key, "")) LOG("reset: a password could not be erased from the flash");
  LOG("the options were reset: the next start is as the first one");
  return true;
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
  remember("wifi_password");
  remember("ap_password");
  readFtpPassword();
}

void Config::readFtpPassword() {
  if (!ftpPasswordInIni) ftpPassword = secretRead(SECRET_FTP);
  remember("ftp_password");
}

static const char * const KEY[] = { "autoboot",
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
                                    "serial_control",
                                    "ftp",
                                    "ftp_user",
                                    "ftp_password",
                                    WEB_KEY[0],
                                    WEB_KEY[1],
                                    WEB_KEY[2],
                                    "key_1",
                                    "key_2",
                                    "key_3",
                                    "key_4",
                                    "key_5",
                                    "key_6",
                                    "key_7",
                                    "key_8",
                                    "key_9",
                                    FOLDER_KEY[0],
                                    FOLDER_KEY[1],
                                    FOLDER_KEY[2],
                                    FOLDER_KEY[3],
                                    VIDEO_KEY[0],
                                    VIDEO_KEY[1],
                                    VIDEO_KEY[2],
                                    "preset_1",
                                    "preset_2",
                                    "preset_3",
                                    "preset_4",
                                    "preset_5",
                                    "preset_6",
                                    "preset_7",
                                    "preset_8",
                                    "preset_9" };

static const char * ownVideo(Config const & c, int emulator) {
  int mode = c.emulatorVideo[emulator];
  return mode >= 0 && mode < VIDEO_COUNT ? VIDEO_INFO[mode].key : "";
}

// What save() writes for each key; nullptr: nothing
struct Config::Values {
  char number[12], scan[12], cx[12], cy[12], saver[12], audio[12];
  const char * value[KEYS];

  explicit Values(Config const & c) {
    snprintf(audio, sizeof(audio), "%d", c.audioIn);
    snprintf(saver, sizeof(saver), "%d", c.screensaver);
    snprintf(number, sizeof(number), "%d", c.autoboot);
    snprintf(scan, sizeof(scan), "%d", c.scanSeconds);
    snprintf(cx, sizeof(cx), "%d", c.centerX);
    snprintf(cy, sizeof(cy), "%d", c.centerY);
    const char * all[KEYS] = { number,
                               c.videoAuto ? "auto" : VIDEO_INFO[c.video].key,
                               c.videoTry >= 0 ? VIDEO_INFO[c.videoTry].key : nullptr,
                               LANG_CODE[c.lang],
                               c.log ? "1" : "0",
                               FILTER_KEY[c.filter],
                               c.videoSync ? "1" : "0",
                               c.verify ? "1" : "0",
                               c.wifiSsid.c_str(),
                               c.wifiPasswordInIni ? c.wifiPassword.c_str() : nullptr,
                               c.wifiAccessPoint ? "ap" : "station",
                               c.apPasswordInIni ? c.apPassword.c_str() : nullptr,
                               c.keyboard.c_str(),
                               scan,
                               cx,
                               cy,
                               c.updatePrereleases ? "prerelease" : "release",
                               c.joystickSync ? "1" : "0",
                               saver,
                               c.wifiStart ? "1" : "0",
                               c.bluetooth ? "1" : "0",
                               c.bluetoothShare ? "1" : "0",
                               c.resetButtonOff ? "1" : "0",
                               c.easterEggs ? "1" : nullptr,
                               c.compositeSync ? "1" : "0",
                               THEME_KEYS[c.theme],
                               MENU_KEYS[c.menu],
                               c.boardSync ? "1" : "0",
                               c.startMsgOff ? "1" : "0",
                               audio,
                               c.audioOn ? "1" : "0",
                               c.loaderOffer ? "1" : "0",
                               c.updateCheck ? "1" : "0",
                               c.dbUpdate ? "1" : "0",
                               c.serialControl ? "1" : "0",
                               c.ftp ? "1" : "0",
                               c.ftpUser.c_str(),
                               c.ftpPasswordInIni ? c.ftpPassword.c_str() : nullptr,
                               c.emulatorWeb[0].c_str(),
                               c.emulatorWeb[1].c_str(),
                               c.emulatorWeb[2].c_str(),
                               c.numberBoot[0].c_str(),
                               c.numberBoot[1].c_str(),
                               c.numberBoot[2].c_str(),
                               c.numberBoot[3].c_str(),
                               c.numberBoot[4].c_str(),
                               c.numberBoot[5].c_str(),
                               c.numberBoot[6].c_str(),
                               c.numberBoot[7].c_str(),
                               c.numberBoot[8].c_str(),
                               c.gameFolder[0].c_str(),
                               c.gameFolder[1].c_str(),
                               c.gameFolder[2].c_str(),
                               c.gameFolder[3].c_str(),
                               ownVideo(c, 0),
                               ownVideo(c, 1),
                               ownVideo(c, 2),
                               c.numberPreset[0].c_str(),
                               c.numberPreset[1].c_str(),
                               c.numberPreset[2].c_str(),
                               c.numberPreset[3].c_str(),
                               c.numberPreset[4].c_str(),
                               c.numberPreset[5].c_str(),
                               c.numberPreset[6].c_str(),
                               c.numberPreset[7].c_str(),
                               c.numberPreset[8].c_str() };
    memcpy(value, all, sizeof(value));
  }
};

static_assert(sizeof(KEY) / sizeof(KEY[0]) == 38 + WEB_COUNT + 2 * NUMBER_KEYS + GAME_FOLDERS + VIDEO_EMULATORS,
              "the keys");

static int keyOf(const char * key) {
  int i = 0;
  while (strcmp(KEY[i], key) != 0) ++i;
  return i;
}

static uint32_t sum(std::string const & s) { return crc32Update(s.size(), s.data(), s.size()); }

// What a setting is, to know if it changes. Passwords as they are, wherever they are kept
void Config::sums(uint32_t (&out)[KEYS]) const {
  Values v(*this);
  for (int i = 0; i < KEYS; ++i) out[i] = v.value[i] ? sum(v.value[i]) : 0;
  out[keyOf("wifi_password")] = sum(wifiPassword + (wifiPasswordInIni ? "+" : "-") + wifiSsid);
  out[keyOf("ap_password")] = sum(apPassword + (apPasswordInIni ? "+" : "-"));
  out[keyOf("ftp_password")] = sum(ftpPassword + (ftpPasswordInIni ? "+" : "-"));
}

void Config::remember(const char * key) const {
  uint32_t now[KEYS];
  sums(now);
  for (int i = 0; i < KEYS; ++i)
    if (!key || strcmp(KEY[i], key) == 0) known[i] = now[i];
}

bool Config::readOnly() { return access(INI, F_OK) == 0 && access(INI, W_OK) != 0; }

bool Config::save() const {
  Values v(*this);
  const char ** values = v.value;
  bool done[KEYS] = {}, ours[KEYS];
  if (unread || (absent && !missing(INI)) || readOnly()) return false;
  const bool replaced = revision != iniRevision;
  uint32_t now[KEYS];
  sums(now);
  for (int i = 0; i < KEYS; ++i) ours[i] = !replaced || now[i] != known[i];
  // a line end inside a value would write another setting: the line of the file stays, and it is not saved
  bool all = iniTextOk(wifiSsid) && iniTextOk(wifiPassword) && iniTextOk(apPassword);
  for (int i = 0; i < KEYS; ++i)
    if (values[i] && !iniTextOk(values[i])) ours[i] = all = false;
  if (replaced && missing(INI)) {  // deleted: as in a first start
    std::string text;
    writeTemplate(text);
  }
  // line by line from loader.ini to loader.tmp: a copy of the whole file (13 KB, and more while it
  // grows) did not fit next to Bluetooth on a board without PSRAM, and the loader stopped there
  FILE * f = fopen(TMP, "wb");
  if (!f) return false;
  FILE * in = fopen(INI, "rb");
  bool ok = in || missing(INI);
  std::string line, key, value;
  auto put = [&](std::string const & text) { ok = ok && fwrite(text.data(), 1, text.size(), f) == text.size(); };
  if (in) {
    IniReader lines(in);
    if (lines.bom) put("\xEF\xBB\xBF");
    while (ok && lines.next(line)) {
      int found = -1;
      if (!lines.cut && parse(line, key, value))
        for (int i = 0; i < KEYS; ++i)
          if (key == KEY[i]) found = i;
      if (found < 0 || !ours[found]) {
        if (found >= 0) done[found] = true;
        put(line);
        while (ok && lines.cut) {  // a long one goes as it is, in pieces
          lines.rest(line);
          put(line);
        }
        put(*lines.end ? lines.end : "\n");
      } else if (!done[found]) {
        done[found] = true;
        if (values[found])
          put(std::string(KEY[found]) + "=" + values[found] + "\n");
        else if (passwordKey(key))
          put((passwordNote ? "" : NOTE) + (";" + key) + "=\n");
      }
    }
    ok = ok && lines.whole();  // a loader.ini in UTF-16 may have been put there since it was read: left as it is
    fclose(in);
  }
  for (int i = 0; i < KEYS; ++i)
    // a number, its preset, a folder or the video mode of an emulator with nothing only has a line if it was there
    if (!done[i] && ours[i] && values[i] &&
        (*values[i] ||
         (numberKey(KEY[i]) < 0 && presetKey(KEY[i]) < 0 && folderKey(KEY[i]) < 0 && videoKey(KEY[i]) < 0)))
      put(std::string(KEY[i]) + "=" + values[i] + "\n");
  ok = (fclose(f) == 0) && ok;
  if (!ok) {
    remove(TMP);
    return false;
  }
  if (remove(INI) != 0 && !missing(INI)) {  // it stays as it was
    remove(TMP);
    return false;
  }
  ok = rename(TMP, INI) == 0;
  if (!ok) return false;
  absent = false;
  for (int i = 0; i < KEYS; ++i)
    if (ours[i]) known[i] = now[i];
  return all;
}
