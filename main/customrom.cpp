#include "customrom.h"

#include <algorithm>
#include <memory>
#include <new>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "miniz.h"

#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "text.h"

#define ROMS_DIR LOADER_DIR "/roms"
#define ROMS_ESPECTRUM ROMS_DIR "/espectrum"
#define ROM_FOLDER_FILE ROMS_DIR "/folder"  // the last folder of the explorer
#define JOINED_MARK ".basic48"              // in the folder of a place: the loader completed its ROM

const RomSlotInfo ROM_SLOT[ROM_SLOTS] = { { "48k", "48K", "ESPR_48K", 0x4000, false },
                                          { "128k", "128K", "ESPR_128", 0x8000, true },
                                          { "tk", "TK", "ESPR_TKX", 0x4000, false } };

bool hasCustomRoms(std::string const & emulator) { return emulator == "espectrum"; }

bool romSizeFits(RomSlot slot, uint32_t size) {
  RomSlotInfo const & s = ROM_SLOT[slot];
  return s.whole ? size == s.size || size == s.size / 2 : size > 0 && size <= s.size;
}

bool romComplete(RomSlot slot, uint32_t size) {
  return ROM_SLOT[slot].whole ? size == ROM_SLOT[slot].size : romSizeFits(slot, size);
}

int romSlotByKey(std::string const & key) {
  for (int i = 0; i < ROM_SLOTS; ++i)
    if (key == ROM_SLOT[i].key) return i;
  return -1;
}

static std::string slotDir(RomSlot slot) { return std::string(ROMS_ESPECTRUM "/") + ROM_SLOT[slot].key; }

std::string romPath(RomSlot slot, std::string const & name) { return slotDir(slot) + "/" + name; }

std::string romIncoming(RomSlot slot) {
  mkdir(LOADER_DIR, 0777);
  mkdir(ROMS_DIR, 0777);
  mkdir(ROMS_ESPECTRUM, 0777);
  mkdir(slotDir(slot).c_str(), 0777);
  return romPath(slot, "new" UPLOAD_SUFFIX);  // not listed: not a ROM until it is complete
}

CustomRom romChosen(RomSlot slot) {
  CustomRom rom;
  SdDir dir;
  SdEntry e;
  if (!dir.open(slotDir(slot))) return rom;
  while (dir.next(e))
    if (!e.dir && e.name[0] != '.' && (rom.name.empty() || e.name < rom.name)) {
      rom.name = e.name;
      rom.size = e.size;
    } else if (e.name == JOINED_MARK) {
      rom.joined = true;
    }
  return rom;
}

// Deletes what the folder of a place holds, but for the file being received
static bool clearSlot(RomSlot slot) {
  std::vector<SdEntry> files;
  if (!sdList(slotDir(slot), files)) return true;  // nothing there
  bool ok = true;
  for (auto const & e : files) ok = sdRemove(romPath(slot, e.name)) && ok;
  return ok;
}

bool romRemove(RomSlot slot) { return clearSlot(slot); }

// ---- The 48 BASIC of the Spectrum 128K

static bool isBasic48(uint8_t * rom) {
  if (crc32Update(0, rom, BASIC48_SIZE) == BASIC48_CRC) return true;
  // what that of the +2 changes
  memcpy(rom + 0x9A2, "Start tape, then press", 22);
  memcpy(rom + 0x1540, "Sinclair Research Lt\xE4", 21);
  return crc32Update(0, rom, BASIC48_SIZE) == BASIC48_CRC;
}

bool findBasic48(Reader const & image, uint32_t size, uint8_t * rom, uint64_t packed) {
  const uint64_t PLAIN = 0xf3af11ffffc3cb11;  // how it starts, as all the ROMs that come from that of the 48K
  const uint32_t PIECE = 4096;
  std::unique_ptr<uint8_t, void (*)(void *)> piece(cardBuffer(PIECE), free);
  std::unique_ptr<tinfl_decompressor, void (*)(void *)> state(nullptr, free);
  if (!piece) return false;
  enum { SEARCH, COPY, INFLATE } mode = SEARCH;
  uint64_t last = 0;  // the last 8 bytes
  uint32_t got = 0;
  for (uint32_t at = 0; at < size; at += PIECE) {
    uint32_t n = std::min(PIECE, size - at), p = 0;
    if (!image(at, piece.get(), n)) return false;
    while (p < n) {
      if (mode == SEARCH) {
        last = last << 8 | piece.get()[p++];
        if (last != PLAIN && last != packed) continue;
        uint8_t start[8];
        for (int i = 0; i < 8; ++i) start[i] = (uint8_t)(last >> (56 - 8 * i));
        if (last == PLAIN) {
          mode = COPY;
          memcpy(rom, start, 8);
          got = 8;
          continue;
        }
        if (!state) state.reset((tinfl_decompressor *)unzipMemory(sizeof(tinfl_decompressor)));
        if (!state) return false;
        tinfl_init(state.get());
        size_t in = 8, out = BASIC48_SIZE;
        if (tinfl_decompress(state.get(), start, &in, rom, rom, &out,
                             TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | TINFL_FLAG_HAS_MORE_INPUT) ==
            TINFL_STATUS_NEEDS_MORE_INPUT)
          mode = INFLATE;
        got = out;
        continue;
      }
      bool ended;
      if (mode == COPY) {
        uint32_t m = std::min(n - p, BASIC48_SIZE - got);
        memcpy(rom + got, piece.get() + p, m);
        got += m;
        p += m;
        ended = got == BASIC48_SIZE;
      } else {
        size_t in = n - p, out = BASIC48_SIZE - got;
        ended = tinfl_decompress(state.get(), piece.get() + p, &in, rom, rom + got, &out,
                                 TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | TINFL_FLAG_HAS_MORE_INPUT) !=
                TINFL_STATUS_NEEDS_MORE_INPUT;
        got += out;
        p += in;
      }
      if (!ended) continue;
      if (got == BASIC48_SIZE && isBasic48(rom)) return true;
      mode = SEARCH;
      last = 0;
    }
  }
  return false;
}

// In any image of ESPectrum on the card, those inside a zip (slower, and more memory) after the others
static bool basic48OfCard(uint8_t * rom) {
  std::vector<std::pair<std::string, std::string>> images;
  for (auto const & e : scanCatalog("espectrum"))
    for (auto const & v : e.versions) images.emplace_back(v.path, v.entry);
  std::stable_partition(images.begin(), images.end(),
                        [](std::pair<std::string, std::string> const & i) { return i.second.empty(); });
  for (auto const & i : images) {
    BinFile f;
    if (!f.open(i.first, i.second)) continue;
    if (findBasic48([&f](uint32_t at, uint8_t * d, uint32_t n) { return f.read(at, d, n); }, f.size(), rom))
      return true;
  }
  return false;
}

// Adds the 48 BASIC to the 16 KB received
static RomResult addBasic48(std::string const & file) {
  std::unique_ptr<uint8_t, void (*)(void *)> rom((uint8_t *)unzipMemory(BASIC48_SIZE), free);
  Sum half, all;
  if (!rom || !fileSum(file, half)) return ROM_FAILED;
  if (!basic48OfCard(rom.get())) return ROM_NO_BASIC;
  FILE * f = fopen(file.c_str(), "ab");
  if (!f) return ROM_FAILED;
  bool ok = fwrite(rom.get(), 1, BASIC48_SIZE, f) == BASIC48_SIZE;
  ok = fclose(f) == 0 && ok;
  Sum want = { half.size + BASIC48_SIZE, crc32Update(half.crc, rom.get(), BASIC48_SIZE) };
  return ok && fileSum(file, all) && all == want ? ROM_OK : ROM_FAILED;
}

RomResult romPlace(RomSlot slot, std::string const & name) {
  std::string from = romIncoming(slot);
  struct stat st;
  RomResult result = stat(from.c_str(), &st) == 0 && romSizeFits(slot, st.st_size) ? ROM_OK : ROM_FAILED;
  bool join = result == ROM_OK && !romComplete(slot, st.st_size);
  if (join) result = addBasic48(from);
  if (result == ROM_OK && !(clearSlot(slot) && rename(from.c_str(), romPath(slot, name).c_str()) == 0))
    result = ROM_FAILED;
  if (result != ROM_OK) {
    remove(from.c_str());
  } else if (join) {
    if (FILE * f = fopen(romPath(slot, JOINED_MARK).c_str(), "wb")) fclose(f);
  }
  return result;
}

RomResult romChoose(RomSlot slot, std::string const & file) {
  std::string to = romIncoming(slot);
  Sum in = { 0, 0 }, out;
  {
    CardFile f(file);
    long size = f.size();
    if (size < 0 || !romSizeFits(slot, size)) return ROM_FAILED;
    const uint32_t PIECE = 4096;
    std::unique_ptr<uint8_t, void (*)(void *)> data(cardBuffer(PIECE), free);
    FILE * o = data ? fopen(to.c_str(), "wb") : nullptr;
    if (!o) return ROM_FAILED;
    in.size = size;
    bool ok = true;
    for (uint32_t at = 0; ok && at < in.size; at += PIECE) {
      uint32_t n = std::min(PIECE, in.size - at);
      ok = f.read(at, data.get(), n) && fwrite(data.get(), 1, n, o) == n;
      in.crc = crc32Update(in.crc, data.get(), n);
    }
    ok = fclose(o) == 0 && ok;
    if (!ok) {
      remove(to.c_str());
      return ROM_FAILED;
    }
  }
  if (!fileSum(to, out) || !(in == out)) {
    remove(to.c_str());
    return ROM_FAILED;
  }
  return romPlace(slot, file.substr(file.rfind('/') + 1));
}

CustomRoms loadCustomRoms() {
  CustomRoms all;
  uint32_t id = 0;
  bool any = false;
  for (int i = 0; i < ROM_SLOTS; ++i) {
    CustomRom rom = romChosen((RomSlot)i);
    if (rom.name.empty()) continue;
    Sum sum;
    if (!romComplete((RomSlot)i, rom.size) || !fileSum(romPath((RomSlot)i, rom.name), sum) || sum.size != rom.size) {
      all.damaged = true;
      continue;
    }
    rom.crc = sum.crc;
    all.rom[i] = rom;
    uint32_t what[3] = { (uint32_t)i, rom.size, rom.crc };
    id = crc32Update(id, what, sizeof(what));
    any = true;
  }
  if (any) all.id = id == CustomRoms::NONE ? 0 : id;
  return all;
}

bool romEntries(std::string const & folder, std::vector<SdEntry> & out) {
  SdDir dir;
  SdEntry e;
  if (!dir.open(folder)) return false;
  while (out.size() < ROM_ENTRIES_MAX && dir.next(e))
    if (e.name[0] != '.' && (e.dir || endsWithNoCase(e.name, ".rom"))) out.push_back(e);
  std::sort(out.begin(), out.end(), [](SdEntry const & a, SdEntry const & b) {
    if (a.dir != b.dir) return a.dir;
    return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
  });
  return true;
}

std::string romFolder() {
  std::string folder(LISTING_LINE, 0);
  FILE * f = fopen(ROM_FOLDER_FILE, "rb");
  folder.resize(f ? fread(&folder[0], 1, folder.size(), f) : 0);
  if (f) fclose(f);
  SdDir dir;
  if (folder.compare(0, sizeof(SD_ROOT), SD_ROOT "/") != 0 || !dir.open(folder)) return SD_ROOT;
  return folder;
}

void rememberRomFolder(std::string const & folder) {
  if (folder == romFolder()) return;
  FILE * f = fopen(ROM_FOLDER_FILE, "wb");
  if (!f) return;
  fwrite(folder.data(), 1, folder.size(), f);
  fclose(f);
}

// ---- RomPatch

void RomPatch::set(RomSlot slot, uint32_t size, Reader const & rom) {
  slots[slot].rom = rom;
  slots[slot].size = size;
}

static uint8_t xorOf(const uint8_t * d, uint32_t n) {
  uint8_t x = 0;
  while (n--) x ^= *d++;
  return x;
}

// The next n bytes of the place being filled; the rest of it, after a shorter ROM, is 0xFF
bool RomPatch::fill(uint8_t * d, uint32_t n) {
  auto & s = slots[active];
  uint32_t at = position - activeAt, rom = at < s.size ? std::min(n, s.size - at) : 0;
  change ^= xorOf(d, n);
  if (rom && !s.rom(at, d, rom)) return false;
  memset(d + rom, 0xFF, n - rom);
  change ^= xorOf(d, n);
  return true;
}

// The SHA-256 at the end, `from` bytes into it. What the image had and what it should have had go into
// it too: they cancel out unless the image is damaged.
void RomPatch::finish(uint8_t * d, uint32_t from, uint32_t n) {
  if (!finished) {
    uint8_t old[32];
    before.final(old);
    after.final(digest);
    for (int i = 0; i < 32; ++i) digest[i] ^= old[i];
    finished = true;
  }
  for (uint32_t i = 0; i < n; ++i) d[i] ^= digest[from + i];
}

bool RomPatch::read(uint32_t offset, uint8_t * d, uint32_t n) {
  if (offset != position || n > length - offset || !source(offset, d, n)) return false;
  if (offset == 0) {
    // the header says how many segments come, and whether there is a SHA-256
    if (n < sizeof(header)) return false;
    memcpy(header, d, sizeof(header));
    segments = header[1];
    bodyEnd = length - (header[23] ? 32 : 0);
    position = sizeof(header);
  }
  uint32_t end = offset + n, body = std::min(end, bodyEnd);
  if (offset < body) before.update(d, body - offset);
  while (position < body && segments) {
    uint8_t * p = d + (position - offset);
    if (active >= 0) {
      uint32_t left = activeAt + ROM_SLOT[active].size - position, m = std::min(left, body - position);
      if (!fill(p, m)) return false;
      position += m;
      if (m == left) active = -1;
    } else {
      uint8_t c = *p;
      ++position;
      if (position <= segmentAt + sizeof(segment)) {
        segment[position - 1 - segmentAt] = c;
        if (position < segmentAt + sizeof(segment)) continue;
        uint32_t size;
        memcpy(&size, segment + 4, 4);
        if (size > length - position) return false;
        dataEnd = position + size;
        last = 0;
      } else {
        last = last << 8 | c;
        for (int i = 0; i < ROM_SLOTS; ++i) {
          uint64_t mark = 0;
          if (c != (uint8_t)ROM_SLOT[i].mark[7]) continue;
          for (int k = 0; k < 8; ++k) mark = mark << 8 | (uint8_t)ROM_SLOT[i].mark[k];
          if (last != mark || !slots[i].size) continue;
          if (slots[i].placed) {
            twice = true;
          } else if (dataEnd - position >= ROM_SLOT[i].size) {
            slots[i].placed = true;
            active = i;
            activeAt = position;
          }
        }
      }
    }
    if (position == dataEnd) {
      segmentAt = dataEnd;
      --segments;
    }
  }
  // after the segments: zeros, the checksum in the last byte, and the SHA-256
  if (offset < bodyEnd && bodyEnd <= end) d[bodyEnd - 1 - offset] ^= change;
  if (offset < body) after.update(d, body - offset);
  if (end > bodyEnd) {
    uint32_t from = std::max(offset, bodyEnd);
    finish(d + (from - offset), from - bodyEnd, end - from);
  }
  position = end;
  return true;
}
