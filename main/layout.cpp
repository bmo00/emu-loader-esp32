#include "layout.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "charset.h"
#include "config.h"

int textChars(const char * s) {
  int n = 0;
  for (; *s; ++s) n += ((unsigned char)*s & 0xC0) != 0x80;
  return n;
}

std::string keyNames(const char * text, bool membrane, PadKind pad, PadScreen screen) {
  std::string s = text;
  if (!membrane && !pad) return s;
  static const char * const MEMBRANE[][2] = {
    { "ESC", "BREAK" }, { "F1", "EDIT" }, { "TAB", "EXT" }, { nullptr, nullptr }
  };
  // with a joystick the membrane still names F1 and TAB
  static const char * const PAD_MEMBRANE[][2] = { { "F1", "EDIT" }, { "TAB", "EXT" }, { nullptr, nullptr } };
  auto replace = [&](const char * from, const char * to) {
    for (size_t at = 0; (at = s.find(from, at)) != std::string::npos;) {
      size_t end = at + strlen(from);
      bool word =
          (at == 0 || !isalnum((unsigned char)s[at - 1])) && (end >= s.size() || !isalnum((unsigned char)s[end]));
      if (word) {
        s.replace(at, strlen(from), to);
        at += strlen(to);
      } else
        at = end;
    }
  };
  auto table = [&](const char * const(*names)[2]) {
    for (; names[0][0]; ++names) replace(names[0][0], names[0][1]);
  };
  if (!pad) {
    table(MEMBRANE);
    return s;
  }
  // the key each text names, as the button that does it on this screen (pad.h): ENTER is A everywhere,
  // U is A on the screen of the WiFi mode, R (search again in a list) is START. Single letters are only
  // key names in the texts (O is not: it is a word in Portuguese)
  static const struct {
    const char * key;
    PadKey does;
  } KEYS[] = { { "ENTER", PADKEY_ENTER },  { "ENTRÉE", PADKEY_ENTER },  { "INVIO", PADKEY_ENTER },
               { "SPACE", PADKEY_ENTER },  { "ESPACIO", PADKEY_ENTER }, { "ESPAÇO", PADKEY_ENTER },
               { "SPAZIO", PADKEY_ENTER }, { "ESPACE", PADKEY_ENTER },  { "ESC", PADKEY_ESCAPE },
               { "U", PADKEY_VERSIONS },   { "N", PADKEY_NETWORKS },    { "W", PADKEY_WIFI },
               { "V", PADKEY_VIDEO },      { "F", PADKEY_FILTER },      { "R", PADKEY_OPTIONS } };
  for (auto const & k : KEYS) {
    const char * button = padButtonFor(k.does, pad, screen);
    if (button) replace(k.key, button);
  }
  if (membrane) table(PAD_MEMBRANE);
  return s;
}

const char * filterName(Lang lang, int f) {
  switch (f) {
  case FILTER_ALL: return textOf(S_F_ALL, lang);
  case FILTER_RELEASE: return textOf(S_STAGE_RELEASE, lang);
  case FILTER_RC: return "RC";
  case FILTER_PRERELEASE: return "PR";
  case FILTER_BETA: return textOf(S_STAGE_BETA, lang);
  default: return textOf(S_STAGE_ALPHA, lang);
  }
}

std::vector<KeyCell> menuKeys(Lang lang, bool membrane, PadKind pad) {
  // with a pad, the button that does each in the menu (pad.h); the help has none, Bluetooth goes there
  auto button = [&](PadKey k, const char * key) {
    const char * b = pad ? padButtonFor(k, pad, PADSCREEN_MENU) : nullptr;
    return std::string(b ? b : key);
  };
  std::vector<KeyCell> cells = { { button(PADKEY_ENTER, lang == LANG_FR ? "ENTRÉE" : "ENTER"), textOf(S_H_BOOT, lang),
                                   0, 0 },
                                 { button(PADKEY_OPTIONS, "O"), textOf(S_H_OPTIONS, lang), 0, 0 },
                                 { button(PADKEY_WIFI, "W"), "WiFi", 0, 0 } };
  if (pad)
    cells.push_back({ button(PADKEY_BLUETOOTH, "B"), "Bluetooth", 0, 0 });
  else
    cells.push_back({ membrane ? "EDIT" : "F1", textOf(S_F_HELP, lang), 0, 0 });
  return cells;
}

// The characters of the line that starts 'text' (Latin-1): whole pieces, which end after a space or, if 'inside' or
// there is no space, after '/', '.', '_' or '-'
static size_t lineOf(std::string const & text, size_t chars, bool inside) {
  if (text.size() <= chars) return text.size();
  size_t space = text.rfind(' ', chars), part = text.find_last_of("/._-", chars - 1);
  space = space == std::string::npos ? 0 : space + 1;
  part = part == std::string::npos ? 0 : part + 1;
  size_t take = inside || !space ? std::max(space, part) : space;
  return take ? take : chars;
}

std::vector<std::string> wrapText(std::string const & text, int lines, int chars) {
  std::vector<std::string> rows;
  for (int inside = 0; inside < 2; ++inside) {
    rows.clear();
    std::string rest = latin1(text);
    while (!rest.empty() && (int)rows.size() < lines) {
      size_t take = lineOf(rest, chars, inside);
      std::string row = rest.substr(0, take);
      if ((int)rows.size() == lines - 1 && take < rest.size()) {
        if (!inside) break;                       // tried again, cut anywhere it can be
        row = rest.substr(0, chars - 3) + "...";  // the last line: as much as fits
        take = rest.size();
      }
      rest = rest.substr(take);
      while (!row.empty() && row.back() == ' ') row.pop_back();
      rows.push_back(utf8(row));
    }
    if (rest.empty()) break;
  }
  return rows;
}

std::vector<KeyCell> keysOf(std::string const & text) {
  std::vector<KeyCell> cells;
  for (size_t at = 0; at < text.size();) {
    size_t end = std::min(text.find("  ", at), text.size()), cut = text.find(' ', at);
    if (cut < end)
      cells.push_back({ text.substr(at, cut - at), text.substr(cut + 1, end - cut - 1), 0, 0 });
    else
      cells.push_back({ "", text.substr(at, end - at), 0, 0 });
    at = std::min(text.find_first_not_of(' ', end), text.size());
  }
  return cells;
}

int placeKeys(std::vector<KeyCell> & cells) {
  int width = 0, count = cells.size();
  for (auto const & c : cells) width += (textChars(c.key) + textChars(c.label)) * 6 + 5;
  int gap = count > 1 ? std::max<int>(KEYS_GAP, std::min(48, (KEYS_ROOM - width) / (count - 1))) : 0;
  int x = std::max(2, (320 - width - (count - 1) * gap) / 2);
  for (auto & c : cells) {
    c.x = x;
    c.labelX = x + textChars(c.key) * 6 + 5;
    x = c.labelX + textChars(c.label) * 6 + gap;
  }
  return width;
}

std::string sizeText(uint64_t bytes) {
  char t[24];
  const uint32_t KB = 1024, MB = 1024 * KB, GB = 1024 * MB;
  if (bytes >= GB)
    snprintf(t, sizeof(t), "%u.%u GB", (unsigned)(bytes / GB), (unsigned)(bytes % GB * 10 / GB));
  else if (bytes >= 10 * MB)
    snprintf(t, sizeof(t), "%u MB", (unsigned)(bytes / MB));
  else if (bytes >= MB)
    snprintf(t, sizeof(t), "%u.%u MB", (unsigned)(bytes / MB), (unsigned)(bytes % MB * 10 / MB));
  else
    snprintf(t, sizeof(t), "%u KB", (unsigned)((bytes + KB - 1) / KB));
  return t;
}

std::string kilobytes(uint32_t size) {
  char t[16];
  if (size % 1024)
    snprintf(t, sizeof(t), "%u B", (unsigned)size);
  else
    snprintf(t, sizeof(t), "%u KB", (unsigned)(size / 1024));
  return t;
}

SpaceMark spaceMark(uint64_t freeBytes, uint64_t total, int height) {
  if (!total) return { "", 0, SpaceMark::ENOUGH };
  int rows = freeBytes < total ? (int)((freeBytes * height + total / 2) / total) : height;
  return { sizeText(freeBytes), rows < 1 ? 1 : rows,
           freeBytes < 50 * 1048576 ? SpaceMark::FULL
           : freeBytes < total / 10 ? SpaceMark::SHORT
                                    : SpaceMark::ENOUGH };
}

StepState stepsTogether(const bool has[4], bool found) {
  if (has[STEP_WORKING]) return STEP_WORKING;
  if (has[STEP_WAITING]) return has[STEP_DONE] || has[STEP_FAILED] ? STEP_WORKING : STEP_WAITING;
  return has[STEP_FAILED] && !found ? STEP_FAILED : STEP_DONE;
}
