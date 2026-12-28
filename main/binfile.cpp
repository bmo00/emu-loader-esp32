#include "binfile.h"

#include <new>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"  // the copy of ESP-IDF, also compiled into the firmware (main/CMakeLists.txt)

#include "charset.h"

// Memory for unzipping: PSRAM where there is one (16 KB and more go there by themselves, the 15 KB of
// the state would stay in the internal RAM)
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
void * unzipMemory(size_t bytes) {
  return heap_caps_malloc_prefer(bytes, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
#else
void * unzipMemory(size_t bytes) { return malloc(bytes); }
#endif

static uint16_t u16(const uint8_t * p) { return p[0] | p[1] << 8; }
static uint32_t u32(const uint8_t * p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

long zipEnd(FILE * f, long size, uint8_t eocd[22]) {
  // the record is in the last 22 + 65535 bytes (its comment); pieces overlap by 21 bytes
  uint8_t piece[1024];
  long limit = size - 22 - 65535 > 0 ? size - 22 - 65535 : 0;
  for (long end = size; end - 22 >= limit;) {
    long from = end - (long)sizeof(piece) > limit ? end - (long)sizeof(piece) : limit;
    long n = end - from;
    if (n < 22 || fseek(f, from, SEEK_SET) != 0 || fread(piece, 1, n, f) != (size_t)n) return -1;
    for (long i = n - 22; i >= 0; --i)
      if (u32(piece + i) == 0x06054b50) {
        memcpy(eocd, piece + i, 22);
        return from + i;
      }
    if (from == limit) break;
    end = from + 21;
  }
  return -1;
}

bool zipEntries(std::string const & path, std::vector<ZipEntry> & entries) {
  entries.clear();
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return false;
  bool ok = false;
  uint8_t e[22];
  long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
  if (size >= 22 && zipEnd(f, size, e) >= 0) {
    uint32_t count = u16(e + 10), dirSize = u32(e + 12), dirStart = u32(e + 16);
    if (dirStart <= (uint32_t)size && dirSize <= (uint32_t)size - dirStart && count <= MAX_ZIP_ENTRIES) {
      uint8_t * dir = (uint8_t *)malloc(dirSize ? dirSize : 1);
      if (dir && fseek(f, dirStart, SEEK_SET) == 0 && fread(dir, 1, dirSize, f) == dirSize) {
        ok = true;
        uint32_t p = 0;
        for (uint32_t n = 0; n < count && ok; ++n) {
          if (p + 46 > dirSize || u32(dir + p) != 0x02014b50) {
            ok = false;
            break;
          }
          uint16_t nameLength = u16(dir + p + 28), extra = u16(dir + p + 30), comment = u16(dir + p + 32);
          if (p + 46 + nameLength > dirSize) {
            ok = false;
            break;
          }
          ZipEntry z;
          z.flags = u16(dir + p + 8);
          z.method = u16(dir + p + 10);
          z.crc = u32(dir + p + 16);
          z.compressed = u32(dir + p + 20);
          z.size = u32(dir + p + 24);
          z.localHeader = u32(dir + p + 42);
          z.name = zipName(std::string((const char *)dir + p + 46, nameLength), z.flags & 0x800);
          entries.push_back(z);
          p += 46 + nameLength + extra + comment;
        }
      }
      free(dir);
    }
  }
  fclose(f);
  if (!ok) entries.clear();
  return ok;
}

bool zipSupported(ZipEntry const & e) {
  // no encryption, no ZIP64 (sizes of 0xFFFFFFFF)
  return (e.method == 0 || e.method == 8) && !(e.flags & 1) && e.size != 0xFFFFFFFFu && e.compressed != 0xFFFFFFFFu;
}

struct BinFile::Inflate {
  static constexpr uint32_t INPUT = 4096;
  tinfl_decompressor state;
  // apart from the rest (32 KB, and 15 KB): together they are more than the largest free block of a
  // board without PSRAM, 41 KB next to the picture, and no image inside a zip could be opened there
  uint8_t * window = (uint8_t *)unzipMemory(TINFL_LZ_DICT_SIZE);
  uint8_t * input = cardBuffer(INPUT);  // read straight from the card (cardfile.h)
  size_t inputPos = 0, inputLength = 0;
  size_t windowPos = 0;
  bool finished = false;
  ~Inflate() {
    free(window);
    free(input);
  }
};

bool inflateText(const uint8_t * data, size_t n, size_t size, std::string & text) {
  tinfl_decompressor * state = (tinfl_decompressor *)unzipMemory(sizeof(tinfl_decompressor));
  if (!state) return false;
  text.resize(size);
  tinfl_init(state);
  uint8_t * out = (uint8_t *)&text[0];
  tinfl_status s = tinfl_decompress(state, data, &n, out, out, &size, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  free(state);
  return s == TINFL_STATUS_DONE && size == text.size();
}

bool BinFile::open(std::string const & path, std::string const & entry) {
  close();
  unsupported = false;
  noMemory = false;
  if (!file.open(path)) return false;
  if (entry.empty()) {
    long size = file.size();
    if (size < 0) {
      close();
      return false;
    }
    length = size;
    start = 0;
    return true;
  }
  std::vector<ZipEntry> entries;
  if (!zipEntries(path, entries)) {
    close();
    return false;
  }
  for (auto const & e : entries) {
    if (e.name != entry) continue;
    if (!zipSupported(e)) {
      unsupported = true;
      break;
    }
    // the data follows the local header, whose name and extra field lengths may differ
    uint8_t h[30];
    if (!file.read(e.localHeader, h, 30) || u32(h) != 0x04034b50) break;
    start = e.localHeader + 30 + u16(h + 26) + u16(h + 28);
    length = e.size;
    compressed = e.compressed;
    deflated = e.method == 8;
    if (deflated) {
      void * memory = unzipMemory(sizeof(Inflate));
      z = memory ? new (memory) Inflate : nullptr;
      if (!z || !z->window || !z->input) {
        noMemory = true;
        break;
      }
    }
    if (deflated) restart();
    return true;
  }
  close();
  return false;
}

void BinFile::close() {
  file.close();
  if (z) {
    z->~Inflate();
    free(z);
  }
  z = nullptr;
  length = start = compressed = consumed = position = 0;
  deflated = false;
  ready = nullptr;
  readyLength = 0;
}

void BinFile::restart() {
  tinfl_init(&z->state);
  z->inputPos = z->inputLength = z->windowPos = 0;
  z->finished = false;
  consumed = position = 0;
  ready = nullptr;
  readyLength = 0;
}

bool BinFile::produce() {
  if (z->finished) return false;
  for (;;) {
    if (z->inputPos == z->inputLength && consumed < compressed) {
      // the first piece ends at a sector of the card, so the next ones are whole sectors
      uint32_t from = start + consumed, n = Inflate::INPUT - from % 512;
      if (n > compressed - consumed) n = compressed - consumed;
      if (!file.read(from, z->input, n)) return false;
      consumed += n;
      z->inputPos = 0;
      z->inputLength = n;
    }
    size_t in = z->inputLength - z->inputPos, out = TINFL_LZ_DICT_SIZE - z->windowPos;
    tinfl_status s = tinfl_decompress(&z->state, z->input + z->inputPos, &in, z->window, z->window + z->windowPos, &out,
                                      consumed < compressed ? TINFL_FLAG_HAS_MORE_INPUT : 0);
    z->inputPos += in;
    if (s < TINFL_STATUS_DONE) return false;
    if (s == TINFL_STATUS_DONE) z->finished = true;
    if (out) {
      ready = z->window + z->windowPos;
      readyLength = out;
      z->windowPos = (z->windowPos + out) & (TINFL_LZ_DICT_SIZE - 1);
      return true;
    }
    if (z->finished) return false;
  }
}

bool BinFile::read(uint32_t offset, void * out, uint32_t n) {
  if (!file.isOpen() || offset > length || n > length - offset) return false;
  if (!deflated) return file.read(start + offset, out, n);
  if (offset < position) restart();  // going back: from the start again
  uint8_t * dst = (uint8_t *)out;
  while (n) {
    if (!readyLength) {
      if (!produce()) return false;
      continue;
    }
    if (offset > position) {  // skip what is not wanted
      size_t skip = offset - position < readyLength ? offset - position : readyLength;
      ready += skip;
      readyLength -= skip;
      position += skip;
      continue;
    }
    size_t take = n < readyLength ? n : readyLength;
    memcpy(dst, ready, take);
    dst += take;
    ready += take;
    readyLength -= take;
    position += take;
    offset += take;
    n -= take;
  }
  return true;
}
