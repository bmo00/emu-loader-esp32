# Roadmap

Ideas for later versions, in no fixed order after the first one. Nothing here is promised: it is what
looks worth doing. An idea that is going to be made has its issue and its version, said here; how one gets there is
in [Lifecycle of a change](docs/en/lifecycle.md). What changed in each version is in the [changelog](CHANGELOG.md).

## 1. Presets for each emulator

No version yet: [#65](https://github.com/bmo00/emu-loader-esp32/issues/65).

Named copies of the settings of an emulator, kept at hand: "48K on a CRT", "128K with DivMMC",
"Pentagon"... Today each version keeps one set of settings (its NVS partition, saved to the card when
another version is flashed); a preset is one more of those sets, chosen when the emulator is booted.

- **Where they live.** `/.loader/settings/<emulator>/presets/<name>/nvs.bin`, next to the settings
  of each version, with the same checks (two copies, read back after writing).
- **Made on the web page.** From the settings the emulator has now ("save as a preset"), or from a
  copy changed in the NVS explorer. Renamed, duplicated and deleted there too.
- **Used in the menu.** A key on the selected version opens the list of presets of its emulator;
  Enter boots with the one chosen. One of them can be the default of the emulator, and the auto boot
  uses it.
- **What the emulator changes while it runs** goes back to the settings of its version, as today, not
  into the preset: a preset stays as it was made until it is saved again.
- **Which versions take them.** Those of the same release line (1.5.x), as the settings offered to a
  new version: an emulator reads the settings of the versions before it, not those of a later one.
- **What the loader writes before booting** (video mode, DB9 adapter, Bluetooth pads) is written
  over the preset as over any other settings.

## 2. Backup and restore of the settings

Planned for 1.2.0, without the presets: [#57](https://github.com/bmo00/emu-loader-esp32/issues/57).

`loader.ini`, the settings of every version and the presets, in one `.zip` made and taken back on
the web page: to move to another card, or to go back after trying things.

## 3. A video mode for each emulator

Planned for 1.3.0: [#59](https://github.com/bmo00/emu-loader-esp32/issues/59).

The emulators start in the video mode of the menu (_Same video in the emulators_). An
emulator could have its own: one on the VGA monitor at 60 Hz, another in a CRT mode.

## 4. Hidden versions

Planned for 1.3.0: [#61](https://github.com/bmo00/emu-loader-esp32/issues/61).

Hide the versions that are kept on the card but not used, so the lists stay short.

## 5. The notes of each version, on the screen and on the web page

No version yet: [#62](https://github.com/bmo00/emu-loader-esp32/issues/62).

The histories of the emulators are in the repository ([ESPectrum](docs/changelogs/espectrum.md),
[CPCESP](docs/changelogs/cpcesp.md), [MSPX](docs/changelogs/mspx.md)). What a version brought could
be read next to it, in the menu and before downloading it.

## 6. Games from the web page

Planned for 1.2.0: [#58](https://github.com/bmo00/emu-loader-esp32/issues/58).

Tapes, disks, cartridges and ROMs sent from the page to the folder each emulator reads, dropping them
on the page: the SD card explorer already says which emulator reads each file.

## 7. Buttons of the pads, as the user wants them

No version yet: [#63](https://github.com/bmo00/emu-loader-esp32/issues/63).

The buttons of joysticks and pads are fixed in the menu (A boots, B goes back, START opens the
options). A screen to change them.

## 8. Commands over the serial port

No version yet: [#64](https://github.com/bmo00/emu-loader-esp32/issues/64).

The loader driven from a computer through its USB port: listing and booting versions, reading the
log and the settings, for tests without anybody at the board.
