# Boards and GPIO

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · [Menu](menu.md) · [Controllers](controllers.md) · **Boards** · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/boards.md)

## Boards recognised
The loader finds out which board it runs on at start-up, in this order, and shows its name at the
foot of the menu and on the web page:

| Board | How it is recognised |
|---|---|
| ESPectrum+ | its keyboard chip (MCP23017) answers on the I2C bus |
| RobGo-RG+ | the card answers on the Olimex pins and a device answers on its second PS/2 port (clock on GPIO 2) |
| Olimex ESP32-SBC-FabGL | the card answers on its pins (MISO on GPIO 35) |
| ESPectrum (Antonio Villena), with or without PSRAM | a ZX Spectrum keyboard is connected |
| Lilygo TTGO VGA32 | the card answers on its pins (MISO on GPIO 2) |

The RobGo-RG (without +) is not told apart from the others. The values read are in the log (`board`
line).

A RobGo-RG+ with nothing connected to its second PS/2 port is taken for an Olimex, whose second port is on other
pins. If its keyboard does not answer in the loader, set `ps2_port2=off`. In the emulator, see
[Board](emulator-settings.md#board).

`ps2_port2=off` in `loader.ini` makes the loader leave the second PS/2 port alone.

## Compatibility
### What each board can do
| | ESPectrum+ | ESPectrum | Lilygo TTGO VGA32 | Olimex ESP32-SBC-FabGL | [RobGo-RG+](#robgo-rg) |
|---|:---:|:---:|:---:|:---:|:---:|
| **Flash** | 16 MB | 4 MB | 4 MB | 4 MB | 4 MB |
| **PSRAM** | ✅ | depends on the unit | 8 MB on the v1.4; none on earlier ones | 8 MB | ✅ |
| **Video** | VGA and HDMI | VGA | VGA | VGA | VGA and composite |
| **[Emulators loaded at once](menu.md#flash-slots)** | up to 7 | 1 | 1 | 1 | 1 |
| **[Bluetooth](controllers.md#bluetooth)** | ✅ | only in the main menu | only in the main menu | only in the main menu | only in the main menu |
| **[ZX keyboard](controllers.md#zx-spectrum-keyboard)** | ✅ | ✅ | ❌ | ❌ | ✅ |
| **Sound** | stereo | mono | mono | mono | stereo |
| **Where to get it** | [Telegram group](https://t.me/RETROESPMachine) | no longer made | [LilyGO](https://www.lilygo.cc/products/fabgl-vga32) and other shops | [Olimex](https://www.olimex.com/Products/Retro-Computers/ESP32-SBC-FabGL/open-source-hardware) and other shops | [Telegram group](https://t.me/RETROESPMachine) |

- **When buying a Lilygo**, it has to be the v1.4. Earlier ones have no PSRAM, and without it ESPectrum from 1.5.pr4,
  CPCESP and MSPX do not run.
- **Emulators loaded at once.** They stay in the flash and start without flashing again. The ESPectrum+ holds ESPectrum,
  CPCESP, MSPX and up to four small [extra emulators](extra-emulators.md), or fewer when they are big.
- **Bluetooth.** To use it with WiFi on as well, the board needs PSRAM and an ESP32 of revision 3, both shown on the
  [information screen](menu.md#board-information) (I key). A unit of another board that has them can do it too. Without
  them, Bluetooth goes off on entering WiFi and comes back on leaving it.
- **ESPectrum without PSRAM.** With many emulators on the card, the menu starts without Bluetooth.
- **Other input devices.** Every board takes Bluetooth pads and keyboards, a PS/2 keyboard and mouse, and DB9 joysticks
  with an [adapter](controllers.md#db9-joysticks). The RobGo-RG+ also has [its own joystick connector](#robgo-rg).
- **PS/2 ports.** The Lilygo, the Olimex and the RobGo-RG+ have two: the keyboard on one, and the mouse or the
  adapter on the other. The ESPectrum and the ESPectrum+ use only one, for one device at a time. The ESPectrum has two
  USB-A sockets, but its ZX keyboard takes the pins of the second port.

### Emulators and boards
| Emulator | Board without PSRAM | Board with PSRAM | Keyboard of the ESPectrum | Keyboard of the ESPectrum+ |
|---|---|---|---|---|
| ESPectrum up to 1.0 rc1 | no | no | | |
| ESPectrum from 1.0 rc2 to 1.5.pr3 | yes | yes | yes | no |
| ESPectrum from 1.5.pr4 | no | yes | yes | yes |
| CPCESP from 0.84 to 0.90 | no | yes | yes | no |
| CPCESP from 1.0.rc1 | no | yes | yes | yes |
| MSPX | no | yes | no | no |
| [Extra emulators](extra-emulators.md) | only ESPeccy | yes | see its author | see its author |

- Where the keyboard of the board is not read, a PS/2 one is needed.
- Of the extra emulators, the loader only knows what their image says: it may not warn that one needs PSRAM.
- The [web page](wifi.md#emulators) says, for each emulator, which versions of the card do not run on the board.
- What the loader sets up in each emulator is apart: see [Integrations](emulator-settings.md#integrations).

### What can run
When a version cannot run, or not fully, the menu says so next to its name:

| Warning | Meaning |
|---|---|
| `old partitions` (red) | it is not flashed. It is ESPectrum 1.0 rc1 or earlier, which keeps its files in a partition of the flash that does not exist here ([details](technical.md#layouts-of-the-official-images)). 1.0 rc2, rc3 and 1.0 can run |
| `needs PSRAM` (red) | it is not flashed: the board has no PSRAM and that version needs it. Every version of CPCESP does |
| `not compatible` (red) | it cannot be used: it is an image inside a zip the loader cannot read (encrypted, ZIP64, or with a compression other than deflate) |
| `no ZX keyboard` (amber) | it starts, but does not read the keyboard of the ESPectrum+: a PS/2 one is needed |

**Size.** The program of an emulator can take **1920 KB** at most (up to 4544 KB for the extra emulators on a board with
[flash slots](menu.md#flash-slots)). If it is bigger, the loader shows
*Firmware too big for the slot* with both sizes and does not flash it. The file itself can be bigger,
because official images also carry a bootloader that is not flashed: the one of ESPectrum 1.5.pr4 takes
2042 KB, and its program 1786 KB.

## GPIO reference
The pins of each board as ESPectrum 1.5, CPCESP 1.0 and MSPX 0.1 use them. The map depends on the
board, not on the emulator; what MSPX lacks is [below](#differences-in-mspx).

**The same on every board**

| Function | GPIO | Use |
|---|---|---|
| VGA red (high, low bit) | 22, 21 | output |
| VGA green (high, low bit) | 19, 18 | output |
| VGA blue (high, low bit) | 5, 4 | output |
| VGA HSync, VSync | 23, 15 | output |
| microSD MOSI, CLK, CS | 12, 14, 13 | output |
| PS/2 port 1 clock, data | 33, 32 | input and output |

**microSD, audio and keyboard**

| Board | microSD MISO (input) | Audio (output) | PS/2 port 2 clock, data (input and output) | Keyboard of the board |
|---|---|---|---|---|
| Lilygo TTGO VGA32 | 2 | 25, mono | 26, 27 | |
| Olimex ESP32-SBC-FabGL | 35 | 25, mono | 26, 27 | |
| ESPectrum, with or without PSRAM | 2 | 25, mono | | ZX membrane |
| ESPectrum+ | 35 | left 26, right 25 | | MCP23017 |
| RobGo-RG | 2 | 25, mono | 26, 27 | |
| RobGo-RG+ | 35 | left 26, right 25 | 2, 27 | TK or ZX, turned into PS/2 |

| Keyboard of the board | Signal | GPIO | Use |
|---|---|---|---|
| ZX membrane | clock, load, data of the rows | 0, 26, 27 | output |
| ZX membrane | columns | 3, 34, 35, 36, 39 | input |
| MCP23017 (I2C, address 0x20) | SDA | 27 | input and output |
| MCP23017 (I2C, address 0x20) | SCL | 0 | output |

**Audio input (EAR) and reset button** (inputs). Where there are several, the GPIO is chosen in the
menu of the emulator.

| Board | EAR | Reset button |
|---|---|---|
| Lilygo TTGO VGA32 | 26, 27, 34 or 39 | 34, 36 (button on the board) or 39 |
| Olimex ESP32-SBC-FabGL | 26, 27, 34 or 39 | 34 or 39 |
| ESPectrum without PSRAM | 3, 16, 17, 32 or 33 | none (not confirmed in ESPectrum 1.5) |
| ESPectrum with PSRAM | 3, 32 or 33 | none (not confirmed in ESPectrum 1.5) |
| ESPectrum+ | 36, fixed | 34, fixed |
| RobGo-RG, RobGo-RG+ | 34, fixed | 36, fixed |

**The button of the ESPectrum+, the RobGo-RG and the RobGo-RG+.** In the emulator, a short press is a reset or a pause, and a
long one restarts the board.

Some of these are shared: 26 and 27 with the second PS/2 port, 32 and 33 with the first, and 3 with
the ZX membrane.

### Input only and boot pins
- **Input only**: GPIO 34, 35, 36 and 39 of the ESP32 cannot be outputs and have no internal pull-up or
  pull-down. The other pins of these tables can be both.
- **Boot pins**: the ESP32 reads GPIO 0, 2, 5, 12 and 15 at power on to decide how it starts. Something
  connected to them that forces their level can keep the board from starting or from being flashed.

### Lilygo TTGO VGA32
From its [schematic](https://github.com/LilyGO/FabGL/blob/master/Schematic/vga32_v1.4.pdf):

| GPIO | What it is |
|---|---|
| 36 | button K1, with a 10 kΩ pull-up |
| 35 | battery voltage, through a 100 kΩ / 100 kΩ divider |
| 34, 39 | pins 5 and 6 of connector J2 |

| Pin of J2 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Signal | 12 | 14 | 13 | 2 | 34 | 39 | GND | 3.3 V |

Pins 1 to 4 are those of the microSD card: they are not free.

### Olimex ESP32-SBC-FabGL
From its [schematic](https://github.com/OLIMEX/ESP32-SBC-FabGL/blob/main/HARDWARE/Hardware-revision-B/ESP32-SBC-FabGL_Rev_B.pdf) (revision B):

| GPIO | What it is |
|---|---|
| 36 | interrupt of the I/O expander (CH32V003): not free for a reset button |
| 34, 39 | pins 6 and 8 of the Access Bus connector |
| 0, 2 | pins 7 and 5 of the Access Bus connector; both are boot pins |
| 12, 13, 14, 35 | the microSD card, shared with the I/O expander |
| 4, 5, 15, 18, 19, 21, 22, 23 | VGA, also on the LCD connector |

| Pin of Access Bus | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Signal | 5 V | 3.3 V | GND | EN (reset of the ESP32) | 2 | 34 | 0 | 39 |

### RobGo-RG+
A board by Miguel Roberto Soares, developed with Rodolfo Guerra for the cases of the TK90X, the TK95 and the ZX Spectrum.
From its manual (2025-2026):

| Connection | What it is |
|---|---|
| Keyboard | the connectors of the original keyboard of the TK or the ZX Spectrum (40 keys). A microcontroller turns it into PS/2 |
| *Keyboard Page* | button that changes the page of the keyboard. The LED is yellow on page 1 and green on page 2 |
| *Joystick* | DB9 joystick as Sinclair 1 (keys 6 to 0), or two with an external adapter (1 to 5 as well) |
| External and internal USB | PS/2, not USB: keyboard, mouse and others. A jumper (*USB_Int/Ext*) chooses which one is used |
| *VGA/RGB* | a jumper (*VGA-5V*) gives 5 V on pin 9, useful for SCART |
| *Video* | composite video, PAL or NTSC, chosen with jumpers |
| *MIC*, *EAR* | audio output and tape input (GPIO 34), with no extra circuit |
| Speakers | two amplified outputs on the board. Four jumpers choose mono or stereo |
| *Magic Button* | button for the emulator (GPIO 36): reset, NMI |
| Power | 7 to 24 V, 1.5 A or more, positive in the centre |

**The keyboard in the loader.** Letters and numbers are on page 1. Arrows and special keys are on page 2:

| Key on page 2 | Q, A, O, P | E | D | 1 | C | G |
|---|---|---|---|---|---|---|
| Same as | ↑ ↓ ← → | ESC | Del | F1 | Print Screen | F12 |

Enter works on both pages. With the *Keyboard Page* button held, a key acts as on the other page.

**The joystick in the loader.** It sends the keys 6 to 0: it does not move the menu, and 6 to 9
[boot an emulator](menu.md#number-keys) if there are that many.

**Installing over USB.** The board has no USB converter: it needs an ESP32 programmer on its *ESP32-Prog* pins or, with the
one of its author, on the external USB. To program over the external USB, the *External Programming* jumpers go on 1-2 and
the board **must not be connected to its power supply**; afterwards they go back to 2-3.

| Pin of *ESP32-Prog* | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| Signal | GPIO 0 | EN | GND | GPIO 3 (RX) | GPIO 1 (TX) | 3.3 V |

### Audio input circuit
To load tapes from a player or a phone, the TTGO VGA32 and the Olimex need a small circuit between the
jack and an input GPIO:

![Audio input circuit](../images/audio-input.svg)

| Circuit | TTGO VGA32 (J2) | Olimex (Access Bus) |
|---|---|---|
| 3.3 V | pin 8 | pin 2 |
| GND | pin 7 | pin 3 |
| GPIO 34 | pin 5 | pin 6 |
| GPIO 39 (instead of 34) | pin 6 | pin 8 |

- The two resistors hold the GPIO at half of 3.3 V, and the Zener diode limits the peaks: its band goes
  to the GPIO.
- The capacitors are 100 nF ceramic ones (marked 104).
- Take the supply from the 3.3 V pin, never from the 5 V one (pin 1 of the Access Bus).
- Choose the same GPIO in the option [Audio input](emulator-settings.md#audio-input) of the loader, or in the menu
  of the emulator.

Instead of building it, an **ESPear** can be used, a small board by jose.gal with an equivalent circuit. Its author publishes
the files to have it made:

| ESPear | Board | Audio | Reset button |
|---|---|---|---|
| [V3](https://jose.gal/ESPear-V3-&-ESPear-Micro/) | Lilygo TTGO VGA32 | GPIO 34 | GPIO 39 |
| [Micro](https://jose.gal/ESPear-V3-&-ESPear-Micro/) | Lilygo TTGO VGA32, with the input through its own jack | GPIO 34 | none |
| [for Olimex V3](https://jose.gal/ESPear-for-Olimex-V3/) | Olimex ESP32-SBC-FabGL | GPIO 34 | GPIO 39 |

### Differences in MSPX
- It does not know the RobGo-RG and RobGo-RG+.
- Its menu does not choose the GPIO of the audio input or of the reset button.
- It does not read the [ZX Spectrum keyboard](controllers.md#zx-spectrum-keyboard).
