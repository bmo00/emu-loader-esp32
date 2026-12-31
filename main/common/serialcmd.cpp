#include "serialcmd.h"

#include <ctype.h>
#include <string.h>

bool SerialLines::feed(uint8_t c, std::string & line) {
  static const char START[] = SERIAL_MARK " ";
  if (c == '\n' || c == '\r') {
    bool whole = !bad && !text.empty();
    if (whole) line.swap(text);
    text.clear();
    bad = false;
    return whole;
  }
  if (bad) return false;
  // UTF-8 goes through: the name of a preset or of a file may have it
  bool start = text.size() < sizeof(START) - 1;
  if (c < ' ' || c == 0x7F || text.size() >= SERIAL_LINE_MAX || (start && c != (uint8_t)START[text.size()])) {
    bad = true;
    text.clear();
    return false;
  }
  text += (char)c;
  return false;
}

void SerialLines::quiet() {
  if (bad) bad = false;
}

// Commands whose last argument is text with spaces: how many arguments come before it
static int textAfter(std::string const & name) {
  if (name == "boot") return 1;  // an id, then the name of a preset
  if (name == "get" || name == "ls") return 0;
  return -1;
}

bool serialParse(std::string const & line, std::string & name, std::vector<std::string> & args) {
  static const size_t MARK = strlen(SERIAL_MARK);
  name.clear();
  args.clear();
  if (line.compare(0, MARK, SERIAL_MARK) != 0 || line.size() <= MARK || line[MARK] != ' ') return false;
  size_t at = MARK;
  auto word = [&](bool rest) {
    while (at < line.size() && line[at] == ' ') ++at;
    size_t end = rest ? line.size() : line.find(' ', at);
    if (end == std::string::npos) end = line.size();
    std::string w = line.substr(at, end - at);
    while (!w.empty() && w.back() == ' ') w.pop_back();
    at = end;
    return w;
  };
  name = word(false);
  for (char & c : name) c = (char)tolower((unsigned char)c);
  if (name.empty()) return false;
  int text = textAfter(name);
  for (;;) {
    std::string w = word(text >= 0 && (int)args.size() == text);
    if (w.empty()) break;
    args.push_back(w);
  }
  return true;
}

int serialKey(std::string const & name) {
  if (name.size() == 1) return isalnum((unsigned char)name[0]) ? (unsigned char)name[0] : 0;
  static const char * const NAMES[] = { "up",  "down",      "left", "right", "enter",  "esc",      "space", "tab",
                                        "del", "backspace", "home", "end",   "pageup", "pagedown", "print" };
  std::string low = name;
  for (char & c : low) c = (char)tolower((unsigned char)c);
  for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); ++i)
    if (low == NAMES[i]) return SK_UP + (int)i;
  if (low.size() >= 2 && low.size() <= 3 && low[0] == 'f') {
    int n = 0;
    for (size_t i = 1; i < low.size(); ++i) {
      if (!isdigit((unsigned char)low[i])) return 0;
      n = n * 10 + (low[i] - '0');
    }
    if (n >= 1 && n <= 12 && low[1] != '0') return SK_F1 + n - 1;
  }
  return 0;
}

bool serialPathOk(std::string const & path) {
  if (path.empty() || path.size() > 180 || path[0] == '/' || path.find('\\') != std::string::npos) return false;
  for (size_t at = 0; at <= path.size();) {
    size_t end = path.find('/', at);
    if (end == std::string::npos) end = path.size();
    std::string part = path.substr(at, end - at);
    if (part.empty() || part == "." || part == "..") return false;
    at = end + 1;
  }
  std::string low = path;
  for (char & c : low) c = (char)tolower((unsigned char)c);
  return low != "loader.ini";
}

bool serialSecret(std::string const & line) {
  size_t at = line.find_first_not_of(" \t");
  if (at == std::string::npos) return false;
  for (const char * key : { "wifi_password", "ap_password", "ftp_password" }) {
    size_t n = strlen(key);
    if (strncasecmp(line.c_str() + at, key, n) != 0) continue;
    size_t after = line.find_first_not_of(" \t", at + n);
    if (after != std::string::npos && line[after] == '=') return true;
  }
  return false;
}

std::string serialBase64(const uint8_t * data, size_t size) {
  static const char ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((size + 2) / 3 * 4);
  for (size_t i = 0; i < size; i += 3) {
    uint32_t v = data[i] << 16 | (i + 1 < size ? data[i + 1] << 8 : 0) | (i + 2 < size ? data[i + 2] : 0);
    out += ABC[v >> 18];
    out += ABC[v >> 12 & 63];
    out += i + 1 < size ? ABC[v >> 6 & 63] : '=';
    out += i + 2 < size ? ABC[v & 63] : '=';
  }
  return out;
}
