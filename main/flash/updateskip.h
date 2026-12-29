// An update.bin that stays on the card although it is done with (a card or a file that cannot be written): it is noted
// down, so that it is not flashed again, nor complained about, at every start. Plain C++, tested on the PC (tests/).
#pragma once
#include <stdio.h>
#include <string>

#include "cardfile.h"
#include "store.h"

// What tells an update.bin from another: its size, and its first 512 bytes, which hold the version and the SHA-256 of
// the build. Empty if it cannot be read
inline std::string updateMark(std::string const & bin) {
  CardFile f(bin);
  uint8_t head[512];
  long size = f.size(), n = f.readSome(0, head, sizeof(head));
  if (size < 0 || n < 0) return "";
  char t[24];
  snprintf(t, sizeof(t), "%lu %08x", (unsigned long)size, (unsigned)crc32Update(0, head, n));
  return t;
}

inline bool updateSkipped(std::string const & bin, std::string const & note) {
  FILE * f = fopen(note.c_str(), "rb");
  if (!f) return false;
  char t[24] = "";
  size_t n = fread(t, 1, sizeof(t) - 1, f);
  fclose(f);
  return n > 0 && updateMark(bin) == t;
}

inline bool skipUpdate(std::string const & bin, std::string const & note) {
  std::string mark = updateMark(bin);
  FILE * f = mark.empty() ? nullptr : fopen(note.c_str(), "wb");
  if (!f) return false;
  bool ok = fwrite(mark.data(), 1, mark.size(), f) == mark.size();
  return fclose(f) == 0 && ok;
}
