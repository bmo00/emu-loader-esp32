// Reads a file of the card without stdio. fread goes through a buffer of 128 bytes whatever the size
// asked for, so the card was read one sector at a time; here whole sectors go straight to the memory
// of the caller, with one command for all of them. For that the memory has to be internal (cardBuffer)
// and the offset a multiple of 512; anything else is read too, only slower.
#pragma once
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
// Memory the card is read into: from 4 KB up malloc gives PSRAM, which the SPI of the card cannot
// write (the driver then reads sector by sector). Let go with free().
inline uint8_t * cardBuffer(size_t bytes) { return (uint8_t *)heap_caps_malloc(bytes, MALLOC_CAP_DMA); }
#else
inline uint8_t * cardBuffer(size_t bytes) { return (uint8_t *)malloc(bytes); }
#endif

class CardFile {
public:
  CardFile() = default;
  explicit CardFile(std::string const & path) { open(path); }
  CardFile(CardFile const &) = delete;
  CardFile & operator=(CardFile const &) = delete;
  ~CardFile() { close(); }

  bool open(std::string const & path) {
    close();
    fd = ::open(path.c_str(), O_RDONLY);
    return fd >= 0;
  }
  void close() {
    if (fd >= 0) ::close(fd);
    fd = -1;
    at = 0;
  }
  bool isOpen() const { return fd >= 0; }
  long size() {  // -1 on error
    at = -1;     // the next read goes back to its place
    return fd < 0 ? -1 : (long)lseek(fd, 0, SEEK_END);
  }
  // Up to n bytes from offset: less only at the end of the file, -1 on error
  long readSome(uint32_t offset, void * data, size_t n) {
    if (fd < 0) return -1;
    if (at != (long)offset && lseek(fd, offset, SEEK_SET) != (off_t)offset) {
      at = -1;
      return -1;
    }
    size_t done = 0;
    while (done < n) {
      long r = (long)::read(fd, (uint8_t *)data + done, n - done);
      if (r < 0) {
        at = -1;
        return -1;
      }
      if (r == 0) break;
      done += r;
    }
    at = (long)(offset + done);
    return (long)done;
  }
  bool read(uint32_t offset, void * data, size_t n) { return readSome(offset, data, n) == (long)n; }

private:
  int fd = -1;
  long at = 0;  // where the file is, -1 not known
};

// Writes a new file of the card without stdio, as CardFile reads it: whole sectors in internal memory go
// to the card with one command, and not one by one
class CardWriter {
public:
  explicit CardWriter(std::string const & path) : fd(::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666)) {}
  CardWriter(CardWriter const &) = delete;
  CardWriter & operator=(CardWriter const &) = delete;
  ~CardWriter() { close(); }

  bool isOpen() const { return fd >= 0; }
  bool write(const void * data, size_t n) {
    good = good && fd >= 0 && ::write(fd, data, n) == (ssize_t)n;
    return good;
  }
  bool close() {  // false if anything was not written
    if (fd >= 0) good = ::close(fd) == 0 && good;
    fd = -1;
    return good;
  }

private:
  int fd;
  bool good = true;
};
