#include "binfile.h"

#include <new>
#include <stdlib.h>
#include <string.h>

#include "miniz.h"  // the copy of ESP-IDF, also compiled into the firmware (main/CMakeLists.txt)

#include "charset.h"
#include "text.h"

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

// Longest name kept of an entry: those of FAT, with folders. One with a longer name is passed over
static constexpr uint32_t MAX_ENTRY_NAME = 1000;

bool ZipDir::open(std::string const & path) {
  uint8_t e[22];
  FILE * f = fopen(path.c_str(), "rb");
  if (!f) return false;
  long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
  bool ok = size >= 22 && zipEnd(f, size, e) >= 0;
  fclose(f);
  if (!ok) return false;
  uint32_t dirSize = u32(e + 12);
  left = u16(e + 10);
  at = u32(e + 16);
  if (at > (uint32_t)size || dirSize > (uint32_t)size - at || left > MAX_ZIP_ENTRIES) return false;
  end = at + dirSize;
  file = path;
  good = true;
  return resume();
}

bool ZipDir::resume() {
  if (!f) f = fopen(file.c_str(), "rb");
  good = good && f && fseek(f, at, SEEK_SET) == 0;
  return good;
}

void ZipDir::pause() {
  if (f) fclose(f);
  f = nullptr;
}

bool ZipDir::next(ZipEntry & z) {
  while (good && left) {
    uint8_t h[46];
    if (end - at < 46 || fread(h, 1, 46, f) != 46 || u32(h) != 0x02014b50) break;
    uint32_t nameLength = u16(h + 28), rest = u16(h + 30) + u16(h + 32);
    if (nameLength > end - at - 46) break;
    bool keep = nameLength <= MAX_ENTRY_NAME;
    std::string name(keep ? nameLength : 0, 0);
    if (keep && nameLength && fread(&name[0], 1, nameLength, f) != nameLength) break;
    at += 46 + nameLength + rest;
    --left;
    if (at > end) at = end;  // as before: the last one can say that it has more than there is
    if ((rest || !keep) && fseek(f, at, SEEK_SET) != 0) break;
    if (!keep) continue;
    z.flags = u16(h + 8);
    z.method = u16(h + 10);
    z.crc = u32(h + 16);
    z.compressed = u32(h + 20);
    z.size = u32(h + 24);
    z.localHeader = u32(h + 42);
    z.name = zipName(name, z.flags & 0x800);
    return true;
  }
  if (left) good = false;
  return false;
}

bool zipSupported(ZipEntry const & e) {
  // no encryption, no ZIP64 (sizes of 0xFFFFFFFF)
  return (e.method == 0 || e.method == 8) && !(e.flags & 1) && e.size != 0xFFFFFFFFu && e.compressed != 0xFFFFFFFFu;
}

bool zipJunk(std::string const & entry) {
  size_t base = entry.rfind('/') + 1;  // 0 without folders
  return (base < entry.size() && entry[base] == '.') || ("/" + entry).find("/__MACOSX/") != std::string::npos;
}

bool zipImage(std::string const & entry) {
  return (endsWithNoCase(entry, ".bin") || endsWithNoCase(entry, ".upg")) && !zipJunk(entry);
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
  void * room = state ? malloc(size + 64) : nullptr;  // a `new` that fails restarts the board
  free(room);
  if (!room) {
    free(state);
    return false;
  }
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
  if (openEntry(path, entry)) return true;
  close();
  return false;
}

bool BinFile::openEntry(std::string const & path, std::string const & entry) {
  ZipEntry e;
  {
    ZipDir dir;
    if (!dir.open(path)) return false;
    do
      if (!dir.next(e)) return false;
    while (e.name != entry);
  }
  if (!zipSupported(e)) {
    unsupported = true;
    return false;
  }
  // the data follows the local header, whose name and extra field lengths may differ
  uint8_t h[30];
  if (!file.read(e.localHeader, h, 30) || u32(h) != 0x04034b50) return false;
  start = e.localHeader + 30 + u16(h + 26) + u16(h + 28);
  length = e.size;
  compressed = e.compressed;
  deflated = e.method == 8;
  if (!deflated) return true;
  void * memory = unzipMemory(sizeof(Inflate));
  z = memory ? new (memory) Inflate : nullptr;
  if (!z || !z->window || !z->input) {
    noMemory = true;
    return false;
  }
  restart();
  return true;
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

// The header of the image, the one of its first segment and the start of the description of the app
static constexpr uint32_t APP_HEAD = 24 + 8 + 80;

static std::string projectOf(const uint8_t * head, uint32_t n) {
  if (n < APP_HEAD || u32(head + 32) != 0xABCD5432) return "";  // ESP_APP_DESC_MAGIC_WORD
  const char * name = (const char *)head + 32 + 48;
  return std::string(name, strnlen(name, 32));
}

std::string appProject(BinFile & f, uint32_t start) {
  uint8_t head[APP_HEAD];
  return f.read(start, head, sizeof(head)) ? projectOf(head, sizeof(head)) : "";
}

static AppFault checkAppAt(BinFile & f, uint32_t start, AppPlace & app, bool checksum) {
  if (start >= f.size()) return APP_BAD;
  const uint64_t size = f.size();
  uint8_t head[APP_HEAD];
  const uint32_t n = size - start < APP_HEAD ? (uint32_t)(size - start) : APP_HEAD;
  if (n < 32 || !f.read(start, head, n) || head[0] != 0xE9 || head[1] == 0 || head[1] > 16) return APP_BAD;
  if (u16(head + 12) != 0) return APP_OTHER_CHIP;  // ESP_CHIP_ID_ESP32
  // without memory for it the checksum is left for when it is flashed, which checks everything
  static constexpr uint32_t PIECE = 4096;
  uint8_t * buf = checksum ? cardBuffer(PIECE) : nullptr;
  uint8_t sum = 0xEF;
  uint64_t pos = (uint64_t)start + 24;
  bool ok = true;
  for (int i = 0; ok && i < head[1]; ++i) {
    uint8_t segment[8];
    if (i == 0)
      memcpy(segment, head + 24, 8);
    else if (pos + 8 > size || !f.read((uint32_t)pos, segment, 8)) {
      ok = false;
      break;
    }
    pos += 8;
    const uint64_t end = pos + u32(segment + 4);
    if (!(ok = end < size)) break;
    if (buf) {
      if (i == 0)  // what was read with the header, so as not to go back
        for (; pos < start + n && pos < end; ++pos) sum ^= head[pos - start];
      while (ok && pos < end) {
        uint32_t piece = PIECE - (uint32_t)pos % 512;  // then whole sectors
        if (piece > end - pos) piece = (uint32_t)(end - pos);
        ok = f.read((uint32_t)pos, buf, piece);
        for (uint32_t k = 0; ok && k < piece; ++k) sum ^= buf[k];
        pos += piece;
      }
    }
    pos = end;
  }
  // the checksum is the last byte of a line of 16
  const uint64_t end = start + ((pos - start) / 16 + 1) * 16;
  ok = ok && end + (head[23] ? 32 : 0) <= size;
  uint8_t want;
  if (ok && buf) ok = f.read((uint32_t)end - 1, &want, 1) && want == sum;
  free(buf);
  if (!ok) return APP_BAD;
  app.start = start;
  app.length = (uint32_t)(end - start) + (head[23] ? 32 : 0);
  app.project = projectOf(head, n);
  return APP_GOOD;
}

// Where the app starts: 0, or the place the table of a merged image says
static bool appStart(BinFile & f, uint32_t & start) {
  start = 0;
  if (f.size() > MAX_IMAGE) return false;
  uint32_t places[8];
  int count = 0;
  uint8_t e[32];
  for (uint32_t i = 0, o = 0x8000; i < TABLE_ROWS && o + 32 <= f.size(); ++i, o += 32) {
    if (!f.read(o, e, 32) || e[0] != 0xAA || e[1] != 0x50) break;
    if (e[2] == 0 && count < 8) places[count++] = u32(e + 4);
  }
  if (!count) return true;
  // merged: the first one, past the places left empty (0xFF)
  for (int i = 0; i < count; ++i) {
    uint8_t first;
    if (!f.read(start = places[i], &first, 1)) return false;
    if (first != 0xFF) return true;
  }
  return false;
}

AppFault findApp(BinFile & f, AppPlace & app, bool checksum) {
  uint32_t start;
  return appStart(f, start) ? checkAppAt(f, start, app, checksum) : APP_BAD;
}

std::string imageProject(BinFile & f) {
  uint32_t start;
  return appStart(f, start) ? appProject(f, start) : "";
}
