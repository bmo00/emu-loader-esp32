#include "presets.h"

#include <stdio.h>
#include <string.h>

#include "versions.h"

std::string presetsPath(std::string const & emulator) {
  if (emulator.empty() || emulator.size() > 64 || emulator[0] == '.' ||
      emulator.find_first_of("/\\:*?\"<>|\r\n\t") != std::string::npos)
    return "";
  return std::string(PRESETS_DIR "/") + emulator + ".txt";
}

bool presetNameOk(std::string const & name) {
  if (name.empty() || name.size() > PRESET_NAME_MAX || name.front() == ' ' || name.back() == ' ') return false;
  for (unsigned char c : name)
    if (c < ' ' || c == '[' || c == ']' || c == '=' || c == ';' || c == 0x7F) return false;
  return true;
}

bool presetsParse(const char * text, size_t size, std::vector<Preset> & out) {
  bool ok = true;
  const char *end = text + size, *body = nullptr;
  auto close = [&](const char * to) {
    if (!body) return;
    Preset & p = out.back();
    std::string why;
    // the line end of its last line is not part of it
    while (to > body && (to[-1] == '\n' || to[-1] == '\r')) --to;
    p.bad = !nvsEditsParse(body, to - body, p.edits, why) || p.edits.empty();
    if (p.bad) {
      p.edits.clear();
      ok = false;
    }
  };
  for (const char * next; text < end; text = next) {
    next = (const char *)memchr(text, '\n', end - text);
    next = next ? next + 1 : end;
    if (*text != '[') {
      // only empty lines may come before the first head
      for (const char * c = text; !body && c < next; ++c)
        if (*c != '\r' && *c != '\n') ok = false;
      continue;
    }
    close(text);
    std::string head(text, next);
    while (!head.empty() && (head.back() == '\n' || head.back() == '\r')) head.pop_back();
    size_t bracket = head.find(']');
    Preset p;
    p.bad = false;
    if (bracket != std::string::npos && bracket + 2 <= head.size() && head[bracket + 1] == ' ') {
      p.line = head.substr(1, bracket - 1);
      p.name = head.substr(bracket + 2);
    }
    if (releaseLine(p.line) != p.line || p.line.empty() || !presetNameOk(p.name)) {
      ok = false;
      body = nullptr;  // what follows it is of no preset
      continue;
    }
    for (auto const & other : out)
      if (other.line == p.line && other.name == p.name) ok = false;
    out.push_back(p);
    body = next;
  }
  close(end);
  return ok;
}

std::vector<Preset> presetsRead(std::string const & emulator) {
  std::vector<Preset> out;
  std::string path = presetsPath(emulator);
  FILE * f = path.empty() ? nullptr : fopen(path.c_str(), "rb");
  if (!f) return out;
  std::string text(PRESETS_MAX + 1, '\0');
  size_t n = fread(&text[0], 1, text.size(), f);
  fclose(f);
  if (n <= PRESETS_MAX) presetsParse(text.data(), n, out);
  return out;
}

std::vector<Preset> presetsFor(std::string const & emulator, std::string const & version, int * bad) {
  std::vector<Preset> all = presetsRead(emulator), out;
  std::string line = releaseLine(version);
  if (bad) *bad = 0;
  for (auto & p : all) {
    if (line.empty() || p.line != line) continue;
    if (p.bad) {
      if (bad) ++*bad;
      continue;
    }
    out.push_back(std::move(p));
  }
  return out;
}
