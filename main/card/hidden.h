// The versions left out of the menu: their ids, one a line, in a file of the card.
#pragma once
#include <string>
#include <vector>

#include "catalog.h"

#define HIDDEN_FILE LOADER_DIR "/hidden.txt"

std::vector<std::string> hiddenIds();
// Hides a version, or shows it again. False if the card could not be written
bool setHidden(std::string const & id, bool hidden);
// Marks the versions of a list (Version::hidden) with what the file says. Returns how many are hidden
int markHidden(std::vector<Emulator> const & list);
