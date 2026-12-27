#include "slotstate.h"

#include <algorithm>
#include <array>
#include <stddef.h>
#include <string.h>

static constexpr uint32_t STATES_MAGIC = 0x3353444C;  // "LDS3"

static uint32_t checkOf(SlotStates const & s) {
  const uint8_t * p = (const uint8_t *)&s;
  uint32_t h = 2166136261u;  // FNV-1a
  for (size_t i = 0; i < offsetof(SlotStates, check); ++i) h = (h ^ p[i]) * 16777619u;
  return h;
}

void SlotStates::clear() {
  memset((void *)this, 0, sizeof(*this));
  magic = STATES_MAGIC;
}
void SlotStates::seal(uint32_t n) {
  number = n;
  check = checkOf(*this);
}
bool SlotStates::good() const { return magic == STATES_MAGIC && check == checkOf(*this); }

static std::string keyOf(SlotState const & s) {
  std::string name(s.name, strnlen(s.name, sizeof(s.name)));
  return name.substr(0, name.find('/'));
}

// The slots 6 and 7 are for the emulators of others; without them every slot is for all
static bool allowed(const uint32_t sizes[SLOT_COUNT], std::string const & key, int slot) {
  if (!sizes[slot]) return false;
  if (!sizes[SLOTS_MAIN]) return true;
  bool main = key.empty() || key == "espectrum" || key == "cpcesp" || key == "mspx" || key == "coupesp";
  return main == (slot < SLOTS_MAIN);
}

// The flash of a slot, a bit for each piece that is never divided
static uint32_t pieces(int slot) {
  static const uint32_t OTHERS[] = { 0x0C0, 0x300, 0x040, 0x080, 0x100, 0x200, 0x3C0 };  // 6 to 12
  return slot < SLOTS_MAIN ? 1u << slot : OTHERS[slot - SLOTS_MAIN];
}
bool shareFlash(int a, int b) { return pieces(a) & pieces(b); }

// The emulators of another kind that a program in that slot would write over
static uint32_t writtenOver(SlotStates const & s, int slot, std::string const & key) {
  uint32_t bits = 0;
  for (int i = 0; i < SLOT_COUNT; ++i)
    if (shareFlash(i, slot) && s.slot[i].phase == SLOT_READY && keyOf(s.slot[i]) != key) bits |= 1u << i;
  return bits;
}

std::string slotLabel(int slot) {
  static const char * const PARTS[] = { "6a", "6b", "7a", "7b", "6+7" };  // 8 to 12
  return slot >= 8 && slot < SLOT_COUNT ? PARTS[slot - 8] : std::to_string(slot);
}

int largestSlot(const uint32_t sizes[SLOT_COUNT], std::string const & key) {
  int best = -1;
  for (int i = 0; i < SLOT_COUNT; ++i)
    if (allowed(sizes, key, i) && (best < 0 || sizes[i] > sizes[best])) best = i;
  return best;
}

// The slots of other emulators, which are divided as needed. The best one gives up the fewest emulators,
// then the ones started the longest ago, then takes the least flash, from what nobody will miss
static SlotChoice chooseOther(SlotStates const & s, const uint32_t sizes[SLOT_COUNT], std::string const & key,
                              uint32_t length) {
  SlotChoice best;
  std::array<uint32_t, 7> bestCost = {};
  for (int n = SLOTS_MAIN; n < SLOT_COUNT; ++n) {
    if (!sizes[n] || sizes[n] < length) continue;
    uint32_t evicts = writtenOver(s, n, key), given = 0, lastGiven = 0, own = 0, before = 0;
    for (int i = SLOTS_MAIN; i < SLOT_COUNT; ++i) {
      SlotState const & c = s.slot[i];
      if (!shareFlash(i, n) || c.phase == SLOT_EMPTY) continue;
      if (evicts & 1u << i) {
        ++given;
        lastGiven = std::max(lastGiven, c.used);
      } else if (c.phase == SLOT_READY)
        own = 1;
      else
        before = std::max(before, c.used + 1);
    }
    uint32_t parts = __builtin_popcount(pieces(n));
    // a half next to one in use, so the other slot stays whole
    uint32_t alone = parts == 1 && s.slot[n ^ 1].phase != SLOT_READY;
    std::array<uint32_t, 7> cost = { { given, lastGiven, own, parts, before, alone, sizes[n] } };
    if (best.slot >= 0 && !(cost < bestCost)) continue;
    bestCost = cost;
    best.slot = n;
    best.evicts = evicts;
  }
  return best;
}

SlotChoice chooseSlot(SlotStates const & s, const uint32_t sizes[SLOT_COUNT], uint32_t busy, std::string const & key,
                      uint32_t length) {
  if (!allowed(sizes, key, 0)) return chooseOther(s, sizes, key, length);
  int free = -1, frees = 0, own = -1, oldest = -1;
  for (int i = 0; i < SLOT_COUNT; ++i) {
    if (!allowed(sizes, key, i) || busy & 1u << i) continue;
    SlotState const & c = s.slot[i];
    bool fits = sizes[i] >= length;
    if (c.phase != SLOT_READY) {
      ++frees;
      // an empty one first, then the version replaced the longest ago; among equals the smallest
      auto rank = [&](int n) { return s.slot[n].phase == SLOT_REPLACED ? s.slot[n].used + 1 : 0; };
      if (fits && (free < 0 || rank(i) < rank(free) || (rank(i) == rank(free) && sizes[i] < sizes[free]))) free = i;
    } else if (!key.empty() && keyOf(c) == key)
      own = i;
    else if (oldest < 0 || c.used < s.slot[oldest].used)
      oldest = i;
  }
  SlotChoice r;
  // a slot is always left free, for the next version of anything
  bool room = frees > (key.empty() ? 0 : 1);
  if (free >= 0 && (room || own >= 0 || key.empty())) {
    r.slot = free;
  } else if (own >= 0 && sizes[own] >= length) {
    r.slot = own;
  } else if (oldest >= 0) {
    r.slot = free >= 0 ? free : sizes[oldest] >= length ? oldest : -1;
    // the oldest is too small: any other that is big enough
    for (int i = 0; r.slot < 0 && i < SLOT_COUNT; ++i)
      if (allowed(sizes, key, i) && !(busy & 1u << i) && sizes[i] >= length) r.slot = oldest = i;
    if (r.slot >= 0) r.evicts = 1u << oldest;
  } else
    r.slot = free;
  return r;
}

SlotFit canPut(SlotStates const & s, const uint32_t sizes[SLOT_COUNT], uint32_t busy, int slot, std::string const & key,
               uint32_t length, SlotChoice * choice) {
  if (slot < 0 || slot >= SLOT_COUNT || !sizes[slot] || busy & 1u << slot) return SLOT_BUSY;
  int at = -1;  // the smallest with that flash where it fits
  for (int i = 0; i < SLOT_COUNT; ++i)
    if (shareFlash(i, slot) && sizes[i] && sizes[i] >= length && (at < 0 || sizes[i] < sizes[at])) at = i;
  if (at < 0) return SLOT_SMALL;
  // the other versions of the same emulator leave theirs (slotStarted)
  int left = 0;
  for (int i = 0; i < SLOT_COUNT; ++i)
    left += i != at && allowed(sizes, "", i) && !(busy & 1u << i) &&
            (s.slot[i].phase != SLOT_READY || keyOf(s.slot[i]) == key);
  // over an emulator nothing more is taken than now
  if (!left && s.slot[at].phase != SLOT_READY && allowed(sizes, "", at)) return SLOT_LAST;
  if (choice) {
    choice->slot = at;
    choice->evicts = writtenOver(s, at, key);
  }
  return SLOT_FITS;
}

std::vector<int> slotsInUse(SlotStates const & s, const uint32_t sizes[SLOT_COUNT]) {
  auto holds = [&](int n) { return s.slot[n].phase != SLOT_EMPTY; };
  std::vector<int> list;
  for (int i = 0; i < SLOTS_MAIN; ++i)
    if (sizes[i]) list.push_back(i);
  if (!sizes[SLOTS_MAIN]) return list;
  if (holds(12)) {
    list.push_back(12);
    return list;
  }
  for (int whole : { 6, 7 }) {
    int half = whole == 6 ? 8 : 10;
    if (holds(half) || holds(half + 1)) {
      list.push_back(half);
      list.push_back(half + 1);
    } else
      list.push_back(whole);
  }
  return list;
}

void slotStarted(SlotStates & s, int at) {
  uint32_t last = 0;
  std::string key = keyOf(s.slot[at]);
  for (int i = 0; i < SLOT_COUNT; ++i) {
    if (s.slot[i].used > last) last = s.slot[i].used;
    if (i != at && s.slot[i].phase == SLOT_READY && keyOf(s.slot[i]) == key) s.slot[i].phase = SLOT_REPLACED;
  }
  s.slot[at].phase = SLOT_READY;
  s.slot[at].used = last + 1;
}
