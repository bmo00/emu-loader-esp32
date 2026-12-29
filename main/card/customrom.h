// Custom ROMs of ESPectrum. Its image keeps a place for each one: a mark of 8 letters and, after it, the
// bytes of the ROM (0xFF, none). ESPectrum fills them by copying itself to its second app partition,
// which does not exist here, so the loader puts the ROMs in as it flashes the image (RomPatch). The
// image on the card does not change. In ESPectrum, the ROM is then the one it calls Custom.
//
// The ROMs chosen, one per place, are copies of the loader in LOADER_DIR/roms/espectrum/<place>/, with
// the name of the original. Plain C++, tested on the PC (tests/).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "files.h"
#include "sha256.h"
#include "store.h"

enum RomSlot { ROM_48K, ROM_128K, ROM_TK, ROM_SLOTS };
struct RomSlotInfo {
  const char * key;    // its folder, and its name on the web page
  const char * title;  // on the screens
  const char * mark;   // the 8 letters before it in the image
  uint32_t size;       // of the place
  bool whole;          // the ROM has to fill it, or half of it: the loader then adds the other half
};
extern const RomSlotInfo ROM_SLOT[ROM_SLOTS];

bool hasCustomRoms(std::string const & emulator);  // by its folder: only ESPectrum
bool romSizeFits(RomSlot slot, uint32_t size);     // a file that can be chosen for it
bool romComplete(RomSlot slot, uint32_t size);     // the copy the loader keeps
int romSlotByKey(std::string const & key);         // -1: none

struct CustomRom {
  std::string name;  // empty: none chosen
  uint32_t size = 0, crc = 0;
  bool joined = false;  // its second half is the 48 BASIC the loader added
};
enum RomResult { ROM_OK, ROM_FAILED, ROM_NO_BASIC };  // not read or written; no 48 BASIC on the card
std::string romPath(RomSlot slot, std::string const & name);
// The ROM chosen for a place, without reading it (crc 0)
CustomRom romChosen(RomSlot slot);
// Copies a file of the card as the ROM of a place, instead of the one there, which stays unless the result
// is ROM_OK. A 128K ROM of 16 KB (its menu and editor) is completed with the 48 BASIC of the Spectrum 128K,
// as ESPectrum does. The loader does not carry that ROM: it takes it from an image of ESPectrum on the card
RomResult romChoose(RomSlot slot, std::string const & file);
// The same with the file already in romIncoming (the web page sends it there), under a name
RomResult romPlace(RomSlot slot, std::string const & name);
std::string romIncoming(RomSlot slot);  // creates the folders
bool romRemove(RomSlot slot);

// Looks for the 48 BASIC of the Spectrum 128K (its ROM 1) in an image of ESPectrum, read once, forwards. It is
// there as it is up to 1.4.15. In 1.5 it is deflated, and is that of the +2, which only differs in two texts:
// they are put back. packed: how the deflated one starts. rom: BASIC48_SIZE bytes, only good if true
constexpr uint32_t BASIC48_SIZE = 0x4000, BASIC48_CRC = 0xb96a36be;
constexpr uint64_t BASIC48_PACKED = 0xbdbb7b401357da30;
bool findBasic48(Reader const & image, uint32_t size, uint8_t * rom, uint64_t packed = BASIC48_PACKED);

// The ROMs an image is flashed with
struct CustomRoms {
  static constexpr uint32_t NONE = 0xFFFFFFFF;  // as the flash reads where nothing was noted down
  CustomRom rom[ROM_SLOTS];
  uint32_t id = NONE;    // tells one selection from another, by their contents
  bool damaged = false;  // one of them cannot be used: left out
  bool any() const { return id != NONE; }
};
CustomRoms loadCustomRoms();  // reads them whole

// What the explorer of the menu shows of a folder: its folders and its .rom files, in that order and by
// name; up to ROM_ENTRIES_MAX of them (the board may have little memory). False if it cannot be read
constexpr size_t ROM_ENTRIES_MAX = 200;
bool romEntries(std::string const & folder, std::vector<SdEntry> & out);
// The folder it opens in: that of the last ROM chosen, if it is still there
std::string romFolder();
void rememberRomFolder(std::string const & folder);

// An app image (from its header to its SHA-256) as it has to be flashed: read once, forwards, with the
// ROMs in their places, and the checksum and the SHA-256 made again. The SHA-256 the image had is
// checked too: that of a damaged image comes out wrong, as it was, so the check after flashing fails.
class RomPatch {
public:
  RomPatch(Reader const & source, uint32_t length) : source(source), length(length) {}
  void set(RomSlot slot, uint32_t size, Reader const & rom);
  bool read(uint32_t offset, uint8_t * data, uint32_t n);
  bool placed(RomSlot slot) const { return slots[slot].placed; }
  // A mark twice in the image: which one is the place is not known
  bool repeated() const { return twice; }

private:
  bool fill(uint8_t * data, uint32_t n);
  void finish(uint8_t * data, uint32_t from, uint32_t n);

  Reader source;
  uint32_t length, position = 0;
  struct {
    Reader rom;
    uint32_t size = 0;
    bool placed = false;
  } slots[ROM_SLOTS];
  bool twice = false;
  uint8_t header[24], segment[8];
  int segments = 0;                      // still to come, the one being read among them
  uint32_t segmentAt = 24, dataEnd = 0;  // the header of the segment, and the end of its data
  uint32_t bodyEnd = 0;                  // where the SHA-256 is, after the checksum
  uint64_t last = 0;                     // the last 8 bytes
  int active = -1;                       // the place being filled, from
  uint32_t activeAt = 0;
  uint8_t change = 0;  // of the checksum
  Sha256 before, after;
  uint8_t digest[32];
  bool finished = false;
};
