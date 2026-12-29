// Firmware files on the card as the web page sees them: paths relative to /.loader/firmwares,
// "<emulator>/<up to 3 folders>/<name>". Plain C++ and stdio, tested on the PC (tests/).
#pragma once
#include <functional>
#include <stdint.h>
#include <string>
#include <vector>

#define UPLOAD_SUFFIX ".upload"  // file being received; renamed when complete and checked
// Bytes of a name: what FatFs takes (255), with room for that suffix
constexpr size_t MAX_NAME = 255 - (sizeof(UPLOAD_SUFFIX) - 1);

// Puts a file received (`part`, on the card) in the place of `path`, if there is one. The old one is kept aside
// until the new one is in its place: a power cut in between is put right by replaceRecover() at the next start
#define REPLACED_SUFFIX ".~old~"
bool replaceFile(std::string const & part, std::string const & path);
void replaceRecover();

struct FileInfo {
  std::string path;
  uint32_t size;
  int64_t time;
};

// The emulators are those of emulators.h: the built-in ones and the extra ones of loader.ini.
// Absolute path of a relative one, or empty if it is not allowed: unknown emulator, "." or ".."
// or hidden parts, more than 3 folders, characters FAT does not take. firmware: the name must
// end in .bin or .zip.
std::string firmwarePath(std::string const & relative, bool firmware);
static_assert(sizeof(REPLACED_SUFFIX) <= sizeof(UPLOAD_SUFFIX), "MAX_NAME");
// Files of an emulator, folders included, sorted by path; hidden and partial files are left out
// Up to MOST_FILES, and those that fit in memory: cut if there are more
constexpr size_t MOST_FILES = 2000;
std::vector<FileInfo> listFirmwares(std::string const & emulator, bool & cut);
// The path of each of them, in the order of the card, with none kept in memory
void eachFirmware(std::string const & emulator, std::function<void(std::string const &)> const & f);
// Creates the folders of a path
bool makeParents(std::string const & absolute);
// Removes the empty folders of a path, up to the emulator folder
void removeEmptyParents(std::string const & absolute);
// Deletes the partial files of an interrupted upload
void removePartial(std::string const & emulator);
// The same in the rest of the card, where they do not show: the folder of each upload is noted down before it starts,
// and the next start looks only in those. With the card locked
void noteUpload(std::string const & part);
void removeNotedUploads();

// The whole card, for the explorer of the page. relative: "" for the root, "games/x.tap"...
// Absolute path, or empty if it is not allowed: "." or ".." or empty parts, characters FAT does not
// take, more than 10 levels, a partial upload. write: also not the root itself nor anything inside
// /.loader (the files of the loader: the emulator images are managed in their own tab).
std::string sdPath(std::string const & relative, bool write);
struct SdEntry {
  std::string name;
  bool dir;
  uint32_t size;
  int64_t time;
};
// Reads a folder entry by entry, without partial uploads. The size and date come with each name: asking
// for them one by one (stat) looks through the folder again every time, too slow in a big one
class SdDir {
public:
  SdDir() = default;
  SdDir(SdDir const &) = delete;
  SdDir & operator=(SdDir const &) = delete;
  ~SdDir() { close(); }
  bool open(std::string const & absolute);
  bool next(SdEntry & e);  // false at the end
  void close();
  bool isOpen() const { return dir != nullptr; }

private:
  void * dir = nullptr;
  std::string path;
};
// What a folder holds, folders first, then by name (not case sensitive); false if it cannot be read
bool sdList(std::string const & absolute, std::vector<SdEntry> & out);
// Whether a path is a folder or something in it, by any of the names the card takes for it (capitals, short ones)
bool sdInside(std::string const & path, std::string const & folder);
// Deletes a file, or a folder with everything inside it; false if something stayed
bool sdRemove(std::string const & absolute);
// Creates the folders of a path on the card
bool sdMakeParents(std::string const & absolute);

enum Content { CONTENT_OK, CONTENT_NOT_FIRMWARE, CONTENT_NO_BIN_IN_ZIP };
// A .bin must be an app image (bare or merged); a .zip must hold a .bin the loader can read
Content checkContent(std::string const & absolute, std::string const & name);
// Whether a .bin, bare or merged, has the app it is for whole and undamaged: read to its end, a few seconds
bool wholeImage(std::string const & path);

// An app image as ESP-IDF builds it (header, segments, padding, SHA-256 appended), checked whole.
struct AppInfo {
  std::string project, version;
  uint32_t length = 0;
};
bool checkApp(std::string const & path, AppInfo & info);

std::string urlDecode(std::string const & s);
// Whether the name a browser asked for (Host) is one of a home network: an address, a name without dots or with an
// ending no web site has. A page of another site can make its own name lead to the board (DNS rebinding), and
// then its requests look like those of the page of the board
bool localHost(std::string host);
std::string jsonString(std::string const & s);  // quoted and escaped
// 64 bit numbers as text: the printf of newlib-nano (std::to_string) has no %lld
std::string decimal(int64_t n);
