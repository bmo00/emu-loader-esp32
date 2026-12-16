# Boards and GPIO

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · [Menu](menu.md) · [Controllers](controllers.md) · **Boards** · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/boards.md)

## Boards recognised
The loader finds out which board it runs on at start-up, in this order, and shows its name at the
foot of the menu and on the web page:

| Board | How it is recognised |
|---|---|
| ESPectrum+ | its keyboard chip (MCP23017) answers on the I2C bus |
| RobGo-RG+ | the card answers on the Olimex pins and the board sends a clock on GPIO 2 |
| Olimex ESP32-SBC-FabGL | the card answers on its pins (MISO on GPIO 35) |
| ESPectrum (Antonio Villena), with or without PSRAM | a ZX Spectrum keyboard is connected |
| Lilygo TTGO VGA32 | the card answers on its pins (MISO on GPIO 2) |

The RobGo-RG (without +) is not told apart from the others. The values read are in the log (`board`
line).

`ps2_port2=off` in `loader.ini` makes the loader leave the second PS/2 port alone.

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
| RobGo-RG | 2 | 25, mono | 26, 27 (not confirmed) | |
| RobGo-RG+ | 35 | left 26, right 25 | 2, 27 | |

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
- Choose the same GPIO in the menu of the emulator.

### Differences in MSPX
- It does not know the RobGo-RG and RobGo-RG+.
- Its menu does not choose the GPIO of the audio input or of the reset button.
- It does not read the [ZX Spectrum keyboard](controllers.md#zx-spectrum-keyboard).
