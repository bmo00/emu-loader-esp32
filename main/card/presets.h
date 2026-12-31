// Presets: named lists of settings of an emulator, made on the web page and written over the settings of a version
// when it is started with one (swapsettings.cpp). One file for each emulator, in the card:
//
//   [1.5] 128K in Spanish
//   set<tab>espectrum<tab>arch<tab>str<tab>128K
//   ...
//
// The head of each one has the release line it is for (the first two numbers of a version: versions.h) and its
// name; its lines are the changes of the NVS editor (nvsedit.h). Plain C++, tested on the PC (tests/).
#pragma once
#include <string>
#include <vector>

#include "nvsedit.h"

#include "catalog.h"

#define PRESETS_DIR LOADER_DIR "/presets"

static constexpr size_t PRESETS_MAX = 8192;  // of the file of an emulator
static constexpr size_t PRESET_NAME_MAX = 24;

struct Preset {
  std::string line, name;
  std::vector<NvsEdit> edits;
  bool bad;  // a line of it is not a change, or it has none: not used
};

// The file of an emulator; empty if its name cannot be one of a folder of the card
std::string presetsPath(std::string const & emulator);
// A name that can be shown and kept in loader.ini: 1 to PRESET_NAME_MAX bytes of text, without [ ] = ; nor spaces
// at its ends
bool presetNameOk(std::string const & name);
// The presets a text has. False if something in it is not a preset: text before the first head, a head that is
// wrong, two with the same line and name, or one that is bad
bool presetsParse(const char * text, size_t size, std::vector<Preset> & out);
// Those of an emulator, as the file has them (the bad ones too); none without the file or with one too big
std::vector<Preset> presetsRead(std::string const & emulator);
// Those of them that a version can use: the ones of its release line that are not bad
std::vector<Preset> presetsFor(std::string const & emulator, std::string const & version, int * bad = nullptr);
