// The partition table of a board with more than 4 MB of flash: several emulators flashed at once.
// The one of 4 MB (partitions.csv) is never changed. Plain C++, tested on the PC (tests/).
#pragma once
#include <functional>
#include <stdint.h>
#include <vector>

struct TablePart {
  uint8_t type, subtype;
  uint32_t offset, size;
  char name[16];
};

static constexpr uint32_t TABLE_SIZE = 0xC00;
using Md5 = std::function<void(const uint8_t * data, uint32_t len, uint8_t out[16])>;

// Empty when there is no table for that size (4 MB, or a size not known)
std::vector<TablePart> slotTable(uint32_t flashSize);
// The table as it goes in the flash, TABLE_SIZE bytes, with its checksum
std::vector<uint8_t> tableImage(std::vector<TablePart> const & parts, Md5 const & md5);
