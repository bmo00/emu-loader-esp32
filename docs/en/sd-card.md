# SD card

[README](../../README.md) · [Installation](installation.md) · **SD card** · [Menu](menu.md) · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/sd-card.md)

The card holds the emulator images, the settings saved for each one, and the games. It must be
FAT32 (a microSD works through an adapter). Without a card the loader waits and starts as soon as one
is inserted.

<img src="../images/sd.png" width="480" alt="Insert the SD card">

## Contents of the card
An empty FAT32 card is enough: on its first start the loader makes `loader.ini` and the folders. Then
copy the emulator images into their folder or download them in the [WiFi mode](wifi.md).

    /
    |-- loader.ini                  settings, created on the first start
    |-- (games and programs, in any folders)
    `-- .loader/
        |-- firmwares/
        |   |-- espectrum/          ESPectrum images
        |   |-- cpcesp/             CPCESP images
        |   `-- mspx/               MSPX images
        `-- logos/                  optional: logos of the menu, <folder>.img (WiFi mode or tools/make_logo.py)

Everything can also be done without taking the card out, from the
[web page](wifi.md) of the board.

## Emulator images
Copy them into the folder of their emulator, as they are downloaded. You can sort them in subfolders,
such as `Releases/` and `Prereleases/`, up to three levels.

Any other folder created inside `firmwares` appears in the menu as one more emulator: see
[Extra emulators](loader-ini.md#extra-emulators).

| File | What it is |
|---|---|
| `.bin` | the image of an emulator, as its author publishes it |
| `.zip` | one or several compressed images. Each `.bin` or `.upg` inside appears as a version. There is no need to unzip it |
| `.upg` | an update file of ESPectrum. It holds the same program as the `.bin` of that version and is installed the same way, regardless of the previous version. CPCESP and MSPX publish none |

**Long names and other letters.** A name can take up to 248 bytes: a plain letter is one, an accented one two
and a Japanese one three. The screen shows the letters of Western Europe; other signs appear as the nearest
one (`–` as `-`, `ł` as `l`) and other alphabets as `?`. The files work the same.

**Names.** The loader reads the version in the file name: `<emulator><separator><version>`. The
separator can be `-`, `_`, `.` or a space, and capitals do not matter. The official names work as they
are:

    ESPectrum.1.5.rc2.1.bin    CPCESP 0.84.1 alpha.bin    CPCESP-1.0.bin    MSPX.0.27.683.alpha.bin

For update files it takes the final version in the name or, if there is none, the one of the folder:

| Name | Version shown |
|---|---|
| `firmware-1.4pr2-1.4pr3.upg` | 1.4pr3, shown as *(upg)* |
| `ESPectrum.1.4.15.upg` | 1.4.15 |
| `Patreon/1.5.pr3/firmware.upg` | 1.5.pr3, from its folder |

If the loader knows the file by its [fingerprint](menu.md#fingerprints-and-origin), it shows its real
version, even if the name indicates another. It asks before flashing an update file it does not know. To find out
what each file is on a computer: `tools/check_firmware.py <files>`.

**Order.** Versions go from newest to oldest, by the date they were published. If the loader does not
know the date of one, it places it by its number. With the same number, the order is: release, release
candidate (`rc`), prerelease (`pr`, `pre`), beta and alpha.

- `1.0rc2.pr3` is a prerelease of 1.0rc2, earlier than it.
- `1.0rc2.pr3.1` is a fix of `1.0rc2.pr3`.

**Selection.** The menu selects the last version booted of each emulator. If none has been booted
yet, the newest release that works on the board.

## What can run
When a version cannot run, or not fully, the menu says so next to its name:

| Warning | Meaning |
|---|---|
| `old partitions` (red) | it is not flashed. It is ESPectrum 1.0 rc1 or earlier, which keeps its files in a partition of the flash that does not exist here ([details](technical.md#layouts-of-the-official-images)). 1.0 rc2, rc3 and 1.0 can run |
| `needs PSRAM` (red) | it is not flashed: the board has no PSRAM and that version needs it. Every version of CPCESP does |
| `not compatible` (red) | it cannot be used: it is an image inside a zip the loader cannot read (encrypted, ZIP64, or with a compression other than deflate) |
| `no ZX keyboard` (amber) | it starts, but does not read the keyboard of the ESPectrum+: a PS/2 one is needed |

**Size.** The program of an emulator can take **1920 KB** at most. If it is bigger, the loader shows
*Firmware too big for the slot* with both sizes and does not flash it. The file itself can be bigger,
because official images also carry a bootloader that is not flashed: the one of ESPectrum 1.5.pr4 takes
2042 KB, and its program 1786 KB.

## Games and programs
They go anywhere on the card; each emulator has its own file browser. What each one reads, taken
from the emulators themselves:

| Emulator | Snapshots | Tapes | Disks | Other |
|---|---|---|---|---|
| ESPectrum 1.4 | `.sna` `.z80` `.sp`, `.p` (ZX81) | `.tap` `.tzx` | `.trd` `.scl` | `.rom`, `.esp` (its own state) |
| ESPectrum 1.5 | the same | the same | also `.dsk` | also `.zip`, hard disks `.hdf` `.img`, music `.pt3` `.psg` `.vgm` `.vgz` and cheats `.pok` |
| CPCESP up to 0.90 | `.sna` | | `.dsk` | |
| CPCESP 1.0 | `.sna` | `.cdt` `.tzx` `.csw` | `.dsk` | `.zip` |
| MSPX | | | | cartridges `.rom` (MegaROM, SCC); its MSX BIOS in `/.mspx/rom/` ([which file](emulator-settings.md#notes-per-emulator)) |

In ESPectrum 1.5:

- Hard disks are for DivIDE and DivMMC, with their ROMs in `/.espectrum/rom`.
- Music plays in its own player, which also records `.vgm`.
- In its test versions, `.dsk` and `.zip` work from 1.5.rc4, hard disks from rc5, and music and cheats
  from rc6.

The [explorer](wifi.md#sd-card) of the web page shows, next to each file, which emulators read it.

## What the loader writes
The loader writes these files inside `/.loader`. They must not be edited. If they are deleted, only what
the table indicates is lost:

| Path | What |
|---|---|
| `settings/<emulator>/<version>/` | the [settings saved](emulator-settings.md) for each version |
| `roms/espectrum/<48k, 128k or tk>/` | the [custom ROMs](emulator-settings.md#custom-roms) chosen for ESPectrum, one in each folder; `roms/folder`, the last folder a ROM was chosen from |
| `cache/` | the data obtained from each image (fingerprint, requirements); generated again when missing |
| `screenshots/` | `screen-0001.bmp`... taken with Print Screen |
| `update.bin` | a new loader waiting to be installed |
| `update.tries` | how many times it was tried: given up after two |
| `update.restore` | the emulator loaded when the update started, flashed again after it |
| `/loader.log` | messages, with *Log file* on (`/loader.old.log`: the previous ones) |
