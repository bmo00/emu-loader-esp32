#include "logos.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "catalog.h"
#include "room.h"

bool checkLogo(const uint8_t * data, size_t size, int & w, int & h) {
  if (!data || size < 10 || size > LOGO_MAX_SIZE || memcmp(data, "IMG2", 4) != 0 || size % 2) return false;
  w = data[4] | data[5] << 8;
  h = data[6] | data[7] << 8;
  if (w < 1 || h < 1 || w > LOGO_MAX_W || h > LOGO_MAX_H) return false;
  long pixels = 0;
  for (size_t i = 8; i < size; i += 2) {
    if (!data[i]) return false;
    pixels += data[i];
  }
  return pixels == (long)w * h;
}

std::string logoPath(std::string const & key) {
  if (key.empty() || key.size() > 32) return "";
  for (char c : key)
    if (!isalnum((unsigned char)c) && c != '-' && c != '_') return "";
  return std::string(LOGOS_DIR "/") + key + ".img";
}

static constexpr size_t LOGO_LEFT = 4096;  // what a logo leaves free

std::string readLogo(std::string const & key, bool * noRoom) {
  if (noRoom) *noRoom = false;
  std::string path = logoPath(key), data;
  FILE * f = path.empty() ? nullptr : fopen(path.c_str(), "rb");
  if (!f) return data;
  char b[256];
  // This big it is taken from the PSRAM; smaller ones go to the internal memory, which Bluetooth and the
  // copies to the card need. Without PSRAM, just what the file has
  struct stat st;
  bool small = hostBoard.psramKB <= 0 && stat(path.c_str(), &st) == 0 && st.st_size <= (long)LOGO_MAX_SIZE;
  size_t whole = small ? st.st_size : LOGO_MAX_SIZE + sizeof(b);
  if (!roomFor(whole, LOGO_LEFT)) {
    if (noRoom) *noRoom = true;
    fclose(f);
    return data;
  }
  data.reserve(whole);
  size_t n;
  while ((n = fread(b, 1, sizeof(b), f)) > 0 && data.size() <= LOGO_MAX_SIZE) data.append(b, n);
  fclose(f);
  int w, h;
  if (!checkLogo((const uint8_t *)data.data(), data.size(), w, h)) return "";
  return data;
}
