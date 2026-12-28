# Extra emulators

[README](../../README.md) · [Settings](loader-ini.md#extra-emulators) · [WiFi and web page](wifi.md#emulators) · **Extra emulators** · [Español](../es/extra-emulators.md)

Besides ESPectrum, CPCESP and MSPX, other emulators for the same boards can be added to the menu with a
line in `loader.ini` ([how](loader-ini.md#extra-emulators)), up to 32. This page has a card for each one
known to fit, those that cannot be used and other candidates.

<img src="../images/extras-1.png" width="300" alt="Menu with extra emulators"> <img src="../images/extras-2.png" width="300" alt="Menu with extra emulators">

> They are projects of their own authors, not related to the loader: their features, files and problems
> are in their repositories, and what is said here comes from them. They only run, without
> [integrations](emulator-settings.md#integrations): the loader saves and restores their settings but
> does not set up anything in them. Not all of them have been tested on every board.

## Summary

| Emulator | System | Files needed | microSD MISO | License |
|---|---|---|---|---|
| [ESPeccy](https://github.com/SplinterGU/ESPeccy) | ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 with the ROM of the Interface 2 | none | 2 and 35 | GPL-3.0 |
| [CoCo](https://github.com/reyco2000/TTGO-VGA32-COCO) | Tandy Color Computer 2 and 3 | ROMs | 2 | GPL-3.0 |
| [Apple II](https://github.com/reyco2000/TTGO-VGA32-AppleII-Emu) | Apple ][+ and //e enhanced | ROMs for //e | 2 | MIT |
| [PC/XT](https://github.com/lgpf/xpc-esp32) | PC with an 8088 and 256 to 704 KB | a system disk | by chip | GPL-3.0 |
| [Mac Plus](https://github.com/reyco2000/TTGO-VGA32_Macintosh) | Macintosh Plus with 1 MB | ROM and disk | 2 | MIT |
| [MC-1000](https://github.com/ESP-WORKS/TTGO-VGA32-MC-1000) | CCE MC-1000, a Brazilian computer with a Z80 | ROM | 2 and 35 | MIT |
| [C64](https://github.com/Cx64/esp32-c64-fabgl2) | Commodore 64 PAL | none | 2 | GPL-3.0 |
| [Classic99](https://github.com/reyco2000/TTGO-VGA32-TI994A-EMULATOR) | Texas Instruments TI-99/4A with 32 KB | ROMs | by chip | the one of Classic99, restrictive |
| [Amiga 500](https://github.com/Thaolia/VGA32-amiga) | Commodore Amiga 500 (OCS) | none | 2 | MIT |
| [NES](https://github.com/foky26/Anemoia_TTGO_VGA) | Nintendo Entertainment System | none | 2 | GPL-3.0 |
| [Master System](https://github.com/foky26/SMS_TTGO_VGA) | Sega Master System and Game Gear | none | 2 | GPL-3.0 |
| [Atari 800](https://github.com/reyco2000/TTGO-VGA32-ATARI-800) | Atari 800 and 800XL | ROM | 2 | GPL-3.0 |
| [Vectrex](https://github.com/rpsubc8/ESP32TinyVectrex) | Vectrex | none | — | WTFPL |
| [Doom](https://github.com/fg1998/DOOM-for-ESP32-VGA) | the PC game | WAD | 2 and 35 | GPL-3.0 |
| [MSX](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) | MSX1 | ROM | 2 or 35 | MIT and fMSX parts |
| [MSX2](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) | MSX2 and MSX2+ | ROMs or C-BIOS | 2 or 35 | MIT cores and FabGL |
| [Mark III](https://github.com/KureIchiro/ESP32-FabGL-SMSEmulator) | Sega Mark III, Master System and SG-1000 | none | 2 or 35 | MIT and fMSX parts |
| [Mega Drive](https://github.com/KureIchiro/ESP32-FabGL-MDEmulator) | Sega Mega Drive | none | 2 or 35 | GPL-3.0 |
| [PC Engine](https://github.com/KureIchiro/ESP32-FabGL-PCEEmulator) | NEC PC Engine, HuCard only | none | 2 or 35 | GPL-3.0 |
| [PC-88](https://github.com/KureIchiro/ESP32-FabGL-88SREmulator) | NEC PC-8801mkIISR | ROMs | 2 or 35 | MIT cores and FabGL |
| [Sharp X1](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) | Sharp X1 (CZ-800C) | ROMs | 2 or 35 | MIT cores and FabGL |
| [X1turbo](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) | Sharp X1turbo | ROMs | 2 or 35 | MIT cores and FabGL |
| [MZ-2500](https://github.com/KureIchiro/ESP32-FabGL-MZ25Emulator) | Sharp MZ-2500 (SuperMZ) | ROM | 2 or 35 | MIT cores and FabGL |

## Adding one
1. **The line**: copy the one of its card into `loader.ini`; each number, from 1 to 32, only once. The
   next start creates its folder in `/.loader/firmwares`.
2. **The images**: in the WiFi mode, *News* → *Look for versions*. Those whose line has no repository are
   copied by hand into their folder as `<name>.<version>.bin`, such as
   `/.loader/firmwares/coco/CoCo.0.24.0.bin`.
3. **The logo**: in the WiFi mode, *Emulators* → the emulator → *Change logo*, with the image of its card
   ([all of them](../extra-emulators/logos)). They were drawn for this page; ESPeccy has its own.

## Boards and GPIO
All of them use the common pins of these boards ([complete table](boards.md)): VGA on 21, 22 (red), 18, 19
(green), 4, 5 (blue), 23 and 15 (sync); PS/2 keyboard on 33 and 32; PS/2 mouse on 26 and 27; audio on 25;
microSD on 14 (CLK), 12 (MOSI) and 13 (CS).

- **microSD MISO**: it is what changes between boards, **2** on the TTGO VGA32, ESPectrum and RobGo-RG and
  **35** on the ESPectrum+, Olimex and RobGo-RG+. An emulator that only reads the 2 starts on the others
  but does not find its files.
- **PS/2 keyboard**: needed by all; only ESPeccy reads the ZX keyboard, that of the ESPectrum.
- **PSRAM**: needed by all but NES, Vectrex and the `nopsram` image of ESPeccy.
- **Video**: VGA; only ESPeccy has CRT modes.

## Cards

<details>
<summary><b>ESPeccy</b> · ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 with the ROM of the Interface 2</summary>

<img src="https://raw.githubusercontent.com/SplinterGU/ESPeccy/master/logos/ESPeccy.png" width="184" alt="ESPeccy">

| | |
|---|---|
| Emulates | ZX Spectrum 48K, 128K, +2A, Pentagon, TK90X, TK95; ZX81 with the ROM of the Interface 2 |
| Features | AY, beeper, Covox and Fuller sound, Kempston mouse, joysticks, loading and saving of real tapes, custom ROMs, VGA and CRT 15 kHz, menu in English, Spanish and Portuguese. Reads the ZX keyboard of the ESPectrum |
| Formats | `.sna` `.z80` `.sp` `.p` `.tap` `.tzx` `.trd` `.scl` |
| microSD MISO | tries 2 and 35: all the boards |
| On the card | nothing to prepare: the files, in any folder |
| Images | `complete_firmware.bin`, and `complete_firmware_nopsram.bin` for boards without PSRAM |
| Project | [SplinterGU/ESPeccy](https://github.com/SplinterGU/ESPeccy) |
| License | GPL-3.0 |

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
```

</details>

<details>
<summary><b>CoCo</b> · Tandy Color Computer 2 and 3</summary>

<img src="../extra-emulators/logos/coco.png" width="184" alt="CoCo">

| | |
|---|---|
| Emulates | Tandy Color Computer 2 and 3 |
| Features | floppy disks (WD1793), two hard disks of up to 512 MB, cartridges, Speech/Sound cartridge, DriveWire, US and Latin American keyboards, mouse as a joystick |
| Formats | cartridges `.ccc` `.rom`, floppy disks `.dsk` `.vdk`, hard disks `.vhd` |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | **CoCo 2**: `/roms/bas13.rom` and `/roms/extbas11.rom` (8 KB each). **CoCo 3**: `/roms/coco3.rom` (32 KB). **Both**: `/roms/disk11.rom` (8 KB), without which it does not start. Cartridges in `/carts` |
| Images | `firmware.bin` |
| Project | [reyco2000/TTGO-VGA32-COCO](https://github.com/reyco2000/TTGO-VGA32-COCO) |
| License | GPL-3.0 |

```
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
```

</details>

<details>
<summary><b>Apple II</b> · Apple ][+ and //e enhanced</summary>

<img src="../extra-emulators/logos/appleii.png" width="184" alt="Apple II">

| | |
|---|---|
| Emulates | Apple ][+ and //e enhanced |
| Features | two Disk II drives, ProDOS hard disk of up to 32 MB, Super Serial Card, WiFi, US, Latin American and ABNT2 keyboards, mouse as a joystick |
| Formats | `.dsk` `.do` `.po` `.nib` `.hdv` `.2mg` (not `.woz`) |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | **][+**: nothing. **//e**: `/roms/apple2e_enhanced.rom` (16 KB) and `/roms/apple2e_enhanced_video.rom` (4 KB). Serial card: `/roms/ssc.rom` (2 KB) |
| Images | `firmware.bin` |
| Project | [reyco2000/TTGO-VGA32-AppleII-Emu](https://github.com/reyco2000/TTGO-VGA32-AppleII-Emu) |
| License | MIT; the ROMs inside belong to others |

```
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/TTGO-VGA32-AppleII-Emu | firmware.bin
```

</details>

<details>
<summary><b>PC/XT</b> · PC with an 8088 and 256 to 704 KB</summary>

<img src="../extra-emulators/logos/pcxt.png" width="184" alt="PC/XT">

| | |
|---|---|
| Emulates | PC with an 8088 and 256 to 704 KB |
| Features | CGA, Hercules and EGA, PC speaker and AdLib, PS/2 or serial mouse, runs MS-DOS and Windows 3.0; settings with Ctrl+Alt+Up. Its author asks for a 5 V, 2 A supply |
| Formats | hard disks `.img`, floppy disks `.img` `.ima` `.dsk` `.vfd` `.flp` |
| microSD MISO | by the chip: 2 with an ESP32-PICO-D4 (TTGO VGA32 v1.4), 35 with an ESP32-D0WDQ5 |
| On the card | hard disks in `/HD`, floppy disks in `/DISK`. No ROM needed |
| Images | `firmware.bin` |
| Project | [lgpf/xpc-esp32](https://github.com/lgpf/xpc-esp32) |
| License | GPL-3.0 |

```
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
```

</details>

<details>
<summary><b>Mac Plus</b> · Macintosh Plus with 1 MB</summary>

<img src="../extra-emulators/logos/macplus.png" width="184" alt="Mac Plus">

| | |
|---|---|
| Emulates | Macintosh Plus with 1 MB |
| Features | 512×342 centred in 640×480, keyboard and mouse, both needed |
| Formats | a disk image with System 6 (HFS) |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | in the root: `vMAC.ROM` (Mac Plus ROM v3, 128 KB) and `disk.img` |
| Images | `firmware.bin` |
| Project | [reyco2000/TTGO-VGA32_Macintosh](https://github.com/reyco2000/TTGO-VGA32_Macintosh) |
| License | MIT |

```
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGO-VGA32_Macintosh | firmware.bin
```

</details>

<details>
<summary><b>MC-1000</b> · CCE MC-1000, a Brazilian computer with a Z80</summary>

<img src="../extra-emulators/logos/mc1000.png" width="184" alt="MC-1000">

| | |
|---|---|
| Emulates | CCE MC-1000, a Brazilian computer with a Z80 |
| Features | MC6847 video, AY sound, US and ABNT2 keyboards, joysticks on the keyboard, menu with F1 |
| Formats | `.cas` `.bin` `.txt` `.bas` |
| microSD MISO | tries 2 and 35: all the boards |
| On the card | `/MC-1000/ROMS/MC-1000.ROM` (16 KB). The rest in `/MC-1000/CAS`, `/MC-1000/BIN` and `/MC-1000/TXT` |
| Images | `firmware.bin` |
| Project | [ESP-WORKS/TTGO-VGA32-MC-1000](https://github.com/ESP-WORKS/TTGO-VGA32-MC-1000) |
| License | MIT (its own code), with parts of others |

```
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
```

</details>

<details>
<summary><b>C64</b> · Commodore 64 PAL</summary>

<img src="../extra-emulators/logos/esp32-c64-fabgl2.png" width="184" alt="C64">

| | |
|---|---|
| Emulates | Commodore 64 PAL |
| Features | SID 6581 and 8580, four save slots, screenshots, file manager over WiFi, Bluetooth LE keyboard, mouse and pad, 14 keyboard maps, menu with F12. Without fast loaders |
| Formats | `.prg` `.t64` `.d64` `.d81` `.crt` |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | the files, in `/c64` |
| Images | the image of the app of each release |
| Project | [Cx64/esp32-c64-fabgl2](https://github.com/Cx64/esp32-c64-fabgl2) |
| License | GPL-3.0 |

```
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
```

</details>

<details>
<summary><b>Classic99</b> · Texas Instruments TI-99/4A with 32 KB</summary>

<img src="../extra-emulators/logos/classic99.png" width="184" alt="Classic99">

| | |
|---|---|
| Emulates | Texas Instruments TI-99/4A with 32 KB |
| Features | TMS9918A video, TMS9919 sound, speech synthesizer, three disk drives, six keyboard layouts, menu with F12 |
| Formats | cartridges `.BIN` (ending in C, D, G, 8 or 9), disks `.dsk` of 90, 180 and 360 KB |
| microSD MISO | by the chip: 2 with an ESP32-PICO-D4 (TTGO VGA32 v1.4), 35 with an ESP32-D0WDQ5 |
| On the card | `/ti99/rom/994AROM.BIN` (8 KB) and `/ti99/rom/994AGROM.BIN` (24 KB); `DISK.BIN` for disks and `SPCHROM.BIN` for speech. Cartridges in `/ti99/carts`, disks in `/ti99/disks` |
| Images | the image of the app of each release |
| Project | [reyco2000/TTGO-VGA32-TI994A-EMULATOR](https://github.com/reyco2000/TTGO-VGA32-TI994A-EMULATOR) |
| License | the one of Classic99, restrictive |

```
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/TTGO-VGA32-TI994A-EMULATOR |
```

</details>

<details>
<summary><b>Amiga 500</b> · Commodore Amiga 500 (OCS)</summary>

<img src="../extra-emulators/logos/amiga.png" width="184" alt="Amiga 500">

| | |
|---|---|
| Emulates | Commodore Amiga 500 (OCS) |
| Features | a free Kickstart inside ([KickSlopStart](https://github.com/Thaolia/KickSlopStart)), mouse; the button of the TTGO VGA32 (GPIO 36) changes the disk |
| Formats | `.adf` of 880 KB |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | the disks, in the root; `wb.adf` is inserted at start-up. FAT16 or FAT32 card |
| Images | `VGA32-amiga-kss-kickonly.bin` |
| Project | [Thaolia/VGA32-amiga](https://github.com/Thaolia/VGA32-amiga) |
| License | MIT (its own code) |

```
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
```

</details>

<details>
<summary><b>NES</b> · Nintendo Entertainment System</summary>

<img src="../extra-emulators/logos/nes.png" width="184" alt="NES">

| | |
|---|---|
| Emulates | Nintendo Entertainment System |
| Features | keys Z, X, Enter and Space, Esc to reset |
| Formats | `.nes` |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | the games, in the root |
| Images | `firmwareNES.bin` |
| Project | [foky26/Anemoia_TTGO_VGA](https://github.com/foky26/Anemoia_TTGO_VGA) |
| License | GPL-3.0 |

```
extra_emulator10=nes | NES | Nintendo NES | | foky26/Anemoia_TTGO_VGA | firmwareNES.bin
```

</details>

<details>
<summary><b>Master System</b> · Sega Master System and Game Gear</summary>

<img src="../extra-emulators/logos/sms.png" width="184" alt="Master System">

| | |
|---|---|
| Emulates | Sega Master System and Game Gear |
| Features | keys Z, X, Enter and Space, Esc to reset |
| Formats | `.sms` `.gg` |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | the games, in the root |
| Images | `firmwareSMS.bin` |
| Project | [foky26/SMS_TTGO_VGA](https://github.com/foky26/SMS_TTGO_VGA) |
| License | GPL-3.0 |

```
extra_emulator11=sms | Master System | Sega 8 bits | Master System · Game Gear | foky26/SMS_TTGO_VGA | firmwareSMS.bin
```

</details>

<details>
<summary><b>Atari 800</b> · Atari 800 and 800XL</summary>

<img src="../extra-emulators/logos/ttgo-vga32-atari800.png" width="184" alt="Atari 800">

| | |
|---|---|
| Emulates | Atari 800 and 800XL |
| Features | NTSC and PAL, US, Latin American, Italian and ABNT2 keyboards, mouse as a joystick |
| Formats | `.atr` `.xex` `.rom` `.car` |
| microSD MISO | 2 only: TTGO VGA32, ESPectrum, RobGo-RG |
| On the card | `/atari/roms/ATARIXL.ROM` (16 KB); optional `ATARIBAS.ROM` (8 KB), `ATARIOSB.ROM` and `ATARIOSA.ROM` (10 KB). The rest in `/atari` |
| Images | the image of the app of each release |
| Project | [reyco2000/TTGO-VGA32-ATARI-800](https://github.com/reyco2000/TTGO-VGA32-ATARI-800) |
| License | GPL-3.0 |

```
extra_emulator12=ttgo-vga32-atari800 | Atari 800 | Atari 8 bits | | reyco2000/TTGO-VGA32-ATARI-800 |
```

</details>

<details>
<summary><b>Vectrex</b> · Vectrex</summary>

<img src="../extra-emulators/logos/vectrex.png" width="184" alt="Vectrex">

| | |
|---|---|
| Emulates | Vectrex |
| Features | 1024×768 in black and white, about half the speed (19 frames), no sound; does not need PSRAM |
| Formats | only the demo games inside the program |
| microSD MISO | does not use the card |
| On the card | nothing |
| Images | `ESP32/precompile/TinyVectrex.ino-0x10000.bin`, in the repository, copied by hand |
| Project | [rpsubc8/ESP32TinyVectrex](https://github.com/rpsubc8/ESP32TinyVectrex) |
| License | WTFPL |

```
extra_emulator13=vectrex | Vectrex | Vectrex | | |
```

</details>

<details>
<summary><b>Doom</b> · the PC game</summary>

<img src="../extra-emulators/logos/doom.png" width="184" alt="Doom">

| | |
|---|---|
| Emulates | the PC game |
| Features | Doom, Doom II and Freedoom, sound on GPIO 25 and 26 |
| Formats | `.wad` |
| microSD MISO | tries 2 and 35: all the boards |
| On the card | one in the root: `doom1.wad`, `doom.wad`, `doom2.wad`, `freedoom1.wad` or `freedoom2.wad` |
| Images | none published: compiled with PlatformIO |
| Project | [fg1998/DOOM-for-ESP32-VGA](https://github.com/fg1998/DOOM-for-ESP32-VGA) |
| License | GPL-3.0 |

```
extra_emulator14=doom | Doom | PC | Doom · Doom II · Freedoom | | |
```

</details>

### The ones of KureIchiro
Nine emulators with the same base. What they have in common:

- **Images**: in `Emulators-PSRAM-enabled.zip` of the [releases of their launcher](https://github.com/KureIchiro/ESP32-FabGL-EmuLauncher/releases), copied
  by hand. Those of `Emulators-PSRAM-disabled.zip` are about 20 % faster, but need a chip of revision 3: they
  do not work on the TTGO VGA32 with revision 1. The log of the loader says the revision (`chip rev`).
- **microSD MISO**: chosen in their boot menu, *SD*; each one remembers it.
- **Pads**: with a serial converter of their author on GPIO 39 (and 34 for the second one).

<details>
<summary><b>MSX</b> · MSX1</summary>

<img src="../extra-emulators/logos/msx.png" width="184" alt="MSX">

| | |
|---|---|
| Emulates | MSX1 |
| Features | optional FM-PAC sound |
| Formats | `.rom` `.dsk` |
| On the card | `/MSX1/MSX.ROM` (32 KB; C-BIOS does not work); optional `DISK.ROM` and `FMPAC.ROM`. Games in `/MSX1/ROM` and `/MSX1/DISK` |
| Project | [KureIchiro/ESP32-FabGL-MSX2Emulator](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) |
| License | MIT and fMSX parts; terms in its source |

```
extra_emulator15=msx | MSX | MSX | MSX1 | | |
```

</details>

<details>
<summary><b>MSX2</b> · MSX2 and MSX2+</summary>

<img src="../extra-emulators/logos/msx2.png" width="184" alt="MSX2">

| | |
|---|---|
| Emulates | MSX2 and MSX2+ |
| Features | FM-PAC, mouse; the mapper goes in the name of the ROM: `(K)`, `(KS)`, `(A8)`, `(A16)`, `(R)` |
| Formats | `.rom` `.dsk` |
| On the card | in `/MSX2`: `MSX2P.ROM` and `MSX2PEXT.ROM`, or `MSX2.ROM` and `MSX2EXT.ROM`, or C-BIOS; optional `DISK.ROM`, `FMPAC.ROM`, `KANJI.ROM`. Games in `/MSX2/ROM` and `/MSX2/DISK` |
| Project | [KureIchiro/ESP32-FabGL-MSX2Emulator](https://github.com/KureIchiro/ESP32-FabGL-MSX2Emulator) |
| License | MIT cores and FabGL (GPL-3.0); terms in its source |

```
extra_emulator16=msx2 | MSX2 | MSX | MSX2 · MSX2+ | | |
```

</details>

<details>
<summary><b>Mark III</b> · Sega Mark III, Master System and SG-1000</summary>

<img src="../extra-emulators/logos/markiii.png" width="184" alt="Mark III">

| | |
|---|---|
| Emulates | Sega Mark III, Master System and SG-1000 |
| Features | FM sound unit |
| Formats | `.sms` `.sg` |
| On the card | games in `/SMS/ROM` |
| Project | [KureIchiro/ESP32-FabGL-SMSEmulator](https://github.com/KureIchiro/ESP32-FabGL-SMSEmulator) |
| License | MIT and fMSX parts; terms in its source |

```
extra_emulator17=markiii | Mark III | Sega 8 bits | Mark III · Master System · SG-1000 | | |
```

</details>

<details>
<summary><b>Mega Drive</b> · Sega Mega Drive</summary>

<img src="../extra-emulators/logos/megadrive.png" width="184" alt="Mega Drive">

| | |
|---|---|
| Emulates | Sega Mega Drive |
| Features | two pads of three buttons, games of up to 3.5 MB |
| Formats | `.md` `.gen` `.bin` `.smd` |
| On the card | games in `/MD/ROM` |
| Project | [KureIchiro/ESP32-FabGL-MDEmulator](https://github.com/KureIchiro/ESP32-FabGL-MDEmulator) |
| License | GPL-3.0 |

```
extra_emulator18=megadrive | Mega Drive | Sega Mega Drive | | | |
```

</details>

<details>
<summary><b>PC Engine</b> · NEC PC Engine, HuCard only</summary>

<img src="../extra-emulators/logos/pcengine.png" width="184" alt="PC Engine">

| | |
|---|---|
| Emulates | NEC PC Engine, HuCard only |
| Features | two pads, games of up to 4 MB |
| Formats | `.pce` |
| On the card | games in `/PCE/ROM` |
| Project | [KureIchiro/ESP32-FabGL-PCEEmulator](https://github.com/KureIchiro/ESP32-FabGL-PCEEmulator) |
| License | GPL-3.0 |

```
extra_emulator19=pcengine | PC Engine | NEC PC Engine | | | |
```

</details>

<details>
<summary><b>PC-88</b> · NEC PC-8801mkIISR</summary>

<img src="../extra-emulators/logos/pc88.png" width="184" alt="PC-88">

| | |
|---|---|
| Emulates | NEC PC-8801mkIISR |
| Features | 640×400 at 55 Hz, FM sound (OPNA) |
| Formats | `.d88` |
| On the card | in `/PC88`: `N88.ROM`; `DISK.ROM` for disks; optional `N88_0.ROM` to `N88_3.ROM`, `N80.ROM`, `KANJI1.ROM` |
| Project | [KureIchiro/ESP32-FabGL-88SREmulator](https://github.com/KureIchiro/ESP32-FabGL-88SREmulator) |
| License | MIT cores and FabGL (GPL-3.0); terms in its source |

```
extra_emulator20=pc88 | PC-88 | NEC PC-8801 | PC-8801mkIISR | | |
```

</details>

<details>
<summary><b>Sharp X1</b> · Sharp X1 (CZ-800C)</summary>

<img src="../extra-emulators/logos/x1.png" width="184" alt="Sharp X1">

| | |
|---|---|
| Emulates | Sharp X1 (CZ-800C) |
| Features | FM sound board (YM2151), mouse |
| Formats | `.d88` `.2d` `.fd` |
| On the card | in `/X1`: `IPL.ROM` (4 KB) and `FONT.ROM` (2 KB) |
| Project | [KureIchiro/ESP32-FabGL-X1Emulator](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) |
| License | MIT cores and FabGL (GPL-3.0); terms in its source |

```
extra_emulator21=x1 | Sharp X1 | Sharp X1 | | | |
```

</details>

<details>
<summary><b>X1turbo</b> · Sharp X1turbo</summary>

<img src="../extra-emulators/logos/x1turbo.png" width="184" alt="X1turbo">

| | |
|---|---|
| Emulates | Sharp X1turbo |
| Features | the ones of the X1 |
| Formats | `.d88` `.2d` `.fd` |
| On the card | in `/X1/BIOS`: `IPLROM.X1T` (32 KB) and `FNT0808.X1`; optional `FNT0816.X1` and `FNT1616.X1` |
| Project | [KureIchiro/ESP32-FabGL-X1Emulator](https://github.com/KureIchiro/ESP32-FabGL-X1Emulator) |
| License | MIT cores and FabGL (GPL-3.0); terms in its source |

```
extra_emulator22=x1turbo | X1turbo | Sharp X1 | X1turbo | | |
```

</details>

<details>
<summary><b>MZ-2500</b> · Sharp MZ-2500 (SuperMZ)</summary>

<img src="../extra-emulators/logos/mz2500.png" width="184" alt="MZ-2500">

| | |
|---|---|
| Emulates | Sharp MZ-2500 (SuperMZ) |
| Features | 640×400 with 16 colours, two pads, mouse |
| Formats | `.d88` |
| On the card | in `/MZ25`: `IPL.ROM` (32 KB); optional `KANJI.ROM`, `DICT.ROM`, `PHONE.ROM` |
| Project | [KureIchiro/ESP32-FabGL-MZ25Emulator](https://github.com/KureIchiro/ESP32-FabGL-MZ25Emulator) |
| License | MIT cores and FabGL (GPL-3.0); terms in its source |

```
extra_emulator23=mz2500 | MZ-2500 | Sharp MZ | MZ-2500 | | |
```

</details>

<details>
<summary><b>All the lines together</b></summary>

```
extra_emulator1=especcy | ESPeccy | ZX Spectrum | 48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM) | SplinterGU/ESPeccy | complete_firmware.bin, complete_firmware_nopsram.bin:nopsram
extra_emulator2=coco | CoCo | Tandy CoCo | CoCo 2 · CoCo 3 | reyco2000/TTGO-VGA32-COCO | firmware.bin
extra_emulator3=appleii | Apple II | Apple II | II · II+ · IIe | reyco2000/TTGO-VGA32-AppleII-Emu | firmware.bin
extra_emulator4=pcxt | PC/XT | IBM PC/XT | CGA · Hercules · EGA | lgpf/xpc-esp32 | firmware.bin
extra_emulator5=macplus | Mac Plus | Macintosh | | reyco2000/TTGO-VGA32_Macintosh | firmware.bin
extra_emulator6=mc1000 | MC-1000 | CCE MC-1000 | | ESP-WORKS/TTGO-VGA32-MC-1000 | firmware.bin
extra_emulator7=esp32-c64-fabgl2 | C64 | Commodore 64 | | Cx64/esp32-c64-fabgl2 |
extra_emulator8=classic99 | Classic99 | TI-99/4A | | reyco2000/TTGO-VGA32-TI994A-EMULATOR |
extra_emulator9=amiga | Amiga 500 | Amiga | | Thaolia/VGA32-amiga | VGA32-amiga-kss-kickonly.bin
extra_emulator10=nes | NES | Nintendo NES | | foky26/Anemoia_TTGO_VGA | firmwareNES.bin
extra_emulator11=sms | Master System | Sega 8 bits | Master System · Game Gear | foky26/SMS_TTGO_VGA | firmwareSMS.bin
extra_emulator12=ttgo-vga32-atari800 | Atari 800 | Atari 8 bits | | reyco2000/TTGO-VGA32-ATARI-800 |
extra_emulator13=vectrex | Vectrex | Vectrex | | |
extra_emulator14=doom | Doom | PC | Doom · Doom II · Freedoom | | |
extra_emulator15=msx | MSX | MSX | MSX1 | | |
extra_emulator16=msx2 | MSX2 | MSX | MSX2 · MSX2+ | | |
extra_emulator17=markiii | Mark III | Sega 8 bits | Mark III · Master System · SG-1000 | | |
extra_emulator18=megadrive | Mega Drive | Sega Mega Drive | | | |
extra_emulator19=pcengine | PC Engine | NEC PC Engine | | | |
extra_emulator20=pc88 | PC-88 | NEC PC-8801 | PC-8801mkIISR | | |
extra_emulator21=x1 | Sharp X1 | Sharp X1 | | | |
extra_emulator22=x1turbo | X1turbo | Sharp X1 | X1turbo | | |
extra_emulator23=mz2500 | MZ-2500 | Sharp MZ | MZ-2500 | | |
```

</details>

## Other images
They are not emulators, but the loader starts and recognises them all the same.

**DrESPcast**: the joke of RetroESPMachine for 28 December 2026, the Spanish April Fools' Day. It
emulates no console and does not ask for PSRAM. The image is copied as
`/.loader/firmwares/drespcast/DrESPcast.1.bin`.

<img src="../extra-emulators/logos/drespcast.png" width="184" alt="DrESPcast">

```
extra_emulator24=drespcast | DrESPcast | Joke | | | |
```

## Not supported

| Project | Emulates | License | Reason |
|---|---|---|---|
| [foky26/Retro-Gamer](https://github.com/foky26/Retro-Gamer) | several consoles | GPL-3.0 | 2006 KB: it does not fit in a slot of 1920 KB. It fits in the large ones of a 16 MB board, but only reads the card on MISO 2 |
| [UfkuAcik/Retro-Gamer](https://github.com/UfkuAcik/Retro-Gamer) | several consoles | GPL-2.0 | 3010 KB: only fits in the joined slot of a 16 MB board; made for the Olimex, of 4 MB |
| [foky26/msxemul](https://github.com/foky26/msxemul) | MSX | GPL-3.0 | needs a SPIFFS partition of 1.4 MB |
| [bastetfurry/ESPPC](https://github.com/bastetfurry/ESPPC) | PC | GPL-3.0 | needs a SPIFFS partition of 2.2 MB |
| [ESP-WORKS/TTGO-VGA32-ORIC](https://github.com/ESP-WORKS/TTGO-VGA32-ORIC) | Oric | — | copies the tapes to an FFat partition of its own |
| [leomanes/TTGO-VGA32-MSX2-Turbo](https://github.com/leomanes/TTGO-VGA32-MSX2-Turbo) | MSX2 | — | two programs, each in its partition |
| [Stan6314](https://github.com/Stan6314) | PMD-85, PMI-80, SAPI-1, ZX81 | GPL-3.0 | the tapes go in SPIFFS, and there is no compiled image |
| [KureIchiro/ESP32-FabGL-EmuLauncher](https://github.com/KureIchiro/ESP32-FabGL-EmuLauncher) | launcher | — | it is a launcher, not an emulator; its emulators can be added one by one |

retro-go, esp-box-emu, esplay and the emulators for the Cardputer are for other hardware (screen, buttons and sound of each device).

## Candidates
Not tested yet. With a published image that fits:

| Project | Emulates | License | Notes |
|---|---|---|---|
| [ESP-WORKS/TTGO-VGA32-APPLE2](https://github.com/ESP-WORKS/TTGO-VGA32-APPLE2) | Apple II | — | 469 KB; reads the card on MISO 2 and 35; `.dsk` `.nib` |
| [rpsubc8/ESP32TinyElkulator](https://github.com/rpsubc8/ESP32TinyElkulator) | Acorn Electron | WTFPL | 785 and 1105 KB; only its demo games, does not read the card |
| [rpsubc8/ESP32TinyFairChild](https://github.com/rpsubc8/ESP32TinyFairChild) | Fairchild Channel F | WTFPL | 274 KB; only its demo games, does not read the card |
| [rpsubc8/ESP32TinyChip8](https://github.com/rpsubc8/ESP32TinyChip8) | CHIP-8 | WTFPL | 263 KB; only its demo games, does not read the card |
| [rpsubc8/ESP32TinyUzebox](https://github.com/rpsubc8/ESP32TinyUzebox) | Uzebox | WTFPL | 316 KB; only its demo games, does not read the card |
| [rpsubc8/ESP32TinyZXSpectrum](https://github.com/rpsubc8/ESP32TinyZXSpectrum) | ZX Spectrum | WTFPL | 1.2 to 1.5 MB; only its demo games, does not read the card |

<details>
<summary><b>Without a published image</b>: they have to be compiled first</summary>

| Project | Emulates | License |
|---|---|---|
| [ESP-WORKS/Gameboy_TTGO_VGA32](https://github.com/ESP-WORKS/Gameboy_TTGO_VGA32) | Game Boy | GPL-3.0 |
| [ESP-WORKS/NES_TTGO_VGA32](https://github.com/ESP-WORKS/NES_TTGO_VGA32) | NES | — |
| [ESP-WORKS/TTGO-VGA32-ZX81](https://github.com/ESP-WORKS/TTGO-VGA32-ZX81) | ZX81 | — |
| [ESP-WORKS/TTGO-VGA32-C64](https://github.com/ESP-WORKS/TTGO-VGA32-C64) | Commodore 64 | — |
| [rpsubc8/esp32gameboy](https://github.com/rpsubc8/esp32gameboy) | Game Boy | WTFPL |
| [rpsubc8/ESP32TinyNesMaster](https://github.com/rpsubc8/ESP32TinyNesMaster) | NES | WTFPL |
| [rpsubc8/ESP32TinyC64](https://github.com/rpsubc8/ESP32TinyC64) | Commodore 64 | WTFPL |
| [rpsubc8/ESP32TinyCPC](https://github.com/rpsubc8/ESP32TinyCPC) | Amstrad CPC | WTFPL |
| [rpsubc8/ESP32TinyFake86](https://github.com/rpsubc8/ESP32TinyFake86) | PC/XT | WTFPL |
| [rpsubc8/ESP32TinyMame](https://github.com/rpsubc8/ESP32TinyMame) | MAME | — |
| [RafaGS/ESP32TinyCMAX](https://github.com/RafaGS/ESP32TinyCMAX) | Commodore MAX Machine | — |
| [joe4CZ/ESPCW](https://github.com/joe4CZ/ESPCW) | Amstrad PCW | GPL-3.0 |
| [OulanB/OricVGA32](https://github.com/OulanB/OricVGA32) | Oric | GPL-3.0 |
| [xuodor/ttgo-vga32-spc1000](https://github.com/xuodor/ttgo-vga32-spc1000) | Samsung SPC-1000 | MIT |
| [reyco2000/TTGO-VGA32-ZAXXON](https://github.com/reyco2000/TTGO-VGA32-ZAXXON) | Zaxxon | — |
| [Zille9/KC87_SBC](https://github.com/Zille9/KC87_SBC) | Robotron KC87 | — |
| [Zille9/KC85_4_SBC](https://github.com/Zille9/KC85_4_SBC) | KC85/4 | — |
| [basara767676/PC8801FabGL](https://github.com/basara767676/PC8801FabGL) | NEC PC-8801 | GPL-3.0 |
| [basara767676/PC8001FabGL](https://github.com/basara767676/PC8001FabGL) | NEC PC-8001 | GPL-3.0 |
| [bellTanTan/n80FabGL](https://github.com/bellTanTan/n80FabGL) | NEC PC-8001 | GPL-3.0 |
| [tomm/one-headed-dog](https://github.com/tomm/one-headed-dog) | Cerberus 2100 | MIT |

</details>

A license of — means that the repository does not state one. Any other emulator whose image fits
(`tools/check_firmware.py` says OK) is added the same way.
