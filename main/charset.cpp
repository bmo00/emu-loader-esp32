#include "charset.h"

#include <algorithm>
#include <stdint.h>
#include <string.h>

// U+0100 to U+017F, without their marks
static const char EXTENDED[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
                               "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
static_assert(sizeof(EXTENDED) == 129, "a letter for each code");

struct Sign {
  uint16_t code;
  char shown;
};
static const Sign SIGNS[] = { { 0x2018, '\'' }, { 0x2019, '\'' },   { 0x201A, ',' }, { 0x201C, '"' },  { 0x201D, '"' },
                              { 0x201E, '"' },  { 0x2022, '\xB7' }, { 0x2026, '.' }, { 0x2032, '\'' }, { 0x2033, '"' },
                              { 0x2039, '<' },  { 0x203A, '>' },    { 0x20AC, 'E' }, { 0x2212, '-' } };

// The Russian alphabet, U+0410 to U+042F and the same small from U+0430, in Latin letters
static const char * const CYRILLIC[32] = { "A",  "B",  "V",  "G",    "D", "E", "Zh", "Z", "I",  "Y", "K",
                                           "L",  "M",  "N",  "O",    "P", "R", "S",  "T", "U",  "F", "Kh",
                                           "Ts", "Ch", "Sh", "Shch", "",  "Y", "",   "E", "Yu", "Ya" };
struct Letter {
  uint16_t code;
  const char * shown;
};
static const Letter LETTERS[] = { { 0x401, "Yo" }, { 0x451, "yo" }, { 0x404, "Ye" }, { 0x454, "ye" }, { 0x406, "I" },
                                  { 0x456, "i" },  { 0x407, "Yi" }, { 0x457, "yi" }, { 0x490, "G" },  { 0x491, "g" } };

// Letters with an accent apart: the accent, the letters that take it and what they become
struct Accent {
  uint16_t code;
  const char *letters, *joined;
};
static const Accent ACCENTS[] = {
  { 0x300, "AEIOUaeiou", "\xC0\xC8\xCC\xD2\xD9\xE0\xE8\xEC\xF2\xF9" },
  { 0x301, "AEIOUYaeiouy", "\xC1\xC9\xCD\xD3\xDA\xDD\xE1\xE9\xED\xF3\xFA\xFD" },
  { 0x302, "AEIOUaeiou", "\xC2\xCA\xCE\xD4\xDB\xE2\xEA\xEE\xF4\xFB" },
  { 0x303, "ANOano", "\xC3\xD1\xD5\xE3\xF1\xF5" },
  { 0x308, "AEIOUaeiouy", "\xC4\xCB\xCF\xD6\xDC\xE4\xEB\xEF\xF6\xFC\xFF" },
  { 0x30A, "Aa", "\xC5\xE5" },
  { 0x327, "Cc", "\xC7\xE7" },
};

// The letter at `at`, which moves past it; -1 if the bytes there are not UTF-8 (one byte is skipped)
static int32_t next(std::string const & s, size_t & at) {
  uint8_t c = s[at++];
  if (c < 0x80) return c;
  int more = c >= 0xC2 && c < 0xE0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0;
  if (!more || at + more > s.size()) return -1;
  int32_t code = c & (0x3F >> more);
  for (int i = 0; i < more; ++i) {
    uint8_t b = s[at + i];
    if ((b & 0xC0) != 0x80) return -1;
    code = code << 6 | (b & 0x3F);
  }
  at += more;
  return code;
}

std::string latin1(std::string const & s) {
  std::string out;
  for (size_t i = 0; i < s.size();) {
    int32_t c = next(s, i);
    char shown = '?';
    if (c >= 0x300 && c < 0x370) {  // an accent apart: on the letter before it, or left out
      for (auto const & a : ACCENTS) {
        const char * p = a.code == c && !out.empty() && out.back() ? strchr(a.letters, out.back()) : nullptr;
        if (p) out.back() = a.joined[p - a.letters];
      }
      continue;
    }
    if (c >= 0x400 && c < 0x500) {
      const char * letters = c >= 0x410 && c < 0x450 ? CYRILLIC[(c - 0x410) & 31] : "?";
      for (auto const & l : LETTERS)
        if (l.code == c) letters = l.shown;
      size_t at = out.size();
      out += letters;
      if (c >= 0x430 && c < 0x450 && at < out.size()) out[at] |= 0x20;
      continue;
    }
    if (c >= 0 && c < 0x100)
      shown = (char)c;
    else if (c >= 0x100 && c < 0x180)
      shown = EXTENDED[c - 0x100];
    else if (c >= 0x2010 && c <= 0x2015)
      shown = '-';
    else
      for (auto const & g : SIGNS)
        if (g.code == c) shown = g.shown;
    out += shown;
  }
  return out;
}

static void append(std::string & out, uint16_t c) {
  if (c < 0x80)
    out += (char)c;
  else if (c < 0x800) {
    out += (char)(0xC0 | c >> 6);
    out += (char)(0x80 | (c & 0x3F));
  } else {
    out += (char)(0xE0 | c >> 12);
    out += (char)(0x80 | (c >> 6 & 0x3F));
    out += (char)(0x80 | (c & 0x3F));
  }
}

std::string utf8(std::string const & s) {
  std::string out;
  for (unsigned char c : s) append(out, c);
  return out;
}

std::string shorten(std::string const & s, size_t room) {
  if (s.size() <= room || !room) return s.substr(0, room);
  size_t tail = (room - 1) / 2;
  return s.substr(0, room - 1 - tail) + "~" + s.substr(s.size() - tail);
}

std::string utf8Cut(std::string const & s, size_t bytes) {
  if (s.size() <= bytes) return s;
  while (bytes && ((unsigned char)s[bytes] & 0xC0) == 0x80) --bytes;
  return s.substr(0, bytes);
}

std::string fatName(std::string const & s) {
  std::string out = s;
  bool empty = true;
  for (size_t at = 0; at < s.size();) {
    size_t from = at;
    int32_t c = next(s, at);
    // as FatFs reads them: not the halves of a pair of UTF-16, nor a sign written longer than it is
    bool good = c >= ' ' && c != 0x7F && !(c >= 0xD800 && c < 0xE000) && c < 0x110000 &&
                (c >= 0x80 || at == from + 1) && (c >= 0x80 || !strchr("\\/:*?\"<>|", c));
    if (!good) std::fill(out.begin() + from, out.begin() + at, '_');
    empty = empty && (c == '.' || c == ' ');
  }
  return empty ? out + "_" : out;
}

std::string zipName(std::string const & raw, bool marked) {
  static const uint16_t CP437[128] = {
    // 0x80 to 0xFF
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE,
    0x00EC, 0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6,
    0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA,
    0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB, 0x2591, 0x2592, 0x2593, 0x2502,
    0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510, 0x2514,
    0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550,
    0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C,
    0x2588, 0x2584, 0x258C, 0x2590, 0x2580, 0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229, 0x2261, 0x00B1, 0x2265, 0x2264, 0x2320,
    0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
  };
  bool good = true, plain = true;
  for (size_t i = 0; i < raw.size();) {
    int32_t c = next(raw, i);
    good = good && c >= 0;
    plain = plain && c >= 0 && c < 0x80;
  }
  if (plain || marked || good) return raw;
  std::string out;
  for (unsigned char c : raw) append(out, c < 0x80 ? c : CP437[c - 0x80]);
  return out;
}
