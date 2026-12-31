// New versions in the WiFi mode: looks through the GitHub repositories and the web installers
// (manifest.h) of loader.ini in a task of its own (TLS needs its stack), keeps what it found, and
// gets one of them on request:
// emulator files go to their folder, the loader and this app are installed (update.h). Only offers
// from the last search can be downloaded, so the board never fetches an address given from outside.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "layout.h"
#include "net_i18n.h"
#include "offers.h"

struct UpdateSettings {
  std::string loaderRepo;
  std::vector<std::string> emulatorRepo;  // of each emulator of emulators(), in order; empty: none
  std::vector<std::string> emulatorWeb;   // manifest of the web installer of each one; empty: none
  bool prereleases = false;
  // where the list of known images is published (firmware.json and firmware.db, the web installer of
  // the loader); empty: not looked for
  std::string listUrl;
  bool dbUpdate = true;  // db_update
};
void updatesConfigure(UpdateSettings const & s);

enum ScanState { SCAN_NONE, SCAN_RUNNING, SCAN_DONE };
// Starts a search in the background, unless one is running; loaderOnly: the repository of the loader
// alone (quick: the WiFi mode looks for a newer loader when it starts). False if it cannot be now: a file
// is on its way over FTP and the board has no PSRAM (ftpserver.h)
bool updatesScan(bool loaderOnly = false);
// Leaves the search running after the connection open now; false if it did not end in that time
bool updatesCancel(int ms);
ScanState updatesState();
// Why there was no search at all: the screen and the page have a text of their own for them
#define ERROR_SEARCH_MEMORY "search_memory"
#define ERROR_SEARCH_CLOCK "search_clock"
// GitHub takes no more questions for a while (githubWait): once, whatever the repositories left out
#define ERROR_SEARCH_LIMIT "search_limit"

struct ScanResult {
  std::vector<Offer> offers;        // by target, newest first
  std::vector<std::string> errors;  // "<repo>: <what failed>", or one of the ERROR_ above
  int fresh = 0;                    // offers that are new
  uint32_t serial = 0;              // changes with each search
  bool loaderRead = false;  // the releases of the loader were read: only then is it known whether there is a newer one
  bool partial = false;     // the loader alone was looked for
  bool limited = false;     // ERROR_SEARCH_LIMIT is among the errors
};
// A copy of the last search: only where the list is needed for a while (the screen that chooses);
// without PSRAM a copy of the whole list did not always fit
ScanResult updatesResult();
// The last search seen in place, under its lock: f must not wait for anything
void updatesVisit(std::function<void(ScanResult const &)> const & f);
// One offer of the last search; false if there is none at that index
bool updatesOffer(size_t index, Offer & out);
// The last search looked for the loader alone
bool updatesPartial();
// For a card without emulators: for each built-in emulator, the offer to install from the last search
// (indexes into its offers): the one of its web installer, else its newest release, else its newest
std::vector<size_t> updatesFirstInstall();
// The versions of the emulators that are new and known to suit the board (indexes into the offers), for getting them
// all; bytes: what they take, when the list says it
std::vector<size_t> updatesNew(uint64_t * bytes = nullptr);
// Stops the download that updatesGet is doing, which fails with the error "stopped" and leaves nothing on the card
void updatesGetStop();
// Of the last search, without copying its list: serial, how many offers are new and whether GitHub limited it
void updatesSummary(uint32_t & serial, int & fresh, bool & limited);

// What the search is doing, to show it while it runs: the clock first, then each repository
struct ScanStep {
  Target kind = TARGET_LOADER;  // TARGET_CLOCK: the clock (pool.ntp.org); TARGET_LIST: known images
  std::string repo;
  StepState state = STEP_WAITING;
  uint32_t bytes = 0;         // received so far
  int offers = 0, fresh = 0;  // when done
  bool limited = false;       // failed because GitHub takes no more questions for a while
};
std::vector<ScanStep> updatesSteps();

// GET_SAVED: an emulator file, in its folder; GET_UPDATE_SAVED: a new loader, left for the menu to
// install after a restart
enum GetResult { GET_SAVED, GET_UPDATE_SAVED, GET_FAILED };
// Downloads offer 'index' of the last search, checking its SHA-256, and saves or installs it.
// Blocks (the work runs in the TLS task). progress: bytes so far and total; stage: what it does once
// the file is here (N_CHECKING: its fingerprint and contents, N_UPDATING: installing the loader), for
// the screens; error: why it failed ("space": it does not fit in the card, and nothing was downloaded;
// missing: the bytes it lacks); waiting: see runWithTlsStack
GetResult updatesGet(size_t index, std::function<void(uint32_t done, uint32_t total)> const & progress,
                     std::string & error, std::function<void(NStr)> const & stage = nullptr,
                     uint64_t * missing = nullptr, void (*waiting)() = nullptr);
