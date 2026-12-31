// Menu logic without hardware: filtering, moving through versions and remembering choices.
#pragma once
#include <string>
#include <vector>

#include "catalog.h"
#include "config.h"

// The hidden versions (Version::hidden) are out of the menu, unless all are asked for (hiddenView) or it is the one
// kept in view (hiddenKeep): one that boots by itself or by its number key, while it is the selected one
void hiddenView(bool all);
bool hiddenViewAll();
void hiddenKeep(std::string const & id);
std::string const & hiddenKept();
bool versionShown(Version const & v);
bool emulatorShown(Emulator const & e);  // some version of it is

// Indices of the versions shown with a filter, newest first. keep and pinned (version ids) are
// always shown, but not when hidden. Empty if nothing else passes the filter.
std::vector<int> visibleVersions(Emulator const & e, Filter filter, std::string const & keep,
                                 std::string const & pinned);

// Current if visible, otherwise the nearest older visible one
int snapVersion(std::vector<int> const & visible, int current);

// Moves through the visible versions; without wrap it stops at both ends
int stepVersion(std::vector<int> const & visible, int current, int delta, bool wrap);

// "<emulator>", "<emulator>/<file name without .bin>" or "<emulator>/<version>", case insensitive.
// version is -1 when only the emulator is given.
bool findVersion(std::vector<Emulator> const & list, std::string const & spec, int & emulator, int & version);

// Last version booted of each emulator, kept on the card
void rememberVersion(std::string const & id);
int rememberedVersion(Emulator const & e);  // -1 if none

// The version a number key boots: the default= of loader.ini (pinned) if it is of the emulator, else the
// one loaded on the board, else the last one booted or the default of the emulator, among those shown
int quickVersion(Emulator const & e, Filter filter, std::string const & loaded, std::string const & pinned);

// What a number key has assigned (spec: key_1... of loader.ini, as findVersion takes it), for a version still on the
// card: its emulator and its version, the one quickVersion() gives if only the emulator is said. False if it is not there
bool numberVersion(std::vector<Emulator> const & list, std::string const & spec, std::string const & loaded,
                   std::string const & pinned, int & emulator, int & version);

// What a number key without anything assigned starts, from 0: the first ones, the emulators built in, always in the same
// order (1 ESPectrum, 2 CPCESP, 3 MSPX). Its place in the list, -1 for the other numbers or if it is not on the card
int numberEmulator(std::vector<Emulator> const & list, int number);

// The number keys of the menu. A digit held with a letter is the boot keys of the emulators, so a digit
// alone acts when it is let go, and only if it was pressed in the menu with no other key after it.
class NumberKeys {
public:
  // A key event; digit 1-9, or 0 for any other key. Returns the digit to act on, 0 if none.
  int key(int digit, bool down);
  // No event waiting: held is the digit down now (0 if none). A release may have been thrown away while
  // the screen was drawn. Returns the digit to act on, 0 if none.
  int idle(int held);
  // The digit down now was pressed before the menu: it does nothing until it is let go.
  void ignore(int held);

private:
  int pending = 0, ignored = 0;
};
