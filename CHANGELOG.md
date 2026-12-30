# Changelog

## [1.1.4] - 2026-12-30

### Features

- Each number key, 1 to 9, can start the emulator and the version you choose, on the board or on the web page
  ([#60](https://github.com/bmo00/emu-loader-esp32/issues/60)).
- Options > System can put every option of the loader back to its default, without touching the images or the settings
  of the emulators ([#94](https://github.com/bmo00/emu-loader-esp32/issues/94)).

### Changes

- Changing the video mode no longer releases the memory of the picture, which could leave lines out without PSRAM
  ([#55](https://github.com/bmo00/emu-loader-esp32/issues/55)).
- The screens are drawn faster, and the loader takes less space
  ([#54](https://github.com/bmo00/emu-loader-esp32/issues/54)).
- ESPectrum 1.5.1 rc1 is recognised ([#93](https://github.com/bmo00/emu-loader-esp32/issues/93)).

### Fixes

- The Bluetooth devices paired in the loader also reach ESPectrum 1.5.1, and those paired there come back
  ([#103](https://github.com/bmo00/emu-loader-esp32/issues/103)).

## [1.1.3] - 2026-12-29

### Features

- The search for versions says how many minutes are left when the limit of GitHub is reached
  ([#51](https://github.com/bmo00/emu-loader-esp32/issues/51)).

### Fixes

- The transfers of the web page wait for a moment when the memory is short, instead of failing
  ([#40](https://github.com/bmo00/emu-loader-esp32/issues/40)). On boards without PSRAM, a download from GitHub no
  longer restarts the board when the memory runs out, nor is it cut by another tab of the page.
- Security: the web page only answers to the address of the board or to a local name, so that a web site visited
  meanwhile cannot read the card or give it orders ([#89](https://github.com/bmo00/emu-loader-esp32/issues/89)). A
  board opened by a name of your own domain has to be opened by its address or by `esp32loader.local`.
- A WiFi password that is too long no longer looks lost: it is read back from the flash as it was written
  ([#39](https://github.com/bmo00/emu-loader-esp32/issues/39)).
- The web page always downloads the version chosen, also when the list of versions changed meanwhile
  ([#41](https://github.com/bmo00/emu-loader-esp32/issues/41)).
- What a power cut leaves of an upload is deleted from any folder of the card the next time the WiFi mode opens
  ([#42](https://github.com/bmo00/emu-loader-esp32/issues/42)).
- A card that fills up during an upload is no longer mounted again, which cut the transfers over FTP
  ([#43](https://github.com/bmo00/emu-loader-esp32/issues/43)).
- W says why the WiFi mode does not open when `loader.ini` cannot be used, and reads it again once corrected
  ([#44](https://github.com/bmo00/emu-loader-esp32/issues/44)).
- The logos, the cards and the table of versions no longer blink when passing the emulators quickly, in any view of
  the menu ([#84](https://github.com/bmo00/emu-loader-esp32/issues/84)).
- A setting of `loader.ini` that should be a number and is not is ignored, instead of being read as 0
  ([#45](https://github.com/bmo00/emu-loader-esp32/issues/45)).
- A damaged zip replaced by a good one with the same name is read again
  ([#46](https://github.com/bmo00/emu-loader-esp32/issues/46)).
- Versions such as 1.2 and 1.2.0 are taken as the same ([#47](https://github.com/bmo00/emu-loader-esp32/issues/47)).
- The error shown when a flash slot cannot be emptied stays on the screen long enough to be read
  ([#48](https://github.com/bmo00/emu-loader-esp32/issues/48)).
- `loader.log` no longer grows without limit when the old log cannot be replaced
  ([#49](https://github.com/bmo00/emu-loader-esp32/issues/49)).
- Many pending changes in the settings of an emulator no longer leave a board without PSRAM short of memory
  ([#50](https://github.com/bmo00/emu-loader-esp32/issues/50)).

## [1.1.2] - 2026-12-29

- Downloads from GitHub that are cut go on by themselves where they were.
- Boards without PSRAM: the search for new versions and the downloads work in every video mode, with less memory.
- CPCESP 1.0 is recognised and its new versions are searched for in its new repository; the settings the loader
  writes for it are no longer lost on its first start.
- New keys in the menu: R opens the custom ROMs, S the flash slots, C the thanks and X the diagnosis panel.
- A damaged card, zip, image or `loader.ini` no longer blocks the board or restarts it over and over.
- `loader.ini` also accepts `yes`/`no` and `on`/`off`, and spaces around the `=`.
- The WiFi screen shows the addresses for the browser and for FTP apart, and the web page takes less space.
- Composite sync is off and greyed in the VGA modes, and other stability and performance improvements.

## [1.1.1] - 2026-12-28

### Improvements

- The space of the card at the foot of the screens says that it is the free one, and its icon empties as the card fills.
- The search for new versions asks GitHub about every emulator through a single connection: it takes much less time.
- The web page sends its answers in whole packets instead of many small ones.

### Fixes

- Boards without PSRAM: the search for new versions and the downloads from GitHub failed, and could restart the board
  or leave it out of the network, for lack of memory.
- Boards without PSRAM: the list of files of the web page could restart the board when an emulator had many versions.
- A download cut before its end is told as such, and not as a wrong checksum.
- When the card did not answer for a moment, the loader started with the default settings and saved them over those of
  `loader.ini`: the network, the language or the video mode were lost.
- CRT video modes: a strip of the background was left at one side of the title bar and of the bottom bar.
- Night, Amstrad and MSX themes: the percentage of the progress, the answers of the questions and the marks at the foot
  had the colour of the background behind them, and not the one of the panel they are on.

## [1.1.0] - 2026-12-28

### Features

- Several emulators flashed at once on boards with 16 MB of flash, such as the ESPectrum+: changing from one to
  another does not flash again. The loader offers it at its first start and makes the slots without a USB cable.
  Options > System shows them, and there they are started, filled or emptied; the web page shows them too. Extra
  emulators of up to 4544 KB fit. **Afterwards, versions up to 1.0.9 can only be installed over USB.**
- Faster start: the menu opens in about 2 seconds after power on in an ESPectrum+ (almost 7 before), and an emulator
  already flashed starts in 2.5 to 5 seconds.
- WiFi as one more screen of the menu, with no restart and with the Bluetooth pads connected, on boards with PSRAM
  and a chip of revision 3. There it can also be on while the menu is open (*WiFi on in the menu*, off by default).
- An *Integrations* section in the options, with what the loader sets up in ESPectrum, CPCESP and MSPX. New there: the
  audio input for tapes, and whether the emulator listens to it from the start.
- Up to 32 extra emulators (16 before), with new logos, and their published versions recognised by their fingerprint.
- The buttons of a Bluetooth pad are named as on it: Xbox, Nintendo, 8BitDo and PlayStation 3, 4 and 5. Not tested
  on Xbox and PlayStation 5 pads yet.
- Board information with I: chip, memory, flash, card, network, inputs and Bluetooth devices. It takes the place of the
  table shown at the start, and the menu now opens directly.
- The list view has two columns, emulators and versions, and the arrows move in the one in use.
- The web page says which versions of each emulator run on the board, and why the others do not.
- The free space of the card, at the foot of the menu.

### Changes

- The menu shows only four keys: Enter, O, W and F1. V, F, B and I still work, and what they open is in the options too.
  R, X and C are gone from it: the custom ROMs are in *Integrations*, and the diagnosis panel and the thanks screen in
  the new section *System*. The number of the version is in amber when a filter hides some.
- On Nintendo and 8BitDo pads the letter counts, not the place: A, on the right, boots a version, and B, below, goes back.
  Until now it was the other way round.
- B on a pad does nothing in the menu; it opened the video modes, which are in the options.
- Uploads from the web page go in pieces that are checked one by one, with their real progress.
- Downloads from GitHub are written to the card in bigger pieces, and take less.
- The automatic search of the video mode tries first the usual one of a VGA monitor, a CRT and an HDMI converter, 4
  seconds each.
- The web installer offers the latest three versions.
- The versions found, on the screen of the board: *pre* after a prerelease, and not an asterisk.

### Fixes

- The web page only obeys itself: a page of another site, open in a browser of the same network, could ask the loader to
  delete files or to flash an image.
- Boards without PSRAM: the loader does not start Bluetooth, nor search on GitHub, when there is no memory for it. It
  waited for nothing, or restarted. The web page answers that the board is short of memory instead of restarting it.
- A fault while the loader starts comes back to the loader, and not to the emulator at every power on.
- Settings copied from an ESPectrum+ to another board no longer leave the emulators without the card.
- The loader reads the second PS/2 port of the RobGo-RG+, which is on other pins, and that of the Olimex. Not tested on
  those two boards yet.
- A new version of the loader was not offered when WiFi was opened if the network was lost during the search: it is
  tried up to three times.
- A new version of the loader is installed with no search for versions going on at the same time.
- The folder `/.loader` could be changed, and deleted, from the explorer of the page and by FTP under the other names
  the card knows it by (`.loader.`, `LOADER~1`).
- Boards without PSRAM: the explorer of the page restarted the board in a folder with thousands of files, and so did a
  zip with thousands of entries.
- A zip made to deceive, a download redirected out of HTTPS, a search of versions asked for twice at once and a
  screenshot deleted while listing them no longer end in a restart or in wrong data.

## [1.0.9] - 2026-12-23

### Features

- FTP server in the WiFi mode, for programs such as FileZilla or WinSCP. Off by default: it is turned on in the
  options of the menu, on the web page or with `ftp=1` in `loader.ini`. It is anonymous unless a user and a
  password are set, in the options or on the page.
- Custom ROMs of ESPectrum, 48K, 128K and TK: chosen on the card with R in the menu, in the options or on the
  web page. The loader puts them into any version from 1.0.4 on as it flashes it; ESPectrum cannot do it
  itself with the loader (_Problem flashing ROM. Code = 261_). A 128K ROM of 16 KB is completed with the 48 BASIC, which
  is taken from an image of ESPectrum on the card.
- The whole name of the selected version is shown in the menu: one that does not fit scrolls, and in the rows a
  long name loses its middle and not its end. The custom ROMs do the same.
- Clearer options: up and down stay in the sections or in the options of one, left and right go from one side to
  the other, and Enter or fire changes the option. The position of the picture is set with the four arrows.
- The options have clearer names, and the box under them says what each one does instead of repeating its
  name. The web page uses the same names.

### Changes

- The web page opens folders with many files, and sends and receives files, faster.
- The program was made 62 KB smaller, more than what the new features take, and the WiFi mode needs a little less
  memory.
- Turning Bluetooth on or off asks before the loader restarts to apply it.

### Fixes

- Names of files with accents or in other alphabets are right on the screen, on the web page and inside old
  zips. What the fonts of the screen lack is written with the nearest letter, and Russian and Ukrainian in
  Latin letters.
- Images with names of more than some 53 letters are in the menu: they were left out without a word. The web
  page and the FTP server take names of up to 248 bytes.
- The notice of a new version of the loader fits on the screen.
- A Bluetooth keyboard writes the signs of the keys with Shift.
- The menu opens on boards that restart by themselves while they are switched on; the emulator started instead.
  The bootloader changes, which only a USB install writes, not an update from the board.

## [1.0.8] - 2026-12-22

### Changes

- The WiFi password, and the one of the own network of the board, are kept in the flash of the board and no
  longer in `loader.ini`, where anyone with the card or the web page could read them. The first start moves
  the ones already there. They can still be written in `loader.ini`, and then they stay in it.

## [1.0.7] - 2026-12-22

### Changes

- The web page of the board has the colours of the menu: black, grey lines, cyan titles and blue for what is
  selected, with the logo of the loader.
- Clearer and more formal texts on the screens and on the web page of the board, in the five languages.
- The documentation has the same tone, in English and Spanish.

## [1.0.6] - 2026-12-22

### Changes

- Changing emulator takes less time: the card is read in whole blocks, not sector by sector, and the image
  flashed is no longer checked twice. The fingerprints of new images, the check of the copies and the
  downloads from the web page use the same reading.
- An image inside a zip is unzipped once, not twice, from the second time it is flashed.

## [1.0.5] - 2026-12-21

### Changes

- Number keys in the menu: 1 to 9 boot at once the emulator of that card, in the order of the cards,
  flashing it if it is not the one on the board. The version is the one of `default=` if it is of that
  emulator, else the one loaded, else the last one booted. A digit held with a letter is still one of
  the boot keys of the emulator, and the digits held at power on still choose the video mode.
- The documentation is easier to read: shorter sentences, steps and tables, in English and Spanish. It also
  says now that the emulators cannot use Bluetooth on boards without PSRAM.

## [1.0.4] - 2026-12-16

### Changes

- The logo of ESPectrum without its black margins: a quarter larger in the menu, easier to read on a CRT.
- The mark of the versions published on the web of the emulators is the icon of that web.
- The marks of the PS/2 keyboard and mouse are grey, as the one of the ZX Spectrum keyboard. The
  Bluetooth ones stay blue.

## [1.0.3] - 2026-12-16

### Changes

- References to zxespectrum.speccy.org removed: the emulators have a new web, and the MSPX installer is
  looked for there.
- The web installers of the emulators (`web_espectrum`, `web_cpcesp`, `web_mspx`) are always the official
  ones: at start-up the loader corrects the addresses of `loader.ini` that are others. An empty one still
  turns its search off.
- The menu shows the official logo of MSPX.

### Fixes

- The search of versions finds MSPX again: the address it used is gone.
- MSPX "0.1 alpha", as its web names it, is known to be the 0.1.alpha of the list of known images and of
  the files on the card.

## [1.0.2] - 2026-12-13

### Fixes

- Boards without PSRAM: downloads from GitHub after a full search of versions failed with 0x7002
  (the TLS handshake ran out of internal RAM). The list of versions keeps only the room it needs, and
  the name on the network (mDNS) is off while a download runs; the log says the host of a failed
  connection.
- No more noise in the speaker while Bluetooth, WiFi or the flash are busy: the audio outputs (GPIO 25,
  and GPIO 26 on the ESPectrum+) were left floating; they are now held silent from the start.
- Bluetooth looks for devices only for a minute at the start, a minute after one leaves and while
  pairing, not all the time (classic pads come back by themselves; a BLE one turned on later, from the
  Bluetooth screen).

## [1.0.1] - 2026-12-12

### Changes

- The menu starts in the cards view (`menu=cards`).
- New minimal view (`menu=minimal`): the cards without "Select an emulator" and without the keys,
  with taller cards and version box; the foot with the board and the devices found stays.
- List view: the rows of the versions show the name (up to 14 characters), the kind and the date;
  the line under the table shows the position on the left and, centred, the origin and fingerprint
  marks, the whole name and "loaded" in green. No arrows under the column of emulators.
- The help link of the options reads "Show the help".

### Fixes

- The screen saver no longer starts right after coming back from the options or another screen.
- Less flicker in the list and the carousel: only the rows that change are drawn again.
- The help link of the options opens the help screen.
- WiFi mode: while a file is received, written to the card or a new loader is installed, the keys
  that leave the screen (Esc, F12, Ctrl+Alt+Delete, U, N and their pad buttons) do nothing.

## [1.0.0] - 2026-12-12

First release of Emu Loader ESP32: a boot menu for ESP32 boards with VGA and an SD card slot. It is
built around the ESP32 emulators of Eremus (ESPectrum, CPCESP and MSPX), which it knows natively, and
it leaves room for emulators by other authors. Installed once over USB, from the web installer or with
esptool; later versions install themselves.

### Features

**Emulator images**

- Several versions of each emulator on the SD card, in subfolders, under any name: each image is
  recognised by its fingerprint.
- `.bin` images, `.upg` update files and `.zip` files with one or several images.
- Flashing that only writes the sectors that change.
- Versions in the order they were published, and filtered by kind: release, release candidate,
  prerelease, beta, alpha.
- Up to 16 extra emulators described in `loader.ini` (name, system, computers, GitHub repository,
  files of its releases and web installer); they run from the menu like the others, with their
  settings kept, though the loader writes none of them.

**Fingerprints**

- Every image recognised by its SHA-256 (computed by the SHA accelerator) against a list of more than
  150 known images of ESPectrum, CPCESP and MSPX: real version, kind, date, where it is published and
  whether it is a confirmed copy.
- What an image needs, read in the image: PSRAM, the ESPectrum+ keyboard, Bluetooth, SPIFFS, DB9
  adapter, reset button.
- Images that cannot run on the board are marked and not flashed (old partitions, PSRAM, size).

**Settings of the emulators**

- The settings of each version saved to the card and restored when it runs again, checked, with a
  previous copy.
- The settings of the last version of the same emulator offered to a new one.
- Settings written before booting: the video mode of the menu (with composite sync for SCART), the
  DB9 adapter or the PS/2 mouse found, the Bluetooth pairings, the start message turned off and the
  hardware reset button turned off once (for boards that restart again and again).
- The board and its PSRAM told to the emulators, as they find them at their first start (ESPectrum,
  CPCESP, MSPX): they start with the right picture and keyboard without their start message, and do
  not ask for the board.
- _Scan on boot_ turned on in the emulators that have it when they get a Bluetooth pad.
- MSPX on ESPectrum boards: a warning that it does not read their ZX keyboard, unless a PS/2 or
  Bluetooth keyboard is ready for it.
- ESPectrum before 1.4.11 in a CRT mode: a reminder to press 3+Q as it starts, as it may read keys
  of a ZX keyboard that is not there and go back to VGA.

**Menu**

- 320x240 menu in English, Spanish, Portuguese, Italian and French; the language is chosen by its
  flag on the first start.
- Three views of the menu: a list (the emulators in a column and a table of their versions, with
  where each one is published, its fingerprint, its kind and its date), a carousel and three cards
  side by side. With no images on the card, the menu says where to copy them and the WiFi mode still
  works.
- Six themes: Graphite (the default), Night, Greys, Spectrum, Amstrad and MSX; every screen, the
  progress bars, the screen saver and the thanks screen follow the one chosen.
- Ten video modes (VGA 60 and 50 Hz, CRT 15 kHz), automatic search and keys held at power on;
  composite sync for SCART in the CRT modes.
- Board detection: Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL, RobGo-RG+.
- Options by section (General, Appearance, Video, Emulators, Bluetooth, Updates), with what the
  selected one does under them.
- Help in sections: keys, the buttons of each kind of pad, the marks of the foot and those of the
  versions.
- Auto boot, screen saver, screenshots and a thanks screen.
- Every screen names the keys of the device used last: keyboard, ZX membrane, DB9 joystick or
  Bluetooth pad.
- A start-up screen that says what it is doing.
- X: a diagnosis panel with the internal memory, the PSRAM, the load of each core and the tasks
  shortest of stack; also in the WiFi mode and on the web page.
- Logos of the emulators on the card (`/.loader/logos`), from any image on the web page or with
  `tools/make_logo.py`; they also replace the logos built in.
- Every setting in `loader.ini`, by section, with its default and meaning; the loader writes it, with its
  folders, on an empty card.

**Controllers**

- PS/2 keyboard and the ZX Spectrum membrane.
- Bluetooth pads and keyboards, with or without PSRAM: pairing, battery, rumble, and pairings shared
  with the emulators that have Bluetooth (ESPectrum 1.5, MSPX 0.1), with their Bluetooth turned on;
  Wii and Wii U pads too.
- Mice for the emulators: a PS/2 mouse is turned on in ESPectrum (Kempston) and CPCESP (AMX) when
  they are booted, and a Bluetooth mouse can be paired for ESPectrum 1.5.
- Pads numbered by pairing order, whatever order they are switched on in; the joystick slots of the
  emulators follow it.
- DB9 joysticks through a DB9 adapter: Mega Drive pads, and joysticks of Atari type with their own
  buttons (fire 2 held with a direction does what the other buttons do).
- The buttons of the pads by screen: the menu, the WiFi mode and the rest.
- A mark at the foot of the menu for each keyboard, mouse and joystick found, by its kind; keyboards
  and mice can be plugged in and out while the loader runs.

**WiFi mode and web page**

- A web page for phones and computers at `http://esp32loader.local`, on a network or on the own
  network of the board; a QR code on the screen opens it, or joins the own network.
- A keyboard on the screen for the name and the password of a network: a board with a joystick or
  pad alone can join one.
- Emulator images: upload (recognised before they are sent), download, rename, move, delete and zip
  contents; boot or flash a version from the page.
- New versions of the loader and the emulators found on GitHub and in the web installers of the
  emulators (ESPectrum 1.5, CPCESP 1.0), downloaded over HTTPS and checked; each one says whether it
  suits the board (PSRAM, keyboard, partitions) before it is downloaded.
- The search on the screen of the board: one line for each emulator with its sources, how far it is,
  and at the end what each one found.
- The list of known images updates itself at each search (`db_update`).
- A newer loader looked for when the WiFi mode starts (quick) and offered on the screen and at the
  top of the page.
- A card without emulators: the latest versions of ESPectrum and CPCESP offered when the WiFi mode
  starts, on the screen and on the page.
- Loader updates from the page or from GitHub, safe against power cuts and against a new version
  that does not start; the emulator loaded is put back afterwards.
- NVS editor: the settings each emulator keeps, shown, compared, and changed in place (at once in the
  emulator loaded, with undo; in the copy of another version, when it is next loaded).
- Explorer of the whole SD card, with the emulators that read each file.
- Settings by section, the log, live diagnosis, screenshots that open enlarged, and the last fault
  of the loader ready for a report, with the debug files of its version.
- Size and speed of each transfer on the screen of the board.

**Reliability**

- Boards without PSRAM: the menu with Bluetooth, the WiFi mode, HTTPS downloads and `.zip` images
  work there; the emulators that need PSRAM are marked, and ESPectrum 1.4.15 is offered instead.
- A fault of the loader (a crash, a watchdog) restarts the loader, not the emulator loaded, and its
  place goes to the log.
- The flash and the PSRAM set to 3.3 V again when the board started at 1.8 V (the reset button with
  the SD card in), by the bootloader and the loader: the PSRAM is found, by the loader and by the
  emulators.

**Web installer**

- A page on GitHub Pages that installs the loader from Chrome, Edge or Opera with a USB cable:
  backup of the board, install of any published version, restore of a backup.
- It asks for the microSD card to be out of the board first, and says so when the flash did not take
  what was written (the card was in).
- In English, Spanish, Portuguese, Italian and French.

**Tools**

- `check_firmware.py`, `video_modes.py` and `make_db.py` to inspect images and keep the fingerprint
  list; `make_logo.py` for the logos.
- Each release brings `SHA256SUMS` and `debug-<version>.zip`, to decode a fault recorded in
  `loader.log`.
- Version histories of the emulators in `docs/changelogs/`, and what each key of a PC keyboard does
  in ESPectrum, CPCESP and MSPX in the docs.
- [Roadmap](ROADMAP.md): ideas for later versions.
