// Where to start looking for a free cluster in a FAT32 table, read in big pieces: FatFs reads it one
// sector at a time, about 1 ms each, and with 1 GB used in clusters of 4 KB that is 3 s. Plain C++,
// tested on the PC (tests/).
#pragma once
#include <stdint.h>
#include <string.h>

// read(sector, buffer): SECTORS sectors from that one of the table; the last piece may go past its end
// only if the caller allows it. first: the first cluster looked at; count: clusters + 2, as in FatFs.
// Returns the start of the first run of `run` free clusters, else the first free one seen, 0 if none.
template <int SECTORS, class Read>
uint32_t fatFindFree(uint32_t first, uint32_t count, uint32_t run, uint8_t * buffer, Read read) {
  static constexpr uint32_t ENTRIES = 128;  // of each sector
  if (count <= 2) return 0;
  if (first < 2 || first >= count) first = 2;
  uint32_t any = 0, start = 0, length = 0, loaded = 0;
  bool have = false;
  for (uint32_t looked = 0, c = first; looked < count - 2; ++looked, ++c) {
    if (c == count) {  // from the beginning: a run does not go over the end
      c = 2;
      length = 0;
    }
    uint32_t sector = c / ENTRIES;
    if (!have || sector < loaded || sector >= loaded + SECTORS) {
      if (!read(sector, buffer)) return any;
      loaded = sector;
      have = true;
    }
    uint32_t entry;
    memcpy(&entry, buffer + (c - loaded * ENTRIES) * 4, 4);
    if (entry & 0x0FFFFFFF) {
      length = 0;
      continue;
    }
    if (!any) any = c;
    if (!length++) start = c;
    if (length >= run) return start;
  }
  return any;
}
