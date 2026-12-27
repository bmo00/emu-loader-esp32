#include "slots.h"

#include <stdio.h>
#include <string.h>

#include "bootrecord.h"

static constexpr uint32_t KB = 1024, MB = 1024 * KB;
static constexpr uint32_t LOADER_DATA = 64 * KB;  // ldrstate and ldrnvs, at the end of the flash

struct SlotAt {
  uint32_t offset, kb;
};
// Slots 0 and 1 start where the emulator and the loader are in the table of 4 MB
static const SlotAt SLOTS_8MB[] = { { 0x40000, 1920 }, { 0x220000, 1920 }, { 0x400000, 1920 }, { 0x5E0000, 2112 } };
static const SlotAt SLOTS_16MB[] = {
  { 0x40000, 1920 },  // 0-5: the loader, the emulators of RetroESPMachine and a free one
  { 0x220000, 1920 }, { 0x400000, 1920 }, { 0x5E0000, 1920 },
  { 0x7C0000, 1920 }, { 0x9A0000, 1920 }, { 0xB80000, 2240 },  // 6 and 7: other emulators
  { 0xDB0000, 2304 }, { 0xB80000, 1088 },                      // 8 and 9: the halves of 6
  { 0xC90000, 1152 }, { 0xDB0000, 1152 },                      // 10 and 11: the halves of 7
  { 0xED0000, 1152 }, { 0xB80000, 4544 },                      // 12: 6 and 7 as one
};

static TablePart part(uint8_t type, uint8_t subtype, uint32_t offset, uint32_t size, const char * name) {
  TablePart p = { type, subtype, offset, size, {} };
  snprintf(p.name, sizeof(p.name), "%s", name);
  return p;
}

std::vector<TablePart> slotTable(uint32_t flashSize) {
  const SlotAt * slots = nullptr;
  unsigned count = 0;
  if (flashSize == 8 * MB) {
    slots = SLOTS_8MB;
    count = sizeof(SLOTS_8MB) / sizeof(SLOTS_8MB[0]);
  } else if (flashSize == 16 * MB) {
    slots = SLOTS_16MB;
    count = sizeof(SLOTS_16MB) / sizeof(SLOTS_16MB[0]);
  }
  std::vector<TablePart> t;
  if (!count) return t;
  t.push_back(part(1, 0x02, 0x9000, 0x35000, "nvs"));
  t.push_back(part(1, 0x00, 0x3E000, 0x2000, "otadata"));
  for (unsigned i = 0; i < count; ++i) {
    char name[16];
    snprintf(name, sizeof(name), "slot%u", i);
    t.push_back(part(0, SLOT_SUBTYPE + i, slots[i].offset, slots[i].kb * KB, name));
  }
  t.push_back(part(1, 0x40, flashSize - LOADER_DATA, 0x4000, "ldrstate"));
  t.push_back(part(1, 0x02, flashSize - LOADER_DATA + 0x4000, 0xC000, "ldrnvs"));
  return t;
}

static void put32(uint8_t * p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = v >> (8 * i);
}

std::vector<uint8_t> tableImage(std::vector<TablePart> const & parts, Md5 const & md5) {
  std::vector<uint8_t> out(TABLE_SIZE, 0xFF);
  uint32_t o = 0;
  for (TablePart const & p : parts) {
    uint8_t * e = &out[o];
    memset(e, 0, 32);
    e[0] = 0xAA;
    e[1] = 0x50;
    e[2] = p.type;
    e[3] = p.subtype;
    put32(e + 4, p.offset);
    put32(e + 8, p.size);
    memcpy(e + 12, p.name, strlen(p.name));
    o += 32;
  }
  out[o] = out[o + 1] = 0xEB;  // the rest of its first 16 bytes stay 0xFF
  md5(out.data(), o, &out[o + 16]);
  return out;
}
