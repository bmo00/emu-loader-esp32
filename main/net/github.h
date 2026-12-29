// HTTPS with GitHub from the WiFi mode: clock from SNTP (needed to check certificates), the
// releases of a repository and downloads, read a piece at a time. The certificates of the main
// authorities are built in (ESP-IDF bundle). Runs in a task of its own, created for each job: the
// TLS handshake needs more stack than the web server task has.
#pragma once
#include <functional>
#include <stdint.h>
#include <string>
#include <vector>

#include "releases.h"

struct HttpsStats {
  int status = 0;               // HTTP status of the last answer
  uint32_t bytes = 0;           // body bytes read
  uint32_t length = 0;          // body length the server gave (Content-Length), 0 if none
  int ms = 0;                   // time of the whole request, redirections included
  uint32_t lowestFree = 0;      // lowest free memory seen while it ran (PSRAM included)
  uint32_t lowestInternal = 0;  // lowest free internal RAM: TLS and the task stacks need it
  uint32_t lowestBlock = 0;     // lowest largest free block of internal RAM
};

// Sets the clock with SNTP if it is not set yet; false if no answer within timeoutMs
bool githubClock(int timeoutMs);

// GET over HTTPS following redirections (GitHub sends downloads to another host). The body goes
// to sink a piece at a time; sink returns false to stop. error: what failed, for the log.
// resume: goes on from stats.bytes, what an earlier request cut left (0, from the start). When the server does not
// give the rest of that same file, it fails with stats.bytes at 0: to be asked for again from the start.
bool httpsGet(std::string const & url, const char * accept,
              std::function<bool(const uint8_t * data, size_t length)> const & sink, HttpsStats & stats,
              std::string & error, bool resume = false);

// While one of these lives, the requests of its task to the same host go through a single connection: opening one takes
// 5 seconds and, without PSRAM, most of the memory (GitHub is asked once for each emulator)
class HttpsKeep {
public:
  HttpsKeep();
  ~HttpsKeep();
  HttpsKeep(HttpsKeep const &) = delete;
  HttpsKeep & operator=(HttpsKeep const &) = delete;
};
// Without PSRAM: closes that connection for its memory. Only with a TlsMemory in hand
void httpsDrop();

// The minutes GitHub still wants no more questions (ratelimit.h), 0 when it can be asked. Downloads do not count
int githubWait();
#define ERROR_LIMIT "limit"  // the error of githubReleases then: nothing was asked, or it was refused

// The newest releases of "owner/repo", with the files that `keep` takes
bool githubReleases(std::string const & repo, int count, AssetFilter const & keep, std::vector<Release> & out,
                    HttpsStats & stats, std::string & error);

// The memory of TLS, before the first connection (once, when the WiFi mode starts): PSRAM where there
// is one; without it, its input buffer is kept now, in one piece, before the rest of the WiFi mode
// uses the memory
void githubReserve();

// Without PSRAM a TLS connection takes nearly all the memory: whoever needs a good piece of it (the list of files of
// the page) holds one of these, and so does each connection, so they take turns. Nothing with PSRAM.
class TlsMemory {
public:
  explicit TlsMemory(int timeoutMs);  // -1: waits for as long as it takes
  ~TlsMemory();
  TlsMemory(TlsMemory const &) = delete;
  TlsMemory & operator=(TlsMemory const &) = delete;
  bool ok = false;

private:
  bool taken = false;
};

// Without PSRAM, whether a TLS connection is being opened, which takes 15 KB for some 5 seconds. The web server answers
// afterwards: what it sends waits in memory too, and with none left the WiFi receives nothing, neither the answer that
// TLS waits for nor the news that the browser got its own
bool tlsOpening();

// Stack of a task that makes HTTPS requests (the TLS handshake)
static constexpr uint32_t TLS_STACK = 9216;  // 6.6 KB used in a search of versions (logMemory)

// Runs job in a task with a stack big enough for TLS and waits for it; meanwhile, the task that waits calls `waiting`
// now and then
void runWithTlsStack(std::function<void()> const & job, void (*waiting)() = nullptr);
