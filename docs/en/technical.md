# How the loader works

[README](../../README.md) · [Emulator settings](emulator-settings.md) · [Building](building.md) · [Español](../es/technical.md)

What is behind the screens, for whoever wants to know or to change the loader. Using it is explained
in the other pages.

- [Overview](#overview)
- [Parts of the program](#parts-of-the-program)
- [Start-up and states](#start-up-and-states)
- [Flash layout](#flash-layout)
- [Menu and WiFi mode](#menu-and-wifi-mode)
- [Flashing an emulator](#flashing-an-emulator)
- [Loader updates](#loader-updates)
- [Fingerprints](#fingerprints)
- [Bluetooth pairings](#bluetooth-pairings)
- [Memory](#memory)
- [Size of each part](#size-of-each-part)
- [Times and speeds](#times-and-speeds)
- [FTP server](#ftp-server)
- [Commands over the serial port](#commands-over-the-serial-port)
- [Web API](#web-api)

## Overview

```mermaid
flowchart TB
  web["Web page<br/>phone or computer"]
  gh["GitHub and the web installers<br/>of the emulators"]
  subgraph flash["Flash of the board (4 MB)"]
    boot["bootloader"]
    ldr["loader<br/>menu and WiFi mode"]
    esp0["esp0<br/>the emulator loaded"]
    nvs["nvs<br/>its settings"]
  end
  subgraph card["SD card"]
    fw["/.loader/firmwares<br/>images of each emulator"]
    st["/.loader/settings<br/>NVS of each version"]
    ini["loader.ini"]
  end
  boot --> ldr
  boot --> esp0
  ldr -- "flashes the version chosen" --> esp0
  ldr -- "saves and restores settings" --> nvs
  nvs <--> st
  fw --> ldr
  ini --> ldr
  web <-- "WiFi: files, settings, boot" --> ldr
  gh -- "new versions over HTTPS" --> ldr
```

The loader lives in its own partition and never runs at the same time as an emulator: it flashes the
version chosen into `esp0`, with the settings that version had (kept on the card, one copy per
version), and restarts into it. Power on, the reset button or the loader's own restart bring the
menu back.

## Parts of the program

One program holds the menu and the WiFi mode. Its code is in `main/`; the libraries are in `components/`
(`tools/get_components.sh`).

| Folder of `main/` | What it has |
|---|---|
| `main.cpp` | the start and the loop of the menu |
| `screen/` | what is drawn: the screens of the menu (`ui*.cpp`), themes, video modes, texts typed |
| `card/` | the card and what is on it: images, versions, fingerprints, `loader.ini`, logos, custom ROMs |
| `flash/` | what goes from the card to the flash and back: emulators, their settings, slots, updates of the loader |
| `board/` | the hardware: boards, keyboards, joysticks, Bluetooth, restarts and faults |
| `common/` | what all the others use: texts, languages, log, memory |
| `net/` | what only the WiFi mode uses: web page, FTP server, versions from GitHub |

```mermaid
flowchart TB
  subgraph hw["Board"]
    vga["VGA or CRT output"]
    keys["PS/2, ZX keyboard, DB9"]
    radio["WiFi and Bluetooth radio"]
    sd["SD card"]
    fl["Flash"]
  end
  subgraph libs["Libraries"]
    fabgl["FabGL<br/>picture, PS/2"]
    bp["Bluepad32 + BTstack<br/>pads"]
    idf["ESP-IDF<br/>WiFi, lwIP, mbedTLS, HTTP, FAT, NVS"]
  end
  subgraph ui["Menu (main/)"]
    main["main<br/>start-up and the loop of the menu"]
    screen["screen, ui, layout, info<br/>what is drawn"]
    input["input, zxkeyboard, pad, bt<br/>keys and pads as one"]
    catalog["catalog, fingerprint, versions<br/>what the card has"]
    swap["swap, flashsync, store, slots<br/>flash an emulator, keep its settings"]
    config["config, sdcard, logger<br/>loader.ini, card, log"]
  end
  subgraph net["WiFi mode (main/net/)"]
    netmain["net_main, netui, wifi<br/>screens and connection"]
    web["web, files, zipedit<br/>page and API"]
    ftp["ftp, ftpserver"]
    upd["updates, github, releases, offers<br/>new versions"]
  end
  main --> screen & input & catalog & swap & config
  main -- "W" --> netmain
  netmain --> web & ftp & upd
  web & ftp & upd --> catalog
  web -- "boot request" --> swap
  screen --> fabgl --> vga
  input --> fabgl & bp
  fabgl --> keys
  bp --> radio
  netmain & upd --> idf --> radio
  catalog & config & swap --> sd
  swap --> fl
```

The tasks, besides those of ESP-IDF, FabGL and Bluepad32 (`logMemory()` writes the stack left of each one in the log,
and the diagnosis panel of the menu shows it):

| Task | Stack | What it does |
|---|---:|---|
| `main` | 8192 | the start-up, the menu and the screens of the WiFi mode |
| `httpd` | 6144 | the web server, one request at a time, on core 0 (core 1 generates the picture) |
| `ftp` | 6144 | one for each FTP client |
| `versions`, `github` | 9216 | HTTPS: the search of versions and a download; only while they run |
| `bt` | 6144 | Bluepad32 and BTstack, where Bluetooth starts |
| `port0`, `port1`, `ps2watch` | 3072 | the PS/2 ports and the devices plugged in later |
| `zxkeyb` | 2304 | the keyboard of a ZX Spectrum, on core 1 |
| `capture` | 4096 | a screenshot to the card |
| `flash` | 2560 | the accesses to the flash of the tasks whose stack is in PSRAM (`main/common/bigstack.cpp`) |

## Start-up and states

```mermaid
stateDiagram-v2
  [*] --> Bootloader: power on, reset
  Bootloader --> Loader: always, unless the loader left an emulator to start
  Bootloader --> Emulator: the start the loader asked for
  Loader --> Menu
  Menu --> WiFi: W (a restart of the loader, or none with PSRAM and a chip of revision 3)
  WiFi --> Menu: ESC, or the page asks to flash a version
  Menu --> Emulator: Enter (flash if it is another version, restore its settings, restart)
  Emulator --> Bootloader: reset or power on
```

What the loader does from power on until the menu shows, in order (`app_main`, `main/main.cpp`; the log has the time
of each step):

```mermaid
flowchart TB
  a["Flash voltage and speaker<br/>(vddsdio, board)"] --> b{"WiFi mode<br/>asked for?"}
  b -- yes --> n["Picture as it was, then card, WiFi,<br/>web page, FTP (net_main)"]
  b -- no --> c["Picture and keyboard<br/>(the card is listed meanwhile)"]
  c --> d["loader.ini applied:<br/>video mode, language, theme"]
  d --> e{"Loader update<br/>half done?"}
  e -- yes --> u["Copy itself to its partition,<br/>restart (Loader updates)"]
  e -- no --> f["Slots offered once<br/>on a 16 MB board"]
  f --> g["Card read: emulators, versions,<br/>fingerprints kept on the card"]
  g --> h["update.bin on the card, or a version<br/>the page asked to flash: done now"]
  h --> i["Bluetooth started, or its<br/>memory back to the heap"]
  i --> j["Menu drawn; auto boot<br/>if a version is loaded"]
```

## Flash layout

    address    partition        size      contents
    0x000000  +----------------+---------+
              | (reserved)     |    4 KB |
    0x001000  +----------------+---------+
              | bootloader     |   28 KB | opens the menu on power on, reset button or loader restart
    0x008000  +----------------+---------+
              | partition table|    4 KB |
    0x009000  +----------------+---------+
              | nvs            |  212 KB | settings of the loaded emulator
    0x03E000  +----------------+---------+
              | otadata        |    8 KB | app started after other resets
    0x040000  +----------------+---------+
              | esp0           | 1920 KB | emulator slot
    0x220000  +----------------+---------+
              | loader         | 1856 KB | the menu and the WiFi mode (factory partition)
    0x3F0000  +----------------+---------+
              | ldrstate       |   16 KB | what is loaded in esp0
    0x3F4000  +----------------+---------+
              | ldrnvs         |   48 KB | what the loader keeps in the flash: Bluetooth pairings, WiFi and FTP passwords
    0x400000  +----------------+---------+

`nvs`, `otadata` and `esp0` are where the official emulator images expect them, so their programs
run unchanged; that is also why an emulator has 1920 KB and no more. The official images have a
second slot (`esp1`) where the emulators update themselves and ESPectrum flashes its custom ROMs: here that
room is the loader, so they cannot, and the loader [puts the ROMs in](#custom-roms-of-espectrum) itself. The table
is `partitions.csv`.

Which program the bootloader starts:

```mermaid
flowchart TD
  start(["Start of the chip"]) --> v{"Flash at 1.8 V and a 3.3 V part?"}
  v -- yes --> fix["Set 3.3 V (RTC registers)"] --> m
  v -- no --> m{"Mark in RTC memory"}
  m -- "the loader asked for the menu, or it was running" --> L["loader partition"]
  m -- "new loader being installed" --> c{"More than 3 starts?"}
  c -- yes --> L
  c -- no --> E["esp0: the new loader, step 2"]
  m -- none --> p{"Power on (also a hidden one) or reset button?"}
  p -- yes --> L
  p -- "no: a restart of the emulator" --> O["otadata: the emulator in esp0"]
```

The loader keeps its mark while the menu or the WiFi mode run, so a fault there (a crash, a watchdog)
starts the loader again, which writes in its log why it started and where the fault was
(`main/board/fault.c`); it clears the mark before it starts an emulator.

Something on the card that stops the loader while it starts would restart it for ever. The starts that do not
get to the menu or to the WiFi mode are counted in RTC memory (`main/board/starts.h`): after three in a row, it
stops with a message and reads nothing of the card but `update.bin`, which it installs if it is there. The count
goes back to zero after three seconds in the menu, in any restart the loader makes itself and at power on. The video mode and
the language of the last start that read `loader.ini` are kept with it.

A brownout (`rst:0xf` on the serial port) counts as a power on: a supply that dips while the board is
switched on would otherwise start the emulator. A reset by the RTC watchdog (`rst:0x10`) can be two things:
a power on whose first try to read the flash failed, or ESPectrum restarting itself (F12, a change of
machine). The bootloader leaves a mark in the last words of the RTC slow memory when it starts an
emulator; the mark is lost without power, so without it the menu opens, and with it the emulator starts
again. Both cases need the bootloader of 1.0.9, which is only written by a USB install
or when the [flash slots](#boards-with-16-mb) are made.

### Layouts of the official images
Each official image carries its own partition table at 0x8000; the loader only flashes its program
(from 0x40000), into `esp0`, and keeps its own table. Read from every image of the
[fingerprint list](#fingerprints) (`tools/check_firmware.py` says which one a file has):

| Layout | Images | Partitions (offset, size) |
|---|---|---|
| A | ESPectrum 1.0 beta 1 to 1.0 rc3 | `nvs` 0x9000 20 KB · `otadata` 0xE000 8 KB · `48k` (app) 0x10000 768 KB · `spiffs` 0xD0000 3264 KB |
| B | ESPectrum 1.0 | `otadata` 0xE000 8 KB · `48k` (app) 0x10000 768 KB · `128k` (app) 0xD0000 768 KB · `nvs` 0x190000 48 KB · `spiffs` 0x19C000 2448 KB |
| C | ESPectrum 1.1, 1.2; CPCESP 0.84, 0.84.1, 0.85.pr1 | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0` to `esp3` (apps) 0x40000, 0x130000, 0x220000, 0x310000, 960 KB each |
| D | ESPectrum 1.3, 1.3.2 | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0` to `esp2` (apps) 0x40000, 0x180000, 0x2C0000, 1280 KB each |
| E | ESPectrum 1.4.11 on; CPCESP 0.85, 0.85.pr2 on; MSPX | `nvs` 0x9000 212 KB · `otadata` 0x3E000 8 KB · `esp0`, `esp1` (apps) 0x40000, 0x220000, 1920 KB each |

C, D and E keep `nvs` and `otadata` where the loader has them and start their first program at
0x40000, so any of their programs fits in `esp0` (1920 KB); they only differ in how many slots
they had for updating themselves.

A and B have a `spiffs` partition of 2.4 to 3.2 MB, which has no room next to the loader, and their
`nvs` elsewhere (20 KB at 0x9000, or 48 KB at 0x190000). What counts is whether the program uses
them, which the loader reads in the image with its fingerprint (the text `spiffs partition could not
be found` of ESP-IDF):

| Images | Program | In the loader |
|---|---|---|
| ESPectrum 1.0 beta 1 to beta 5.3, 1.0 rc1 and rc1.1 (also those for Villena's board) | mounts SPIFFS as internal storage (`/data/boot.cfg`); the `.bin` of 4 MB carries it | *old partitions*: not flashed |
| ESPectrum 1.0 rc2, rc3 and 1.0 | keeps the partition in its table but reads the SD card; finds `nvs` by its name | flashed into `esp0` like the others |

Until an image of A or B has been read it is shown as *old partitions*. The test versions of
ESPectrum not on GitHub are not in this table (the loader reads the table of each image anyway).

### Boards with 16 MB
The [flash slots](menu.md#flash-slots) are another partition table, written by the loader itself once the user
accepts (`main/flash/expand.cpp`, `main/flash/slots.cpp`). The table of 4 MB never changes, and the program is the same one
for both.

    address    partition        size      contents
    0x009000   nvs, otadata     220 KB    as on 4 MB
    0x040000   slot0           1920 KB    \
    0x220000   slot1           1920 KB     |
    0x400000   slot2           1920 KB     | the loader, ESPectrum, CPCESP, MSPX
    0x5E0000   slot3           1920 KB     | and a free one
    0x7C0000   slot4           1920 KB     |
    0x9A0000   slot5           1920 KB    /
    0xB80000   slot6           2240 KB    other emulators: whole, or as slot8 (1088 KB) and slot9 (1152 KB)
    0xDB0000   slot7           2304 KB    other emulators: whole, or as slot10 and slot11 (1152 KB each)
    0xFF0000   ldrstate          16 KB    what each slot holds, and the boot record
    0xFF4000   ldrnvs            48 KB    as on 4 MB

`slot12` (4544 KB) is `slot6` and `slot7` as one. The partitions that overlap are different ways to divide the same
flash: when one is written, those that share flash with it stop counting.

- **Making the slots.** It is offered only if the chip says 16 MB, the table is the one of `partitions.csv` and
  the flash above 4 MB does not read the same as the one below. The start of the flash is saved to the card
  (`/.loader/flash-start.bin`), `ldrstate` and `ldrnvs` are copied to the end, and then the bootloader and
  the table are written, read back, and undone if a write fails. The new bootloader also starts the old table,
  so only a power cut during one of those two writes needs a USB cable. A chip of 8 MB has a table prepared,
  which is not offered because it has not been tested.
- **Boot record** (`main/flash/bootrecord.h`): the slot of the loader, the one of a new loader on trial and the one of the
  emulator, in two copies written in turns. The bootloader reads it instead of `otadata`.
- **Which slot** (`main/flash/slotstate.cpp`): a new version goes into a free slot, or over the one of a replaced
  version, and the old one is kept until its place is needed. Other emulators take the smallest of their slots
  in which they fit. One slot is always left for the next loader.
- **Protection.** The slots are apps with a subtype of their own (0x40 + number) and are not called `esp0` or
  `esp1`: an emulator that looks for its second partition to update itself finds none.

## Menu and WiFi mode
They are one program (`main/` and `main/net/`). W restarts it with a mark in RTC memory that selects
the WiFi mode, so WiFi, the web server and HTTPS start with all the memory; leaving it, or any
reset, comes back to the menu. Only one of the two runs at a time.

**With PSRAM and a chip of revision 3** there is no restart (`networkPage`, `main/net/net_main.cpp`): the stacks of the
network and Bluetooth tasks go to PSRAM (`main/common/bigstack.cpp`), which leaves internal memory for both radios. Older
chips have a fault in the PSRAM cache that makes this unsafe. The rest of this section is about the other boards.

The restart is the only moment without a picture. Right before it, the one that leaves writes down in RTC memory
how the screen is (video mode, position, theme, language, board: `Screen::keep`), and the next one starts the
picture with that before the keyboard and the card (`Screen::resume`). The page of the WiFi mode is there from
the beginning and says which step it is in: card, WiFi, web page, FTP, network. The log has how long there was no
picture. After power on or a fault nothing is kept, and the settings are read from the card first.

## Flashing an emulator

```mermaid
sequenceDiagram
  participant M as Menu
  participant C as SD card
  participant F as Flash
  M->>F: read the NVS of the emulator loaded
  M->>C: save it (settings/<version>/nvs.bin, checked, previous copy kept)
  C->>M: image of the new version (.bin, .upg or inside a .zip)
  M->>F: write esp0, only the sectors that change, and verify
  C->>M: NVS saved for that version (or empty)
  M->>F: restore the NVS, then the settings of the loader (video, DB9, Bluetooth, NVS editor)
  M->>F: state: what is loaded, and otadata to esp0
  M->>M: restart of the CPU, into the emulator
```
1. The NVS partition of the emulator loaded is saved to the card (read back and compared, size and
   CRC32; the previous copy is kept as `nvs.bin.prev`; a copy that did not change is not written
   again). The new copy is written over the oldest one, once the current one is known to be good: FatFs uses its
   clusters again, while for a new file it can read the whole FAT looking for a free one (3 s with 1 GB used in
   clusters of 4 KB). A copy that does not fit in the card is not started: the change of emulator stops there,
   with nothing written. If the emulator changed its own program, that is saved too (`app.bin`) and used instead of
   the file on the card until that file changes.
2. The image is read once, from start to end (decompressed on the way if it is inside a zip, with
   the inflate code of miniz compiled into the loader: the copy in the ROM of the ESP32 reads wrong
   data from buffers in PSRAM on chips of revision 1), and only the flash sectors that differ are
   written. The card is read in blocks of 4 KB (`main/card/cardfile.h`): stdio asks it for one sector at a
   time. Before the flash is touched the image is looked for in the file; in a zip that means
   unzipping nearly all of it, so once it has been flashed and checked its place is kept in
   `settings/<version>/zip.image`, for as long as the zip does not change.
3. The NVS of the new version is restored, the [settings the loader writes](emulator-settings.md)
   are added, and the emulator is started with a restart of the CPU, after stopping the PS/2
   coprocessor of the loader and giving its pins back (the emulator finds the keyboard as after power
   on). Not with a reset of the whole chip, which reads the strapping pins again: with the SD card in,
   GPIO12 can be high then, the flash and the PSRAM get 1.8 V instead of 3.3 V, and the PSRAM is not
   found (`VDDSDIO is not 3.3V` on the serial port).

The reset button resets the whole chip, so the same can happen there. When the loader starts without
PSRAM and with the flash at 1.8 V, and the flash is a 3.3 V part (an ESP32-PICO-D4, or a JEDEC id with
0x40 as its second byte, `c84016`), it sets 3.3 V in the RTC registers and restarts: the PSRAM is found,
and the emulators started afterwards keep the 3.3 V too (a restart of the CPU keeps those registers).
Nothing is written to the eFuses, and other flash chips are left as they are. The bootloader of the
installer does the same before starting anything, so an emulator restarted by its own reset (ESPectrum's
F12, which resets the whole chip) gets 3.3 V too; the loader's own check covers boards installed with an
earlier bootloader, which a loader update does not replace.

#### Custom ROMs of ESPectrum
The program of ESPectrum has a place for each [custom ROM](emulator-settings.md#custom-roms): a mark of 8 letters
(`ESPR_48K`, `ESPR_128`, `ESPR_TKX`) and, after it, 16, 32 and 16 KB of 0xFF. Its position changes with each
version, so nothing is noted down about it. When ROMs are chosen, step 2 reads the image through `RomPatch`
(`main/card/customrom.cpp`), which looks for the marks as the image passes, puts each ROM after its own (the rest of
the place stays at 0xFF), and makes the checksum and the SHA-256 at the end of the image again. It checks the
SHA-256 the image had, too: a damaged image still fails the check after flashing. If a mark is twice in the
image, it is flashed without the ROMs.

A 128K ROM of 16 KB is completed when it is chosen, so the copy on the card always has 32 KB (`.basic48`, next to it,
says that it was). The loader does not carry the 48 BASIC of the Spectrum 128K: `findBasic48` looks for it in the images
of ESPectrum on the card, by how it starts and its CRC32. Up to 1.4.15 it is there as it is; in 1.5 it is
deflated, and it is that of the +2, which only differs in two texts, that are put back.

`ldrstate` also keeps a CRC32 of the ROMs flashed. A version already in `esp0` starts without flashing only if it
is that of the ROMs chosen now. Without ROMs, the image is flashed as it is on the card.

An update file (`.upg`) is the program alone, the same bytes as its `.bin` from 0x40000 (checked
with the `firmware.upg` of every ESPectrum release on GitHub): it is flashed the same way.

Flashing asked from the web page (`/.loader/boot.request`) is done by the menu at its next start,
with its questions answered: settings of the last version copied when there are none; damaged
settings or a damaged saved program stop it, which the screen and the log say.

## Loader updates

```mermaid
sequenceDiagram
  participant W as WiFi mode (old loader)
  participant C as SD card
  participant B as Bootloader
  participant N as New loader in esp0
  W->>C: update.bin (from the web page or GitHub), checked
  W->>C: settings of the emulator loaded, and its name (update.restore)
  W->>B: new loader written to esp0, restart with the mark "update"
  B->>N: start esp0 (the starts are counted)
  N->>N: step 2, before reading the card: copy itself to the loader partition, verify
  N->>B: restart into the WiFi mode
  B->>W: the new loader, from its own partition
  W->>C: read update.restore
  W->>W: flash the emulator noted down again, with its settings
```
A running program cannot write over itself, so a new loader (`/.loader/update.bin`, saved by the
web page or the GitHub download, or copied by hand) goes through the emulator slot:

1. The WiFi mode (the menu, on boards without PSRAM or with an `update.bin` copied by hand) saves the
   settings of the emulator loaded, notes which one it was (`/.loader/update.restore`), writes the
   new loader into `esp0` and starts it from there.
2. The new loader copies itself to the `loader` partition, verifies it and restarts. It comes back to
   the WiFi mode when the update came from there (marker `/.loader/network.start`), which first
   flashes again the emulator noted down, with its settings (the menu does it without PSRAM).

If the power fails during step 2, the bootloader finds that `loader` does not hold a complete
program and starts the copy in `esp0`, which does step 2 again. Only images of this project
(`emu-loader-esp32` in their description) are accepted.

A new version that never comes to step 2 (it does not start on that board) does not leave a loop:
the version before counts the tries in `/.loader/update.tries` and, after two, deletes `update.bin`
and says so. If the file or the card does not let it be deleted, that is noted down in `/.loader/update.skip` and
the file is ignored; if the count cannot be written, nothing is installed. A bootloader installed from 1.0.0 on (it is only written by a USB install) also goes
back to the `loader` partition after three starts of `esp0` that did not get to install it.

**With [slots](#boards-with-16-mb)** nothing is copied twice: the new loader is written once, into a free slot, and
starts from there on trial. When it works it notes itself down in the boot record, and the slot of the old one is
free. After three starts that do not get that far, the bootloader goes back to the old one. The emulators stay
where they are. Versions up to 1.0.9 are rejected, because they do not know this table.

## Fingerprints
The SHA-256 of each image is computed, with the SHA accelerator of the ESP32, while the menu waits
for keys (the selected version first), kept in `/.loader/cache/fingerprints.cache` and looked up in a list built into the loader,
[`tools/firmware.db`](../../tools/firmware.db). An image received over WiFi is checked immediately.

| Column | Meaning |
|---|---|
| `sha256`, `emulator`, `version` | the file and what it is. A `.bin` and its `.upg` have a line each |
| `source` | `official`: a confirmed copy (green ✓). `known`: added, not confirmed (amber ✓) |
| `origin` | where it is published: `github`, `patreon`, `web` (the web pages of the emulators) or `private` |
| `stage` | how the loader classes it: `alpha`, `beta`, `prerelease`, `rc` or `release` (empty: read from the name). The menu shows it and the filter F uses it, regardless of the file name |
| `date` | when it was published, `yyyymmdd` (empty if not known): the menu shows it after the version, `(dd-mm-yyyy)` |
| `needs` | what the image needs or has: `psram`, `zxplus` (it reads the ESPectrum+ keyboard), `bluetooth`, `btslots`, `btscanboot`, `spiffs`, `db9`, `rstbutton`, joined by `+`, or `none`. Empty: not read |
| `layout` | `ok`, or `spiffs` when its partition table has a SPIFFS partition. Empty: not read |

`needs` and `layout` are read in the images by `tools/make_db.py needs <folders>`, the way the loader
does it. For an image the list knows, the loader takes them from the list: it knows what the image
needs, and whether it can be flashed, without opening the file again (a zip has to be unzipped for
that). An image the list does not know, or a line without them, is read by the loader as below.

It holds 241 fingerprints: 92 versions of ESPectrum, 21 of CPCESP, 3 of MSPX, 86 images of [extra
emulators](extra-emulators.md) and that of [DrESPcast](extra-emulators.md#other-images). For ESPectrum
it has every whole image with the `.upg` of its app when ESPectrum publishes one (1.2 on), and the date
each one was published. The update files of the Patreon posts (`firmware.upg`) are there by their
fingerprint, whatever their name.

| Images | Origin |
|---|---|
| the releases of ESPectrum and CPCESP on GitHub | `github` |
| the extra emulators, in the repository of each one | `github` |
| ESPectrum 1.5, CPCESP 1.0, MSPX 0.1 alpha | `web` |
| the test versions and the versions for patrons of ESPectrum (1.0rc2.pr1 to 1.4.pr6.12, 1.0.4 to 1.4.14), CPCESP 0.84, 0.90.pr3, pr4, pr8, pr9 and 1.0.rc1 to rc3, MSPX 0.27.683 and 0.27.683.1 | `patreon` |
| the test versions of ESPectrum 1.5 and 1.5.1, and those of CPCESP without a Patreon post (0.85.pr1 to 0.90.pr2, 0.90.pr5) | `private` |

The images of the extra emulators are listed under the folders of their page. In a folder with another
name they are recognised too, unless the menu also has the one of that page. A version name without
numbers (`#last` of NES) belongs to a release that its author replaces: an image with that name and
other contents is unknown, not different.

The notes of each version of the main emulators: [ESPectrum](../changelogs/espectrum.md), [CPCESP](../changelogs/cpcesp.md),
[MSPX](../changelogs/mspx.md).

`tools/make_db.py add <folders>` adds more, as `known`, with the `.upg` of every `.bin` of ESPectrum
1.2 or later and what each one needs; then `tools/make_db.py` and a new build.

### The list on the card
The first line of the list says its format and revision (`# emu-loader-esp32 firmware.db format 1
revision 2026121101`; date and number). `make_db.py add` and `needs` raise the revision when they change
the list, `make_db.py revision` after an edit by hand, and CI fails if the list changed and its revision
did not. The loader has the one of its build, and:

- The web installer publishes the list of `main` (`firmware.db`) and `firmware.json`, which says its
  format, revision, lines, size and SHA-256 (`tools/pages_site.py`; Pages runs when the list changes,
  without a release of the loader).
- Each search of versions of the WiFi mode (with `db_update=1`, the default) asks for `firmware.json`
  first, at the web installer of `update_repo`. When its revision is newer than the one in use, it gets
  `firmware.db`, checks its size, SHA-256, format and every line, and keeps it as
  `/.loader/firmware.db`; then it looks for the versions with it. The step is *Fingerprints* on the
  screen and on the page. A list that cannot be used leaves the one before, and the log says why.
- The page can send one (*Loader → Update → List of known versions*), checked the same way. It says
  the revision in use and whether it is the one of the card.
- The menu and the WiFi mode use the list of the card only while its revision is newer than the one
  built in: a new loader brings its own. They keep only its lines that the built-in list does not have
  or has otherwise (a few KB), so a version published after the loader is known, and a line corrected
  (what an image needs) is too.

The same read looks in the image for texts that tell what it needs or has, cached too:

| Text in the image | Tells |
|---|---|
| `Failed to init external RAM!` | it stops without PSRAM (CPCESP always needs it, as its author says, without the text: known by the emulator) |
| `MCP23017` | it reads the keyboard of the ESPectrum+ |
| `Bluepad32` | it has Bluetooth: the pairings are shared with it |
| `btGP1MAC` | it binds pads to slots as ESPectrum 1.5 does |
| `spiffs partition could not be found` | it mounts a SPIFFS partition: *old partitions* ([layouts](#layouts-of-the-official-images)) |
| `Kbd / DB9 adapter` | it has the DB9 adapter as second PS/2 device |
| `rst_button` | it has the hardware reset button setting |
| `btScanBoot` | only connects its pads at start-up with its *Scan on boot* on (ESPectrum 1.5 pr4 to rc5, MSPX): the loader turns it on when it gives it a pad |

The partition table of an image (old layouts with SPIFFS) is read when its version is first shown.

## Bluetooth pairings
The loader keeps them in its own partition, `ldrnvs`, apart from the settings of the emulators:
BTstack its keys (namespace `BTstack`), Bluepad32 its properties (`bp32`) and the loader its list of
devices (`loader`).

ESPectrum 1.5 runs the same Bluepad32 (4.2.0) and BTstack (1.6.2), and MSPX 0.1 the same code with
the same slots, so their records are the same (link keys of 32 bytes, LE entries of 60 bytes), and
the board has one Bluetooth address, so the key of a device serves both sides. That is what sharing uses (`main/board/btshare.cpp`), with every image that has
Bluetooth (table above); an image not read yet is treated as before the texts were looked for:
ESPectrum gets them, others not.

- **When such an emulator is booted**, the records in the namespace `BTstack` of its `nvs` become
  those of the loader. Where it has slots (`btGP1MAC`, `btGP2MAC`, `btKbdMAC`, `btMouseMAC`, addresses
  as `00:1A:2B:3C:4D:5E`), the joystick slots take the pads by pairing order (as the loader numbers
  them), the keyboard slot a keyboard, the mouse slot a mouse (its `Mouse` u8 turned on), and those of
  devices no longer paired are freed; Wii pads, which pair with a PIN and leave no key, take their
  slot all the same. Its Bluetooth (`BTMode`, u8 in its namespace) is turned on when it was off and
  something is paired. Its BLE identity keys (`SMIR`, `SMER`) are kept; the loader only writes its
  own where there are none.
- **ESPectrum 1.5.1** has its slots and its switch in a place of their own. It makes it at its first start, with
  what 1.5 had, and does not look at the others again. The loader never makes it; once it is there, it writes both
  and reads only that one.
- **When the loader starts after it ran**, its records become those of the emulator: the 4 newest
  devices, with its BLE identity keys, plus the devices without a key: those in its slots, and those
  of the list of the loader that had none either (one with a key that is gone was forgotten there).
  Only when the version in the flash is the one that got them
  (`btshared` in the namespace `loader`); booting an image without Bluetooth clears that mark.

A start with Bluetooth that ends in a crash (panic, watchdog, brownout) leaves it off for the next
one, so a fault in it cannot keep the menu from starting.

## Memory
One binary runs on every board, built with PSRAM support (used when there is one, with the fix for
ESP32 chips before revision 3) and with the Bluetooth controller.

| Who | What happens to the memory |
|---|---|
| Boards with PSRAM | nearly every allocation goes there (`smallToPsram()` in `main/common/netmem.cpp`, once the picture, the keyboard and the card run); the drivers of the card and of the Bluetooth controller, and the FTP sessions, stay in the internal RAM, and those of WiFi and lwIP when they can |
| Where Bluetooth does not start (turned off, WiFi mode) | the 56 KB kept for its controller and the static memory of its libraries, BTstack and Bluepad32 go back to the heap |
| The menu, which never starts WiFi | the static memory of the WiFi code (lwIP, the WiFi driver, mDNS, WPA, the dummy certificate of TLS, 15 KB) goes to the heap (`main/linker.lf`, `main/common/netmem.cpp`) |

Static RAM left in the menu: about 38 KB with Bluetooth, 25 KB without (`tools/check_sizes.py`
reports it for every build). The 64 colour frame buffer takes 77 KB (320x240) in the VGA modes and
78 KB (324x240) in the CRT modes: `center_x` / `center_y` move the view port of FabGL over the
384x288 points of the signal (`patches/fabgl-viewport-position.patch`), not the layout inside a
bigger buffer.

HTTPS needs about 60 KB of internal RAM without PSRAM (the 16 KB input buffer of TLS, the handshake,
a 10 KB stack), next to the frame buffer. To leave it, the WiFi mode keeps its buffers small (4
static TX buffers, and without PSRAM a TX queue of 4, 6 dynamic RX buffers and no A-MPDU) and
reserves them only while they are used, draws the artwork straight from flash, keeps the TLS
buffers for the whole connection (so a long download does not fragment the memory; all the memory of
TLS is PSRAM where there is one, and without it the 17 KB input buffer is kept in one piece from the
start of the WiFi mode), frees the certificates of the server once checked and only builds the TLS features GitHub needs; the web page
is stored compressed.

Measured on an ESPectrum+ in a CRT mode (internal RAM free; `logMemory()` writes it in the log with
the stack left of every task, and `tools/build_nopsram.sh` builds the loader with the PSRAM chip not
found, to measure on a board that has it):

| | With PSRAM | Without PSRAM |
|---|---|---|
| WiFi mode, waiting | 103 KB | 51 KB, and 17 KB kept for TLS |
| Lowest while looking for versions (HTTPS) | 78 to 84 KB | 6 to 13 KB |
| Menu, Bluetooth off | | 121 KB |
| Menu, Bluetooth on | | 47 KB (the controller keeps 56 KB of its own and takes 45 KB more when it starts) |

## Size of each part

The image of 1.1.0, measured on the link map of a build (`build/emu-loader-esp32.map`; without the logos of the extra
emulators, 4 KB). `tools/check_sizes.py` checks every build against `tools/size_budget.json`: the image may take
1,710,000 bytes of the 1,900,544 of its partition.

| Part | KB | % |
|---|---:|---:|
| **The loader itself** (`main/`, next table) | 507 | 32 |
| Bluetooth: the controller of ESP-IDF, BTstack and Bluepad32 | 304 | 19 |
| WiFi: driver, radio and WPA | 257 | 16 |
| The rest of ESP-IDF: FreeRTOS, drivers, NVS, flash, C and C++ libraries | 198 | 12 |
| HTTPS: mbedTLS, the HTTP client and 40 root certificates (15 KB) | 146 | 9 |
| TCP/IP, the name on the network (mDNS) and the HTTP server | 99 | 6 |
| FabGL: picture, PS/2 and fonts | 37 | 3 |
| SD card: FAT and its driver | 39 | 2 |
| **Image** | **1604** | |

| Part of the loader | KB | Files of `main/` |
|---|---:|---|
| Menu and screens | 79 | `ui*`, `screen`, `menu`, `layout`, `info`, `textinput`, `themes`, `charset`, `logos`, `video`, `capture`, `stats` |
| Starting an emulator: flash, settings, slots, custom ROMs, zip | 61 | `swap*`, `flashsync`, `slots`, `slotstate`, `expand`, `store`, `customrom`, `binfile`, `nvsread`, `nvsedit`, miniz |
| Web server and its API | 58 | `net/web*`, `net/files`, `net/zipedit` |
| Texts in five languages | 55 | `i18n`, `net/net_i18n` |
| Page of the WiFi mode, compressed | 44 | `net/page.html` |
| Start-up, settings, card, log, faults | 43 | `main`, `config`, `sdcard`, `logger`, `board`, `fault`, `faultlog`, `netmem`, `bigstack`, `smallrt`, `smallc` |
| Catalogue of the card and fingerprints (12 KB are the list of known images) | 41 | `catalog`, `emulators`, `versions`, `fingerprint`, `sha256` |
| Screens of the WiFi mode, WiFi, QR code | 35 | `net/net_main`, `net/netui`, `net/wifi`, `net/qrcodegen` |
| Versions from GitHub and the web installers | 29 | `net/updates`, `net/update`, `net/github`, `net/releases`, `net/offers`, `net/manifest`, `net/resume`, `net/ratelimit` |
| Keyboards, joysticks and Bluetooth pads | 26 | `input`, `zxkeyboard`, `pad`, `hid`, `bt`, `btshare` |
| FTP server | 15 | `net/ftp`, `net/ftpserver` |
| Copy of the bootloader, compressed (for the boards with slots) | 15 | `bootloader_components/` |
| Screensaver | 6 | `demo` |

Since 1.2.0 the texts take 38 KB where they would take 64: the program holds them packed, with the pairs of bytes most used in the
five languages written as one byte (the bytes no text uses stand for them, and a pair may hold other pairs).
`tools/pack_texts.py` makes them from the tables of `i18n.cpp` and `net_i18n.cpp`, which stay as they are written. A text
is expanded when a screen asks for it, into 640 bytes of static RAM that are used again and again: it lasts long enough
to be drawn or copied, and no table with every text is kept in memory.

Static memory of the same build (ESP-IDF's `idf_size.py`): 52 KB of static RAM (limit 57,000 bytes) and 102 KB of IRAM
(limit 108,500 bytes; 128 KB in all, where the Bluetooth controller lives). What is left free in each mode is in
[Memory](#memory).

## Times and speeds

Measured on the boards of the author with test builds of 1.1.0 in December 2026, by hand or from the log; they depend on
the card, the network and what is plugged in, and were not measured again for every build. The log of the loader
(`/loader.log`, or the page of the WiFi mode) has the time of each step, to measure any board: `video mode ready in`,
`emulators found in`, `card read in`, `image verified in`, `swap took`, `fingerprint ... KB/s`, `ms without a picture`.

| What | Time or speed | Where |
|---|---|---|
| Power on to the menu | about 2.1 s (2.9 s when a PS/2 device answers) | ESPectrum+ |
| Power on to the menu, without PSRAM | about 2.6 s | ESPectrum, Bluetooth not started |
| An emulator already flashed, from Enter to its start | 2.5 to 5 s (CPCESP: 3.6 s) | ESPectrum+ |
| Upload to the card from the web page | about 210 KB/s | ESPectrum+ |
| Download from GitHub (HTTPS) | 100 to 125 KB/s | ESPectrum+ |
| Looking for a free cluster for a new file | 3 s with 1 GB used in clusters of 4 KB; avoided by writing over an old copy | a card |
| PC tests (`tests/run.sh`) | under 20 s | a PC |

## FTP server
`main/net/ftp.cpp` holds the conversation with the client, in plain C++ with sockets, so `tests/test_ftp.py`
runs it on the PC with a real client; `main/net/ftpserver.cpp`, the task and the memory of the board.

- **Each connection has a task** that exists only while it lasts: 6 KB of stack and a buffer of 4 KB while a file
  is transferred, besides the buffers of its sockets. Waiting, only the listening socket.
- **Two connections with PSRAM, one without it.** Programs such as FileZilla look at the folders through one and
  transfer through others. A new one without room waits up to 8 seconds for one that has been idle for a second,
  which is closed; if all are in use, it is refused (421).
- **A file being received** cannot be written, renamed nor deleted from the other connection, nor its folder:
  FAT does not prevent it.
- **The card is locked for each piece** of 4 KB and not for a whole transfer: the web page and the screen go on.
- **Uploads** go to `<name>.upload`. The CRC32 of what arrived is compared with the file read back, MB by MB so that
  the client does not get tired of waiting at the end. The end of the data is told from a cancelled transfer, and only
  then it takes the place of the old file.
- **Lists are sent while they are read**, whatever the number of files, with the size and date that come with each
  entry of the folder: asking for them file by file goes through the whole folder each time.
- **Without PSRAM**, FTP and the TLS of GitHub take turns (`ftpHold()`).
- **Commands**: USER, PASS, QUIT, SYST, FEAT, OPTS, NOOP, ABOR, TYPE, MODE, STRU, ALLO, PWD, CWD, CDUP, PASV, EPSV,
  LIST, NLST, MLSD, MLST, SIZE, MDTM, MFMT, REST (downloads), RETR, STOR, DELE, RMD, MKD, RNFR, RNTO. No active
  mode (PORT), append (APPE) nor TLS.
- With `log=1` each transfer writes its size, time and speed in the log, and each client the lowest internal
  memory while it was connected.

## Commands over the serial port
What a computer can ask through the USB port, with `serial_control=1`: [Commands over the serial port](serial.md).
`main/common/serialcmd.cpp` turns bytes into commands, in plain C++ tested on the PC; `main/board/serialctl.cpp`
carries them out.

- **No task and no driver.** `waitKeyOf`, where every screen of the menu waits for a key, looks at the port every
  50 ms and runs the command there, in the task of the screen: a command sees the menu between two keys, never in the
  middle of something. The bytes are read straight from the 128 of the port; the driver of ESP-IDF takes 10 KB.
- **A key of a command** comes out of `waitKeyOf` as one of the keyboard, pressed and then released.
- **Noise does nothing**: a line that does not start with the mark is dropped from its first byte.
- **On the ESPectrum board** GPIO 3 is the pin of the port and the first column of the membrane keyboard. The pin
  stays with the keyboard and the port reads it next to it. A key of that column looks like bytes to the port, and
  bytes look like its keys: the task of the keyboard reads the port after each scan, and only while what comes is the
  start of a command, and for 100 ms after it, the column stays as it was.
- **Booting** leaves the same request as `/api/boot` and restarts: the menu flashes and starts the version.

## Web API
What the page asks the board. Errors answer with JSON, `{"error": "<code>"}`.

**The board**

| Request | Use |
|---|---|
| `GET /api/info` | version, board, PSRAM, network (name and signal, or the own network), emulator loaded, screenshots, language, free space, emulators (`extra`: not one of the three built in); `zx`: the board has a ZX Spectrum keyboard |
| `GET /api/settings`, `POST /api/settings?<key>=<value>...` | the settings the page changes; answers with all of them (`crt`: the picture is in a CRT mode; without it `csync` is 0 and cannot be changed; `keys`: what each number key starts, changed with `key_1` to `key_9`, which can be empty; `key_presets`: the preset of each one, changed with `preset_1` to `preset_9`; `folders`: where the games sent go, those of ESPectrum, CPCESP, MSPX and the ROMs of the Spectrum, changed with `folder_spectrum`, `folder_cpc`, `folder_msx` and `folder_roms`; `video_modes`: the video modes, key and name; `video_own`: the mode of its own of each emulator that can have one, empty as the menu, changed with `video_espectrum`, `video_cpcesp` and `video_mspx`) |
| `GET /api/roms` | the custom ROMs of ESPectrum: name and size of the one in each place, the size it takes and whether the 48 BASIC was added (`joined`) |
| `POST /api/roms?slot=<48k\|128k\|tk>&op=<upload\|choose\|delete>&path=<path>` | the ROM of a place: the body, with its name in `path` (and `crc`, as in an upload), a file of the card, or none |
| `GET /api/presets?emu=<emulator>[&v=<version>]`, `POST /api/presets?emu=<emulator>` | the [presets](emulator-settings.md#presets) of an emulator: `text`, its whole file; `max`, what it may take; `space`, the namespace where that version keeps its settings. The POST carries the file as it has to be (empty: none) and answers 422 if something in it is not a preset |
| `GET /api/nvs[?from=flash\|<id>[&prev=1]]` | the settings of the emulators: where they can be read (the NVS partition of the version loaded, and the copy saved for each version), or the settings of one of them by namespace and key (blobs: size and start of their SHA-256 only) |
| `GET /api/nvs?from=flash&raw=1` | the whole NVS partition of the version loaded, for a backup |
| `POST /api/nvs?op=begin\|put&from=<id>\|apply[&check=1]` | a backup restored: `begin` forgets what a restore that was cut left; `put` keeps apart the `nvs.bin` of a version, or `loader.ini` with `from=ini`; `apply` puts in place what its body names, a line each, only if all of it is there (`check=1` only looks). The copy there was of a version stays as its previous one, and the settings of the version loaded go to the flash too |
| `GET /api/log`, `POST /api/log` | `/loader.old.log` and `/loader.log`; POST deletes them |
| `GET /api/fault`, `POST /api/fault?op=clear` | the last fault of the loader (`/.loader/fault.txt`: version, the first 8 bytes of the SHA-256 of its ELF, menu or WiFi mode, reset reason, the addresses, how many since it was deleted), or `null`; POST deletes it |
| `GET /api/known`, `POST /api/known[?op=builtin]` | the list of known images in use (revision, lines, whether it is the one of the card); POST with a `firmware.db` as body uses it if it is good and newer, `op=builtin` goes back to the list of the loader |
| `GET /api/shots[?name=<file>]`, `POST /api/shots?name=<file>` | screenshots: the list, one of them (BMP); POST deletes it |
| `POST /api/system?mtime=<seconds>` | the body is `loader-<version>.bin`; the board restarts to install it |

**Emulator images** (paths relative to `/.loader/firmwares`)

| Request | Use |
|---|---|
| `GET /api/list?emu=<emulator>` | the files of an emulator and the entries of each zip, with what the menu knows of each image: `id` (as in `default` and `key_1`...), `v` version, `stage`, `check`, `origin`, `upg`, `loaded`, `flashed`, `psram`, `hidden` (left out of the menu), `fit` (on this board: -1 not checked, 0 no problems, 1 old partitions, 2 needs PSRAM, 3 does not read the keyboard of the board) |
| `GET /api/db` | the fingerprint list, `[sha256, emulator, version, official, origin, stage]`, so the page recognises a file before sending it |
| `POST /api/upload?path=<path>&mtime=<seconds>&crc=<crc32>[&replace=1]` | the body is the file; checked, and its fingerprint recorded |
| `GET /api/download?path=<path>[&entry=<name>]` | the file, or an entry of a zip |
| `POST /api/rename?path=<path>[&entry=<name>]` | rename or move a file, or rename an entry of a zip; the new path goes in the body |
| `POST /api/delete?path=<path>[&entry=<name>]` | delete a file, or an entry of a zip |
| `POST /api/hide?id=<version>&hide=<1\|0>` | leave a version out of the menu of the board, or put it back |
| `POST /api/boot?path=<path>[&entry=<name>]&then=boot\|flash[&slot=<n>]` | flash a version at the next start of the menu, then start it (`boot`) or come back to the WiFi mode (`flash`); answers with its `id` and `version`. `id=<id>` instead of `path` for a version by its id; `preset`, the name of one of its [presets](emulator-settings.md#presets) to start it with; `slot`, the flash slot to use |
| `GET /api/slots` | the flash slots, `{n, name, size, use, id}`: `name` is the one shown (6a is 8); `use` is 0 free, 1 replaced, 2 flashed, 3 loaded, 4 the loader, 5 the spare one. Empty on a board without them |
| `POST /api/slots?op=free&slot=<n>` | empty a slot; answers with the list |

A `POST` that a browser sends from a page of another site (its `Origin` is not the address of the board) is refused
with 403 and `origin`. Programs that send no `Origin` are not affected.

So is any request, `GET` too, that names the board (`Host`) as a web site: only an address, a name without dots or one
ending in `.local`, `.lan`, `.home`, `.home.arpa`, `.internal`, `.intranet`, `.private`, `.localdomain` or `.fritz.box`
is answered. It stops a page whose own name is made to lead to the board (DNS rebinding).

**The whole card** (paths from its root; nothing inside `/.loader` is changed: `readonly`)

| Request | Use |
|---|---|
| `GET /api/sd?op=list&dir=<dir>` | what a folder holds (`name`, `dir`, `size`, `time`), in the order of the card: the page sorts it |
| `GET /api/sd?op=get&path=<path>` | a file |
| `POST /api/sd?op=upload&path=<path>&mtime=<seconds>&crc=<crc32>[&replace=1]` | the body is the file, of any kind |
| `POST /api/sd?op=mkdir\|delete\|rename&path=<path>` | a new folder; deleting a file or a folder with everything inside; renaming or moving (the new path goes in the body) |

**GitHub**

| Request | Use |
|---|---|
| `POST /api/github/scan[?start=1]` | looks for versions and answers with the result (`start`: at once, without waiting for it) |
| `GET /api/github/scan` | the last result, without searching, with its steps while a search runs |
| `POST /api/github/get?id=<n>[&tag=<tag>][&asset=<name>]` | gets version `n` of the last search, if it is still that one: saves an emulator image, or a new loader to be installed after a restart |
