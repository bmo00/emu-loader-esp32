// Deleting the files of a big folder. FatFs finds each file by its name from the start of the folder, reading it a
// sector at a time past all the entries already deleted: with 500 files, a minute or two, and four times that with
// twice as many. The sectors that have nothing left but deleted entries are known here, and FatFs is told what they
// say without asking the card. Plain C++ and FatFs, tested on the PC (tests/).
#pragma once
#include <stdint.h>
#include <string.h>

class DeletedSectors {
public:
  static constexpr int RUNS = 96;  // a folder has one for each group of clusters together; more are read as always
  static constexpr uint8_t ENTRY = 0xE5;

  // What FatFs is to be told of a sector, if it is known
  bool read(uint32_t sector, uint8_t * to) const {
    if (sector == copied)
      memcpy(to, copy, 512);
    else if (has(sector))
      memset(to, ENTRY, 512);
    else
      return false;
    return true;
  }
  // The card gave this one: of the table of clusters the last is kept, as FatFs goes back to it for each cluster of the
  // folder
  void wasRead(uint32_t sector, const uint8_t * data) {
    if (sector < table || sector >= tableEnd) return;
    copied = sector;
    memcpy(copy, data, 512);
  }
  // About to be written: what was known of it no longer is
  void written(uint32_t sector, uint32_t n) {
    if (copied >= sector && copied - sector < n) copied = NONE;
    for (int i = 0; i < count; ++i)
      if (sector < runs[i].end && sector + n > runs[i].first) runs[i].end = runs[i].first;
  }

  bool has(uint32_t sector) const {
    for (int i = count - 1; i >= 0; --i)
      if (sector >= runs[i].first && sector < runs[i].end) return true;
    return false;
  }
  // from: the runs before that one are of other folders
  void add(uint32_t sector, int from) {
    if (count > from && runs[count - 1].end == sector)
      ++runs[count - 1].end;
    else if (count < RUNS)
      runs[count++] = { sector, sector + 1 };
  }
  int size() const { return count; }
  void cut(int to) {
    if (count > to) count = to;
  }
  void tableAt(uint32_t first, uint32_t end) {
    table = first;
    tableEnd = end;
  }
  // Whether all the entries of a sector of a folder are deleted ones
  static bool only(const uint8_t * sector) {
    for (int at = 0; at < 512; at += 32)
      if (sector[at] != ENTRY) return false;
    return true;
  }

private:
  static constexpr uint32_t NONE = 0xFFFFFFFF;
  struct Run {
    uint32_t first, end;
  } runs[RUNS];
  int count = 0;
  uint32_t table = 0, tableEnd = 0, copied = NONE;
  uint8_t copy[512];
};

#ifdef FF_DEFINED
// The entries of a folder one after another, each of them deleted (or not) before the next one is asked for
class FatSweep {
public:
  explicit FatSweep(DeletedSectors & gone) : gone(gone), from(gone.size()) {}
  FatSweep(FatSweep const &) = delete;
  ~FatSweep() { close(); }
  bool open(const char * path) {
    isOpen = f_opendir(&dir, path) == FR_OK;
    if (isOpen) {
      FATFS * fs = dir.obj.fs;
      while (!ff_req_grant(fs->sobj)) {}
      gone.tableAt(fs->fatbase, fs->fatbase + fs->fsize);
      ff_rel_grant(fs->sobj);
    }
    return isOpen;
  }
  // buffer: 512 bytes for a sector
  bool next(FILINFO & info, uint8_t * buffer) {
    if (!isOpen) return false;
    learn(buffer);
    return f_readdir(&dir, &info) == FR_OK && info.fname[0];
  }
  // Before the folder itself is deleted: its sectors are for others from then on
  void close() {
    if (!isOpen) return;
    isOpen = false;
    FF_SYNC_t lock = dir.obj.fs->sobj;
    f_closedir(&dir);
    while (!ff_req_grant(lock)) {}
    gone.cut(from);
    ff_rel_grant(lock);
  }

private:
  // The sectors gone over since the last time, up to the one it is in now. Only those of the same clusters as either
  // of them are known to be of the folder
  void learn(uint8_t * buffer) {
    const uint32_t now = dir.sect;
    FATFS * fs = dir.obj.fs;
    if (!at) at = now;
    if (!now || now == at || fs->fs_type == FS_EXFAT || at < fs->database || now < fs->database) return;
    const uint32_t size = fs->csize, last = (at - fs->database) / size, cluster = (now - fs->database) / size;
    if (!ff_req_grant(fs->sobj)) return;
    if (last == cluster)
      look(fs, at, now, buffer);
    else {
      look(fs, at, fs->database + (last + 1) * size, buffer);
      look(fs, fs->database + cluster * size, now, buffer);
    }
    ff_rel_grant(fs->sobj);
    at = now;
  }
  void look(FATFS * fs, uint32_t first, uint32_t end, uint8_t * buffer) {
    for (uint32_t s = first; s < end; ++s)
      if (!(fs->wflag && fs->winsect == s) && disk_read(fs->pdrv, buffer, s, 1) == RES_OK &&
          DeletedSectors::only(buffer))
        gone.add(s, from);
  }

  DeletedSectors & gone;
  const int from;
  bool isOpen = false;
  FF_DIR dir;
  uint32_t at = 0;
};
#endif
