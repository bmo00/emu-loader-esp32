// Verified copies of settings and firmware on the card.
// For a file X: X is the current copy, X.crc its size and CRC32, X.prev(.crc) the one before.
// A new copy is written to X.tmp, read back and checked before anything is replaced.
// Plain C++ and stdio only, so it is also tested on the PC (tests/).
#pragma once
#include <functional>
#include <stdint.h>
#include <string>

struct Sum {
  uint32_t size, crc;
  bool operator==(Sum const & o) const { return size == o.size && crc == o.crc; }
};

uint32_t crc32Update(uint32_t crc, const void * data, size_t len);  // start with 0
bool fileSum(std::string const & path, Sum & sum);

typedef std::function<bool(uint32_t offset, uint8_t * data, uint32_t len)> Reader;
typedef std::function<void(int percent)> Progress;

// SAVE_UNCHANGED: the current copy already holds the same data and was checked; nothing written.
// SAVE_NO_SPACE: it does not fit in the card; nothing was touched.
enum SaveResult { SAVE_OK, SAVE_UNCHANGED, SAVE_SOURCE_ERROR, SAVE_WRITE_ERROR, SAVE_VERIFY_ERROR, SAVE_NO_SPACE };
// Asks whether that many bytes more fit in the card (sdFits); nullptr: not asked
extern bool (*storeFits)(uint64_t bytes);
const uint32_t STORE_MARGIN = 65536;  // more than the file: its folder, its .crc and whole clusters
SaveResult storeSave(std::string const & path, uint32_t size, Reader const & read, bool keepPrevious,
                     Progress const & progress);

enum Found { FOUND_NONE, FOUND_CURRENT, FOUND_PREVIOUS, FOUND_DAMAGED };
// Picks the newest copy that passes the checks. expectedSize 0 accepts any size.
// Copies without a .crc (written by loader 0.0.1) are accepted if the size is right.
Found storeFind(std::string const & path, uint32_t expectedSize, std::string & chosen, Sum & sum);
