// What each slot holds on a board with slots (slots.h), and which one a program goes in. Two copies in
// the first two sectors of ldrstate, written in turns. Plain C++, tested on the PC (tests/).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

static constexpr int SLOTS_MAIN = 6;  // 0-5: the loader, the emulators of RetroESPMachine and a free one
// 6 and 7: other emulators. The same flash is also 8 and 9 (the halves of 6), 10 and 11 (the halves of 7)
// and 12 (6 and 7 as one): two slots that share flash never hold something at the same time
static constexpr int SLOT_COUNT = 13;

enum SlotPhase : uint32_t {
  SLOT_EMPTY = 0,     // nothing to keep: also half written, or a loader
  SLOT_READY = 2,     // an emulator
  SLOT_REPLACED = 3,  // one that gave its place to another version: whole, and the first to be written over
};

struct SlotState {
  uint32_t phase;
  uint32_t used;  // the highest one was started last
  char name[64];  // id of the version
  uint8_t sha[32];
  uint32_t srcSize, srcMtime, roms;
};

struct SlotStates {
  uint32_t magic, number;
  SlotState slot[SLOT_COUNT];
  uint32_t check;

  void clear();
  void seal(uint32_t n);  // number and checksum, before writing it
  bool good() const;
};

struct SlotChoice {
  int slot = -1;        // -1: it fits in none
  uint32_t evicts = 0;  // bits of the slots of other emulators that are given up, to be asked first
};

// sizes: of each slot, 0 for one this board does not have. busy: bits of the slots that cannot be
// touched (the loader running, or on trial). key: the emulator ("espectrum"), or empty for the loader.
SlotChoice chooseSlot(SlotStates const & s, const uint32_t sizes[SLOT_COUNT], uint32_t busy, std::string const & key,
                      uint32_t length);
// A slot chosen by hand, whatever chooseSlot() would say (length 0: not known yet)
enum SlotFit {
  SLOT_FITS,
  SLOT_BUSY,   // not on this board, or the loader is in it
  SLOT_SMALL,  // the program does not fit
  SLOT_LAST,   // no slot would be left for the next version of the loader
};
// The slot can be another one of the same flash: the half that is enough, or the whole one it needs
SlotFit canPut(SlotStates const & s, const uint32_t sizes[SLOT_COUNT], uint32_t busy, int slot, std::string const & key,
               uint32_t length, SlotChoice * choice = nullptr);
// Whether both have flash in common; a slot shares it with itself
bool shareFlash(int a, int b);
// The slots to show: each piece of flash once, the way it is divided now
std::vector<int> slotsInUse(SlotStates const & s, const uint32_t sizes[SLOT_COUNT]);
// The name a slot is shown with: 0 to 7, 6a and 6b the halves of 6, 7a and 7b those of 7, 6+7 both as one
std::string slotLabel(int slot);
// Largest program that emulator can have
int largestSlot(const uint32_t sizes[SLOT_COUNT], std::string const & key);
// The program in `at` is the one of its emulator now: its other versions are replaced
void slotStarted(SlotStates & s, int at);
