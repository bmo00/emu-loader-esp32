// Web page and API for the firmware files, without password (API in docs/en/technical.md):
//   GET  /                       the page (page.html)
//   GET  /api/info               version, language, free space, emulators
//   GET  /api/list?emu=E         files of an emulator
//   POST /api/upload?path=P&mtime=T[&replace=1]   body: the file
//   POST /api/delete?path=P
//   POST /api/hide?id=V&hide=1|0  a version out of the menu of the board, or back in it (hidden.h)
//   POST /api/rename?path=P (the new path in the body)
//   GET  /api/download?path=P
//   GET  /api/log                /loader.old.log and /loader.log, for diagnosis
//   GET  /api/github/scan[?peek=1]  versions on GitHub (updates.h): searches; peek, the last result
//   POST /api/github/get?id=N    downloads offer N of the last search and saves or installs it
//   POST /api/system?mtime=T     body: loader-<v>.bin (update.h)
//   POST /api/boot?path=P[&entry=E]&then=boot|flash  flashes a version at the next start of the menu
//   POST /api/log                deletes the log files
//   GET  /api/sd?op=list&dir=D | op=get&path=P     the whole card (not changed inside /.loader):
//   POST /api/sd?op=upload|mkdir|delete|rename&path=P[&to=Q]   explorer of the page
//   GET  /api/db                 the fingerprint database: [sha256, emulator, version, official, origin]...
//   GET  /api/shots[?name=N]     screenshots: the list, or one; POST /api/shots?name=N deletes it
//   GET  /api/settings           settings of loader.ini; POST with key=value changes and saves them
//   POST /api/nvs?op=begin|put|apply   a backup of the settings restored (websettings.cpp)
//   GET  /api/presets?emu=E[&v=V]  the presets of an emulator (presets.h); POST, with the file as it has to be
// Paths are relative to /.loader/firmwares (files.h). Errors: JSON {"error": "<code>"}.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "net_i18n.h"

struct Event {
  NStr what;
  std::string name;
};

struct Activity {
  NStr doing = N_COUNT;  // N_RECEIVING or N_UPDATING with a progress bar, N_COUNT if idle
  std::string name;      // of the file
  uint32_t done = 0, total = 0;
  int64_t startedMs = 0;      // when this transfer started, for its speed
  bool again = false;         // a test: the WiFi mode closed and opened again (net_main.cpp)
  bool leave = false;         // a test: as ESC on the board
  uint32_t images = 0;        // changes with the images of the card or of the slots, for the menu
  uint32_t settings = 0;      // changes with loader.ini
  bool restart = false;       // a new loader is on the card: back to the menu to install it
  std::vector<Event> events;  // newest last, a few
  uint32_t serial = 0;        // changes with every update
};

// cardKHz: clock to mount the card again with if it stops answering
bool webStart(Lang lang, int cardKHz);
void webSetBoard(std::string const & name);  // shown on the page, empty if unknown
void webSetPsram(int kb);                    // PSRAM of the board, for images that need it
struct Config;
void webSetConfig(Config * c);  // the settings the page can change (/api/settings)
void webStop();                 // waits for the request in progress
Activity webActivity();
void webLeft();  // `leave` was done
// The card is shared with the screen task (loader.ini)
void webShareCard();  // the log shares the card with the other tasks from now on
void cardLock();
void cardUnlock();
// For the FTP server, which shares the card and the screen with the page. The first two, with the card locked
void webCardCheck();     // mounts it again if it stopped answering
uint64_t webCardFree();  // bytes
// For the screen: asks for the space of the card, unless something is using it (sdSpaceKnown)
void webCardSpace();
// An image was received: its fingerprint is read later, by webFingerprints(): a step of it each time, from the
// loop of the WiFi mode (the menu reads those of its list by itself)
void webFingerprint(std::string const & emulator, std::string const & path);
bool webFingerprints();  // false: nothing to read
// With the menu using the card too: called before (true) and after the card is mounted again; false if it cannot be
void webHoldMenu(bool (*hold)(bool));
void webEvent(NStr what, std::string const & name);
void webCardChanged(std::string const & path);  // a file written, renamed or deleted: loader.ini is looked at
void webWorking(NStr doing, std::string const & name, uint32_t done, uint32_t total);
