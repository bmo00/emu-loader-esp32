# Installation

[README](../../README.md) · **Installation** · [SD card](sd-card.md) · [Menu](menu.md) · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/installation.md)

The board, a USB cable and an SD card formatted as FAT32 are required.

> **Take the microSD card out of the board before connecting it to the computer** with any
> of the methods. With the card inserted, the backup, the installation or the restore can fail, or end without errors having
> written nothing. Insert it again once the loader is installed.
>
> The reason: on the TTGO VGA32 and similar boards the card pulls GPIO 12 high, which decides the voltage of
> the flash at start-up, and the flash can receive 1.8 V instead of 3.3 V.

## Web installer
The simplest method: the **[web installer](https://bmo00.github.io/emu-loader-esp32/install/)** runs in Chrome,
Edge or Opera on a computer (Firefox, Safari and mobile browsers do not support Web Serial).

<img src="../images/installer.png" width="640" alt="Web installer">

1. **Version**: the latest published one by default; the last three can be chosen.
2. **Connection**: tick *The microSD card is out of the board*, press **Connect** and choose the port of the
   board.
   - If it is not listed, the driver of its USB chip is missing:
     [CH340](https://www.wch-ic.com/downloads/CH341SER_ZIP.html) (TTGO VGA32 and most boards) or
     [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers).
   - If the board stops answering, or the cable is long or poor, lower the **port speed** from 460800 to
     230400 or 115200.
3. **Back up** (recommended): downloads the whole flash as a file, in about 2 minutes.
4. **Install**: erases the flash and writes the loader, in about a minute; the board restarts automatically.
5. Prepare the card (step 3 of [With esptool](#with-esptool)) and switch the board on.

*Restore a backup* writes a backup made previously and restores the previous contents of the board.

## With esptool
[esptool](https://github.com/espressif/esptool) on a computer, and the files of the
[releases](https://github.com/bmo00/emu-loader-esp32/releases); `<version>` is the number of the
release.

1. **Back up the board**, to be able to go back:

       esptool.py --chip esp32 read_flash 0 0x400000 backup.bin

   On a board with 16 MB and [flash slots](menu.md#flash-slots), `0x1000000` instead of `0x400000`.

2. **Flash the loader**. This erases the whole flash:

       esptool.py --chip esp32 erase_flash
       esptool.py --chip esp32 --baud 460800 write_flash 0x0 loader-full-<version>.bin

3. **Put an SD card**, even an empty one: the loader makes `loader.ini` and its folders. Copy the
   emulator images into their folders, or download them in the WiFi mode (see [SD card](sd-card.md)).
4. **Start the board** with the card in. The first time it shows the video modes one after another:
   press Enter when the picture is displayed correctly (see [Video modes](menu.md#video-modes)). Then it asks
   for the language ([First start](menu.md#first-start)).

To go back to what the board had: `esptool.py --chip esp32 write_flash 0x0 backup.bin`, or
*Restore a backup* in the web installer.

## Updating
The version running is at the foot of the menu, on the right.

| How | |
|---|---|
| Without a cable | from the web page of the board or from GitHub: see [Update the loader](wifi.md#update-the-loader). Settings and card stay as they are |
| Over USB | the [web installer](https://bmo00.github.io/emu-loader-esp32/install/) (it erases the whole flash, the Bluetooth pairings too; take the card out of the board first), or `esptool.py --chip esp32 --baud 460800 write_flash 0x220000 loader-<version>.bin` |

On a board with [flash slots](menu.md#flash-slots), over USB use only the web installer or `loader-full-<version>.bin`: the
loader is no longer always at `0x220000`. The board goes back to one emulator, and the loader offers the slots again.

## Files of a release
| File | Address | Use |
|---|---|---|
| `loader-full-<version>.bin` | `0x0` | first installation, after `erase_flash` |
| `loader-<version>.bin` | `0x220000` | updates, over WiFi or USB |
| `bootloader.bin` | `0x1000` | only when a release indicates that the bootloader changes |
| `loader.ini.example` | | the settings file with every option explained |

How the flash is divided: [Flash layout](technical.md#flash-layout).
