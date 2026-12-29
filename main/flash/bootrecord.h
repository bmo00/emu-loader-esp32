// What the bootloader starts on a board with slots (main/flash/slots.h): read by the bootloader (C) and
// written by the loader. Two copies, in the last two sectors of ldrstate, written in turns: the one
// with a good checksum and the highest number counts, so a power cut leaves the one before.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define BOOT_RECORD_MAGIC 0x3153444Cu  // "LDS1"
#define BOOT_RECORD_OFFSET 0x2000u     // in ldrstate; the second copy, a sector later
#define BOOT_RECORD_SECTOR 0x1000u
#define BOOT_NO_SLOT 0xFFu

// Slots are apps of a subtype of their own, not ota_N: an emulator that looks for "the other
// partition" to update itself finds none, and cannot write over another program
#define SLOT_SUBTYPE 0x40u

typedef struct {
  uint32_t magic;
  uint32_t number;   // the highest one counts
  uint8_t loader;    // slot of the loader
  uint8_t trial;     // slot of a new loader that has not confirmed that it works, or BOOT_NO_SLOT
  uint8_t emulator;  // slot of the emulator chosen, or BOOT_NO_SLOT
  uint8_t reserved;
  uint32_t check;
} boot_record_t;

static inline uint32_t boot_record_check(const boot_record_t * r) {
  const uint8_t * p = (const uint8_t *)r;
  uint32_t h = 2166136261u;  // FNV-1a
  for (size_t i = 0; i < offsetof(boot_record_t, check); ++i) h = (h ^ p[i]) * 16777619u;
  return h;
}

static inline int boot_record_good(const boot_record_t * r) {
  return r->magic == BOOT_RECORD_MAGIC && r->check == boot_record_check(r) && r->loader != BOOT_NO_SLOT;
}

// 0 or 1, the copy that counts; -1 when neither is good
static inline int boot_record_pick(const boot_record_t r[2]) {
  int a = boot_record_good(&r[0]), b = boot_record_good(&r[1]);
  if (a && b) return r[1].number > r[0].number ? 1 : 0;
  return a ? 0 : b ? 1 : -1;
}
