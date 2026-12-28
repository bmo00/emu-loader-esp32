// Downloads that go on where they were cut: what the server answers to a request of a part of a file, and when to
// try again. Plain C++, tested on the PC (tests/).
#pragma once
#include <algorithm>
#include <stdint.h>
#include <stdio.h>
#include <string>

// "bytes <first>-<last>/<total>", the header Content-Range of an answer 206; false if it is not that
inline bool parseContentRange(std::string const & value, uint32_t & first, uint32_t & total) {
  unsigned from, to, all;
  if (sscanf(value.c_str(), "bytes %u-%u/%u", &from, &to, &all) != 3 || from > to || to >= all) return false;
  first = from;
  total = all;
  return true;
}

// What is wrong with the end of an answer, "" when nothing is. bytes: of the file, so far; length: those it has, 0 when
// the server did not say; complete: the client got all it was told of (the last piece of an answer in pieces, or
// the bytes of Content-Length). An answer without a length and not in pieces has no end that can be known: it is cut
// too, as is one gone quiet
inline std::string cutAt(uint32_t bytes, uint32_t length, bool complete) {
  if (complete && (!length || bytes >= length)) return "";
  return "cut at " + std::to_string(bytes) + (length ? " of " + std::to_string(length) : "");
}

// Whether what failed (the error and the HTTP status of httpsGet) can work a moment later
inline bool worthRetry(std::string const & error, int status) {
  auto starts = [&](std::string const & what) { return error.compare(0, what.size(), what) == 0; };
  if (starts("connect") || starts("no memory") || starts("read") || starts("cut") || starts("not resumed")) return true;
  // no answer at all, or a server in trouble; not a file that is missing
  return starts("HTTP") && (status <= 0 || status == 408 || status == 429 || status >= 500);
}

// The attempts of one download. It goes on while something comes: only the attempts in a row that bring next to
// nothing count, and none starts once it has taken LONGEST
class Retries {
public:
  static constexpr int MOST = 6;                       // attempts in a row without progress, then it gives up
  static constexpr uint32_t PROGRESS = 32 * 1024;      // bytes that are progress
  static constexpr uint32_t LONGEST = 30 * 60 * 1000;  // ms

  // An attempt was cut with these bytes of the file, this long after the start of the download: the ms to wait before
  // the next one, -1 to give up
  int wait(uint32_t bytes, uint32_t ms) {
    if (bytes >= most + PROGRESS) idle = 0;
    most = std::max(most, bytes);
    if (++idle > MOST || ms >= LONGEST) return -1;
    ++count;
    return std::min(1000 << (idle - 1), 15000);
  }
  int count = 0;  // the attempts after the first one

private:
  uint32_t most = 0;  // of the file, in any attempt
  int idle = 0;
};
