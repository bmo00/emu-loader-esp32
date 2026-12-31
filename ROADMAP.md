# Roadmap

What is planned for later versions, and what was made from this list. Nothing here is promised: it is what looks worth
doing. An idea that is going to be made has its issue and its version, said here; how one gets there is in
[Lifecycle of a change](docs/en/lifecycle.md). What changed in each version is in the [changelog](CHANGELOG.md).

## Ideas

In no fixed order.

### Presets for each emulator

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
- **In the backup.** The copy of the settings made on the web page would hold them too.

### Commands over the serial port

No version yet: [#64](https://github.com/bmo00/emu-loader-esp32/issues/64).

The loader driven from a computer through its USB port: listing and booting versions, reading the
log and the settings, for tests without anybody at the board.

## Done

### 1.2.0

| Function | Issue | Guide |
|---|---|---|
| Backup and restore of all the settings, in one `.zip` made and taken back on the web page | [#57](https://github.com/bmo00/emu-loader-esp32/issues/57) | [Backup](docs/en/wifi.md#backup) |
| Games and ROMs sent from the web page to the folder each emulator reads | [#58](https://github.com/bmo00/emu-loader-esp32/issues/58) | [Send games](docs/en/wifi.md#send-games) |
| A video mode for each emulator, apart from the one of the menu | [#59](https://github.com/bmo00/emu-loader-esp32/issues/59) | [A video mode for each emulator](docs/en/emulator-settings.md#a-video-mode-for-each-emulator) |
| Versions hidden from the menu without deleting them | [#61](https://github.com/bmo00/emu-loader-esp32/issues/61) | [Hiding versions](docs/en/menu.md#hiding-versions) |
| All the emulators updated at once | [#67](https://github.com/bmo00/emu-loader-esp32/issues/67) | [New versions](docs/en/wifi.md#new-versions) |
| The web page in four tabs, ordered the same way in all of them | [#92](https://github.com/bmo00/emu-loader-esp32/issues/92) | [The page](docs/en/wifi.md#the-page) |

### 1.1.4

| Function | Issue | Guide |
|---|---|---|
| Each number key, 1 to 9, starts the emulator and the version chosen | [#60](https://github.com/bmo00/emu-loader-esp32/issues/60) | [Number keys](docs/en/menu.md#number-keys) |
| The options of the loader put back to their defaults | [#94](https://github.com/bmo00/emu-loader-esp32/issues/94) | [Options](docs/en/menu.md#options) |
