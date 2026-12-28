// Firmware images as plain .bin files or as .bin entries of a .zip (stored or deflated).
// Reading is fastest forwards: a compressed entry is decompressed as it is read, and going back
// starts it again. Plain C++ and stdio; the inflate code is the copy of miniz in ESP-IDF.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

#include "cardfile.h"

struct ZipEntry {
  std::string name;  // full name inside the zip
  uint16_t method;   // 0 stored, 8 deflate
  uint16_t flags;
  uint32_t compressed, size, localHeader, crc;
};

// A zip with more entries is not read: looking for an image in it would take too long
static constexpr uint32_t MAX_ZIP_ENTRIES = 1024;
// The entries of a zip one by one, from its central directory: nothing of the others is in memory
class ZipDir {
public:
  ZipDir() = default;
  ZipDir(ZipDir const &) = delete;
  ZipDir & operator=(ZipDir const &) = delete;
  ~ZipDir() { pause(); }
  bool open(std::string const & path);  // false if it is not a zip that can be read
  bool next(ZipEntry & e);              // false after the last one, or where the directory is damaged
  bool whole() const { return good; }   // after the last one: nothing was damaged
  // The file is closed until resume(), for the others that use the card meanwhile
  void pause();
  bool resume();

private:
  std::string file;
  FILE * f = nullptr;
  uint32_t at = 0, end = 0, left = 0;
  bool good = false;
};
// Offset of the end of central directory record (searched backwards in small pieces, so it needs
// little memory), -1 if there is none. The record is copied to eocd.
long zipEnd(FILE * f, long size, uint8_t eocd[22]);
// Memory to unzip with: in PSRAM where there is one. Let go with free()
void * unzipMemory(size_t bytes);
// Expands deflated data (no header) of `size` bytes once expanded, held in the program. False without
// memory for it (`size` and 11 KB for a moment)
bool inflateText(const uint8_t * data, size_t n, size_t size, std::string & text);
// True for the entries the loader can read: stored or deflate, not encrypted
bool zipSupported(ZipEntry const & e);

// Whether the name of an entry can be the one of an image: a .bin or a .upg, and not what macOS adds for each file
// (__MACOSX/._name.bin) nor a hidden one: that is junk
bool zipImage(std::string const & entry);
bool zipJunk(std::string const & entry);

class BinFile {
public:
  BinFile() {}
  ~BinFile() { close(); }
  // Entry empty: a plain file
  bool open(std::string const & path, std::string const & entry = "");
  // After a failed open: the zip entry is in a form this loader cannot read (encrypted, other
  // compression), not a read error or a lack of memory, which may not happen again
  bool unsupported = false;
  bool noMemory = false;  // after a failed open: no memory to unzip now (it may be there later)
  void close();
  uint32_t size() const { return length; }
  bool read(uint32_t offset, void * out, uint32_t n);

private:
  BinFile(BinFile const &);
  bool openEntry(std::string const & path, std::string const & entry);
  void restart();
  bool produce();  // decompresses the next piece into the window

  CardFile file;
  uint32_t length = 0, start = 0;  // uncompressed size, offset of the data in the file
  bool deflated = false;
  uint32_t compressed = 0, consumed = 0;
  // Deflate state, allocated only for compressed entries
  struct Inflate;
  Inflate * z = nullptr;
  uint32_t position = 0;            // uncompressed offset of the first byte in 'ready'
  const uint8_t * ready = nullptr;  // decompressed bytes not delivered yet
  size_t readyLength = 0;
};

// The biggest flash an image can be of: what is bigger is no image, and is not read
static constexpr uint32_t MAX_IMAGE = 16 * 1024 * 1024;
// The rows of a partition table: 0xC00 bytes at 0x8000, the last row for its MD5
static constexpr uint32_t TABLE_ROWS = 95;

// The app of an image, bare or merged: where it is, what it takes, and the project of its description (empty without one)
struct AppPlace {
  uint32_t start = 0, length = 0;
  std::string project;
};
enum AppFault { APP_GOOD, APP_BAD, APP_OTHER_CHIP };
// Finds it, and that it can be flashed: for the ESP32, at most 16 segments, all inside the file. checksum: also read
// whole for its checksum, which costs nothing in a zip (it is unzipped to get to its end). The file is read forwards
AppFault findApp(BinFile & f, AppPlace & app, bool checksum);
// The project of the app that starts there, empty if it does not say it
std::string appProject(BinFile & f, uint32_t start);
// The project of the app of an image, bare or merged, without checking the rest of it
std::string imageProject(BinFile & f);
