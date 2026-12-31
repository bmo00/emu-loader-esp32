# Emu Loader ESP32

<p align="center"><img src="docs/images/logo.png" width="640" alt="Emu Loader ESP32"></p>

**English** · [Español](README.es.md) · [Home page](https://bmo00.github.io/emu-loader-esp32/)

Boot menu for ESP32 boards with VGA output and an SD card slot: Lilygo TTGO VGA32, ESPectrum, ESPectrum+,
Olimex ESP32-SBC-FabGL and RobGo-RG+ (see [Boards](docs/en/boards.md)). It runs the emulators ESPectrum
(ZX Spectrum), CPCESP (Amstrad CPC) and MSPX (MSX).

> **Independent project.** Emu Loader ESP32 is not an official product: the author of ESPectrum,
> CPCESP and MSPX neither develops nor supports it. Problems with the loader are reported in the
> [issues of this repository](https://github.com/bmo00/emu-loader-esp32/issues), not to the
> emulators.

The emulator images are kept on the SD card and selected in the menu. The loader flashes the selected image to
the board, restores its last settings and starts it. The reset button, or switching the board on again, returns
to the menu.

- **No need to remove the card:** images are sent over WiFi from a browser or downloaded from GitHub.
- **Input devices:** keyboard (PS/2, ZX Spectrum or Bluetooth), DB9 joysticks and Bluetooth pads.

<img src="docs/images/menu-cards.png" width="480" alt="Main menu">

The menu has four views and six themes: see [Appearance](docs/en/menu.md#appearance).

## Getting started
1. **Install the loader** with the [web installer](https://bmo00.github.io/emu-loader-esp32/install/) (Chrome,
   Edge or Opera on a computer, with a USB cable) or with esptool. A backup of the board is recommended first:
   see [Installation](docs/en/installation.md).
2. **Insert an SD card** (FAT32), which can be empty: the loader creates `loader.ini` and its folders. The
   emulator images are copied to `/.loader/firmwares/espectrum`, `cpcesp` or `mspx`, or downloaded over WiFi
   (W key).
3. **Switch the board on.** The loader tries the video modes one by one; press Enter to confirm the mode when the
   picture is displayed correctly. The language and the emulator are selected next.

## Features
Complete list of the functions of the loader, by subject. Each title links to the page that describes them.

### [Menu](docs/en/menu.md)
- Four views (cards, minimal, list and carousel) and six themes (Graphite, Night, Greys, Spectrum, Amstrad and
  MSX).
- Five languages: English, Spanish, Portuguese, Italian and French, selected by their flag on the first start.
- One card per emulator, with its logo, the number of versions and the computers it emulates.
- Number keys: 1 to 9 start directly the emulator and version chosen for each one.
- Automatic start of the emulator loaded, or of a fixed version, after a configurable time.
- The last version started of each emulator is remembered.
- Filter by type: release, release candidate, prerelease, beta or alpha.
- On-screen help: keys, buttons of each type of pad and meaning of the marks.
- The instructions on each screen match the last device used (keyboard, joystick or pad).
- Options grouped by section, with a description of each one, and a screen saver.
- All the options can be reset to their defaults, without touching the images or the settings of the emulators.

### [Emulators and versions](docs/en/sd-card.md#emulator-images)
- ESPectrum, CPCESP and MSPX. The number of versions is limited only by the capacity of the card.
- Up to 32 additional emulators, each configured with a [line in `loader.ini`](docs/en/extra-emulators.md): name,
  system, models, repository and logo. More than twenty are ready to copy, such as ESPeccy, C64, Apple II or PC/XT.
- `.bin` images, `.upg` update files and `.zip` files with one or several images, with no need to unzip them.
- Subfolders up to three levels deep, and versions sorted by date of publication.
- Only the flash sectors that differ are written, and the result is verified. The version already loaded on the
  board starts without flashing.
- On boards with 16 MB of flash, [several emulators flashed at once](docs/en/menu.md#flash-slots): changing from one to
  another does not flash again.

### [Image identification](docs/en/menu.md#fingerprints-and-origin)
- Each image is identified by its contents (SHA-256), regardless of the file name, against a list of more than
  180 versions, extra emulators included.
- The actual version, date, type and origin (GitHub, Patreon or web) are shown, and whether the file is the
  official one.
- The requirements of each image are detected: PSRAM, ESPectrum+ keyboard, Bluetooth and old partitions.
- Images not compatible with the board are marked and are not flashed.
- The list of known images is updated over WiFi.

### [Settings of the emulators](docs/en/emulator-settings.md)
- Each version keeps its own settings, saved to the card when another is loaded and restored when it is used again.
- Copies are verified, and the previous one is kept in case one is damaged.
- A new version can inherit the settings of the previous one.
- The settings of a version can be deleted from the menu.

**[Integrations](docs/en/emulator-settings.md#integrations)**: settings that the loader can establish in ESPectrum,
CPCESP and MSPX before starting them, in the versions that have each option (not in the extra emulators):

- video mode of the menu, and composite sync for SCART;
- board model and PSRAM;
- DB9 adapter or PS/2 mouse detected;
- Bluetooth devices, already assigned (ESPectrum 1.5 and MSPX 0.1);
- removal of the start message;
- deactivation of the reset button, for boards that restart continuously.

### [Boards](docs/en/boards.md)
- Automatic detection of the Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL and RobGo-RG+.
- A single program for boards with and without PSRAM.
- Correction of the voltage of the flash and the PSRAM when the card causes a start at 1.8 V, which made the PSRAM
  unavailable.
- Audio outputs muted in the menu.

### [Video](docs/en/menu.md#video-modes)
- Ten modes: VGA at 60 and 50 Hz, and CRT at 15 kHz for television sets.
- Automatic search on the first start, with the mode confirmed by pressing Enter.
- If a mode selected in the menu is not confirmed, the previous one is restored.
- Selection of the mode with keys held at power on, without seeing the picture, and boot keys of each emulator
  available in the menu.
- Adjustment of the picture position and composite sync for CRT.

### [Keyboards, joysticks and mice](docs/en/controllers.md)
- PS/2 keyboard and ZX Spectrum keyboard of the ESPectrum and RobGo-RG+ boards, usable at the same time.
- DB9 joysticks through an adapter (ESPjoy, PowaJoy,
  PS2x2Pico-Joysticks): Atari and Mega Drive with 3 or 6 buttons, up to two at once.
- PS/2 mouse, enabled in the emulator.
- Keyboards and mice can be connected and disconnected with the board on, with a mark for each device detected.
- Full operation of the menu with a joystick or a pad, including an on-screen keyboard for the WiFi password.

### [Bluetooth](docs/en/controllers.md#bluetooth)
- Pads for Xbox, DualShock, DualSense, Switch, Wii, Wii U, 8BitDo and others, classic and BLE, plus a keyboard.
- Up to 4 paired devices, with their status and battery level. On connection, the pad vibrates and shows its
  number.
- The numbering of the pads is fixed, regardless of the order in which they are switched on.
- A single pairing for the loader and the emulators with Bluetooth, in both directions (boards with PSRAM).
- Pairing of mice for ESPectrum 1.5.
- In the menu, Bluetooth is also available on boards without PSRAM, if the card has few emulators
  ([what each board can do](docs/en/boards.md#what-each-board-can-do)).

### [WiFi](docs/en/wifi.md)
- Connection to the local network, hidden networks included, or creation of its own when none is available.
- Web page for phones and computers at `http://esp32loader.local`, with a QR code to open it.
- **Images:** upload (also by dragging the files), download, rename, move and delete, even inside a zip.
- Identification of the images before they are sent, and verification on the card when received.
- **Start from the page:** start a version, or flash it without leaving the WiFi mode.
- **[Custom ROMs](docs/en/emulator-settings.md#custom-roms) of ESPectrum**, 48K, 128K and TK, also from the menu.
- **Logos:** any picture can be used as the logo of an emulator; the page converts it.
- **Settings:** those of the loader, grouped by section.
- [FTP server](docs/en/wifi.md#ftp), optional, for the files of the card from programs such as FileZilla.

### [Online downloads](docs/en/wifi.md#news)
- Search for new versions of the emulators and of the loader on GitHub and in the official web installers.
- Direct download to the card, from the page or from the board, of one version or of all the new ones.
- Verification of GitHub downloads by SHA-256.
- Status of each version (new, on the card or installed) and its compatibility with the board.
- Test versions, optionally.
- With an empty card, the latest versions of ESPectrum and CPCESP are offered.

### [SD card](docs/en/sd-card.md)
- Only an empty FAT32 card is required: the loader creates its folders and `loader.ini`.
- [Explorer of the whole card](docs/en/wifi.md#sd-card) on the web page: upload, download, create folders, rename,
  move and delete.
- The emulators compatible with each game or program are shown.
- All settings are in [`loader.ini`](docs/en/loader-ini.md), a commented text file that can be edited on a
  computer.
- Configurable card speed.

### [NVS explorer](docs/en/wifi.md#nvs-explorer)
- View of the settings each emulator keeps in the flash, and of the copy of each version.
- Comparison of two versions, showing only the differences.
- Editing of values: change, add and delete, with undo for the emulator loaded.

### [Diagnosis](docs/en/wifi.md#diagnosis)
- Real-time panel with the memory, the PSRAM, the load of each core and the stack of the tasks, in the menu, the
  WiFi mode and the web page.
- Screenshots of any screen with Print Screen or a pad button, viewed and downloaded on the page.
- Log on the card, which can be read, downloaded or cleared from the page.
- After a fault, the loader restarts and keeps the information needed for a report on GitHub.
- Debug files in every release, and `SHA256SUMS` to verify the downloads.

### [Installation and updates](docs/en/installation.md)
- Web installer over USB, in five languages, with backup and restore of the whole board.
- Updates over WiFi, from GitHub or from a file, or with `update.bin` on the card.
- A power failure during an update does not leave the board without a loader, and a new version that does not start
  is discarded.
- When finished, the emulator that was loaded is restored with its settings.

## Documentation
**User guide**

| Page | Contents |
|---|---|
| [Installation](docs/en/installation.md) | installing, updating, restoring a backup, the files of a release |
| [SD card](docs/en/sd-card.md) | contents of the card, the kinds of image (`.bin`, `.zip`, `.upg`), what can run, the files each emulator reads |
| [Menu and video modes](docs/en/menu.md) | keys, on-screen information, fingerprints, selection of the video mode |
| [Keyboards and controllers](docs/en/controllers.md) | PS/2 and ZX keyboards, DB9 joysticks, Bluetooth pads and keyboards |
| [Boards and GPIO](docs/en/boards.md) | the boards recognised, the pins each one uses |
| [Emulator keyboards](docs/en/keyboards.md) | what each PC key does in ESPectrum, CPCESP and MSPX |
| [WiFi mode and web page](docs/en/wifi.md) | managing the card from a browser: images, games, flashing, updates, versions from GitHub |
| [Settings](docs/en/loader-ini.md) | every setting: what it does, its values, where it is changed |
| [Extra emulators](docs/en/extra-emulators.md) | other emulators for the same boards, with their line for `loader.ini` and a logo |

**Further information**

| Page | Contents |
|---|---|
| [Emulator settings](docs/en/emulator-settings.md) | how the settings of each version are kept, and what the loader writes into them |
| [How the loader works](docs/en/technical.md) | flash layout, flashing, updates, fingerprints, Bluetooth pairings, memory, web API |
| [Building](docs/en/building.md) | building, patches, tests, tools |
| [Commands over the serial port](docs/en/serial.md) | the loader used from a computer through the USB port, for automatic tests |
| [Lifecycle of a change](docs/en/lifecycle.md) | every phase from an idea to a version, the statuses and the data of an issue |
| [Releases](docs/en/releases.md) | how a version is prepared, numbered and published |
| [Contributing](CONTRIBUTING.md) | from an issue to a version, branches, commits and pull requests |
| [Changes](CHANGELOG.md) | what changed in each version of the loader |
| [Roadmap](ROADMAP.md) | ideas for later versions |
| History of the emulators: [ESPectrum](docs/changelogs/espectrum.md), [CPCESP](docs/changelogs/cpcesp.md), [MSPX](docs/changelogs/mspx.md) | the notes of every version the loader knows, from GitHub and Patreon |

## Limitations
- The program of an emulator can take at most 1920 KB, and ESPectrum 1.0 rc1 and earlier cannot run
  ([What can run](docs/en/boards.md#what-can-run)).
- The emulators cannot update themselves from their own menus: add the new image to the card, from
  the web page or from GitHub.
- ESPectrum cannot flash a custom ROM from its menu either (_Problem flashing ROM. Code = 261_): the
  [menu of the loader](docs/en/emulator-settings.md#custom-roms) does it. Both need a second copy of the
  emulator in the flash, and [the loader takes that room](docs/en/technical.md#flash-layout).
- Updating the loader over WiFi flashes the emulator loaded again the next time it is booted.
- WiFi works on 2.4 GHz networks only.
- Bluetooth remembers 4 devices. With WiFi on it only works on boards with PSRAM and an ESP32 of revision 3, such as the
  ESPectrum+ ([what each board can do](docs/en/boards.md#what-each-board-can-do)).

## Licenses
This project is licensed under the GNU General Public License version 3 ([`LICENSE`](LICENSE)).

Software built into the firmware:

| Component | Use | License |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf) 4.4.8 | framework; `bootloader_components/main` is based on its bootloader | Apache 2.0 |
| [FabGL](https://github.com/fdivitto/FabGL) (commit 484eeac) | VGA output, fonts, PS/2 keyboard; patched by `patches/fabgl-*.patch` | GPL v3 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) 2.0.17 | needed by FabGL | LGPL 2.1 |
| [Bluepad32](https://github.com/ricardoquesada/bluepad32) 4.2.0 | Bluetooth pads and keyboards; patched by `patches/bluepad32-*.patch` | Apache 2.0 |
| [BTstack](https://github.com/bluekitchen/btstack) 1.6.2 (the one Bluepad32 4.2.0 brings) | Bluetooth host; patched by `patches/btstack-*.patch` | BlueKitchen license: free for personal, non-commercial use |
| mbedTLS, lwIP, FatFs, wpa_supplicant, mDNS, esp_http_server (in ESP-IDF) | TLS support, network stack, card file system, WiFi, `.local` name, web server | Apache 2.0, BSD 3-clause, FatFs (BSD style), BSD, Apache 2.0, Apache 2.0 |
| tinfl / miniz (the copy in ESP-IDF's esptool) | inflate of zip entries | MIT |

BTstack may only be redistributed for personal benefit and not for any commercial purpose (its
[license](https://github.com/bluekitchen/btstack/blob/master/LICENSE)); that applies to the binaries
of this project too, on top of the GPL.

Code written after other projects:

| Source | What | License |
|---|---|---|
| [ESPectrum](https://github.com/EremusOne/ZX-ESPectrum-IDF) | board detection, reading the ZX Spectrum membrane (shift register and MCP23017), SD card clock setting | GPL v3 |
| CPCESP, ESPectrum and MSPX images | video mode tables, NVS namespaces and keys (read from the official images, `tools/video_modes.py`) | facts about the images; the images are not included |

The tools used to build, test and make the screenshots, with their licenses, are in
[docs/en/building.md](docs/en/building.md#tools).

Artwork: the logos of ESPectrum, CPCESP and MSPX are downloaded from their web by
`tools/make_assets.js` when building, and used with the permission of their author; they belong to
him and appear in this repository only in the screenshots of `docs/images`. The
flags are drawn by the same script. The firmware fingerprint database
(`tools/firmware.db`) holds SHA-256 digests of the emulator images, not the images.

## Thanks
To Eremus, author of ESPectrum, CPCESP and MSPX: this loader only exists because of his work. And to
everyone who helped build them, the patrons, donors, beta testers and the RetroESPMachine community.

Emulator images are not included.

