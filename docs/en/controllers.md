# Keyboards and controllers

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · [Menu](menu.md) · **Controllers** · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/controllers.md)

| What | Where it works | Needs |
|---|---|---|
| PS/2 keyboard | menu and WiFi mode | the first PS/2 port (on ESPectrum boards, the [USB-A socket](#usb-keyboards)) |
| ZX Spectrum keyboard | menu and WiFi mode | an ESPectrum, ESPectrum+ or RobGo-RG+ board |
| DB9 joysticks | menu and WiFi mode | a [DB9 adapter](#db9-joysticks) (DB9 to PS/2): ESPjoy, PowaJoy, PS2x2Pico-Joysticks |
| Bluetooth pads and keyboard | menu, and the emulators that have Bluetooth (ESPectrum 1.5, MSPX 0.1) | in the menu, nothing; in the emulators, a board with PSRAM |

### Marks on the screen
The foot of the menu shows a mark for each device found:

| Mark | Device |
|---|---|
| keyboard with a grey frame | PS/2 keyboard |
| grey keyboard with the rainbow | ZX Spectrum keyboard |
| keyboard with a blue frame | Bluetooth keyboard, connected |
| grey mouse | PS/2 mouse |
| stick | joystick on a DB9 adapter |
| Mega Drive pad | Mega Drive pad on a DB9 adapter |
| blue pad | Bluetooth pad |

A Mega Drive pad appears initially as a stick. It changes when a button exclusive to that pad is pressed: A,
START, MODE, X, Y or Z.

### Plugging in and out
Devices can be plugged in and out with the board on:

| Device | When it appears | When it goes |
|---|---|---|
| PS/2 mouse | when plugged in | a few seconds after it is unplugged |
| PS/2 keyboard there at power on | at power on | a few seconds after it is unplugged |
| PS/2 keyboard plugged in later | when a key is pressed | it stays |
| Joystick on a DB9 adapter | when a button is pressed | when a keyboard or a mouse takes its port |
| Bluetooth pad | when it connects | when it disconnects |

## Buttons of joysticks and pads
In the menu and in the WiFi mode each button has its function. On the other screens (options, questions,
lists, the on-screen keyboard), A is yes and B is back.

| DB9 joystick (Mega Drive) | Bluetooth pad | Menu | WiFi mode | Other screens |
|---|---|---|---|---|
| directions | D-pad or left stick | arrows | | arrows |
| A (fire) | A | boot | versions (update) | Enter: choose, yes |
| B | B | | back to the menu | ESC: back, no |
| START | START | options | | options |
| MODE | SELECT | WiFi mode | networks | |
| Y | Y | Bluetooth | | (Bluetooth pad: ESC) |
| Z | X | filter | | (Bluetooth pad: Enter) |
| C | CAPTURE | screenshot | screenshot | screenshot |

### Bluetooth pads by brand
The screens name the buttons as they are printed on the pad in use. The names of the table above are the ones of a pad
the loader does not recognise.

| Function in the menu | Xbox | Nintendo, 8BitDo | PlayStation 3 | PlayStation 4 | PlayStation 5 |
|---|---|---|---|---|---|
| boot (accept, on the other screens) | A | A | ✕ | ✕ | ✕ |
| back, on the other screens | B | B | ○ | ○ | ○ |
| options | ≡ | + | START | OPTIONS (≡) | Options (≡) |
| WiFi mode | View (two windows) | - | SELECT | SHARE | Create (three rays) |
| Bluetooth | Y | Y | △ | △ | △ |
| filter | X | X | □ | □ | □ |
| screenshot | SHARE | CAPTURE | | | MUTE |

- On Nintendo pads the letter counts, not the place: A, on the right, boots, and B, below, goes back. On the others the
  lower button boots.
- 8BitDo pads, and others, can say they are of another brand depending on the mode they are turned on in. The names are
  then the ones of that brand.
- Inside the emulators nothing changes: each one has its own buttons.

### Notes
- B does nothing in the menu, so that going back once too often does not open anything.
- X on a Mega Drive pad does nothing on purpose: it sits above A, and it was easy to boot an emulator by
  mistake.
- On some pads two buttons send the same. For example, the L of an 8BitDo M30 is its Z.
- The 8BitDo 64 works with its switch on **D**. On **S** it pairs, but its buttons do nothing.

**Atari joysticks.** They have one or two fire buttons, which the loader calls 1 and 2. For the other
functions, hold 2 and move the stick or press 1:

| Atari joystick | Menu | WiFi mode | Other screens |
|---|---|---|---|
| fire 1 | boot | versions (update) | Enter: choose, yes |
| fire 2 (alone) | options | back to the menu | ESC: back, no |
| fire 2 + up | WiFi mode | networks | |
| fire 2 + down | video mode | | |
| fire 2 + left | filter | | |
| fire 2 + right | Bluetooth | | |
| fire 2 + fire 1 | screenshot | screenshot | screenshot |

The screens show the buttons or keys of the last device used: joystick, pad or keyboard.
The help of the menu has a section with the buttons of each pad.

The password of the WiFi, and the user and the password of the [FTP server](wifi.md#ftp), can also be typed
with a joystick or a pad, on an on-screen keyboard. A Bluetooth keyboard writes them as a US one. See
[Network](wifi.md#network).

## ZX Spectrum keyboard
The one of the RobGo-RG+ works in another way, with two pages: see [RobGo-RG+](boards.md#robgo-rg).

The membrane of ESPectrum and ESPectrum+ boards. It works at the same time as a PS/2 keyboard on
their USB-A socket, and the screens name its keys (BREAK, EDIT, EXT):

| Keys | Does |
|---|---|
| CAPS SHIFT + 5 6 7 8 | arrows (repeated while held) |
| ENTER, SPACE | Enter, space |
| CAPS SHIFT + SPACE (BREAK) | back, cancel |
| CAPS SHIFT + 0 (DELETE) | delete a character; in the menu, delete the saved settings |
| CAPS SHIFT + 1 (EDIT) | help |
| CAPS SHIFT + SYMBOL SHIFT (EXTEND MODE) | show or hide a password |
| letters and digits, CAPS SHIFT for capitals | the same |
| SYMBOL SHIFT + key | the red symbol of the 48K (`! @ # $ % & ' ( ) _ < > ; " = + - ^ : ? / * , .`) |

**MSPX does not read the ZX Spectrum keyboard** on any board. Use a PS/2 keyboard, or a Bluetooth one
shared with it. The menu warns when there is none.

What each PC key does in each emulator: [Emulator keyboards](keyboards.md).

## USB keyboards
The boards only speak PS/2. The USB-A socket of the ESPectrum boards also carries PS/2, not USB.

| Keyboard | Requirements |
|---|---|
| PS/2 | nothing; on ESPectrum boards, an adapter for the USB-A socket |
| USB compatible with PS/2 | nothing on ESPectrum boards; on the others, an adapter for the PS/2 socket |
| USB only | a USB to PS/2 converter, such as [USB2PS2](https://github.com/destroyer-dcf/usb2ps2) by Destroyer, or the [PS2x2Pico-Joysticks](#db9-joysticks) |

USB2PS2 is made for ESPectrum and takes a USB keyboard and mouse. Its firmware 1.2, which the
[board 2.0](https://destroyer.me/usb2ps2-rev-2.0) also uses, adds cassette buttons, which need ESPectrum 1.4.pr6.12 or later.

## DB9 joysticks
DB9 joysticks (Atari, Mega Drive with 3 or 6 buttons) are connected through an adapter that turns them
into PS/2 codes. It takes two joysticks at a time. Any adapter that sends the joystick codes of ESPectrum
works (the option *Kbd / DB9 adapter* in the emulators):

| Adapter | Made by | |
|---|---|---|
| [ESPjoy](https://antoniovillena.es/store/product/espjoy/) | board by Antonio Villena; firmware [DB9_2_Keyboard](https://github.com/dacarsoft/DB9_2_Keyboard) by David Carrión | two joysticks; its firmware also sends USB keyboard codes when plugged into a computer |
| [PowaJoy](https://github.com/hash6iron/PowaJoy) | Antonio Tamairón, to build with an Arduino Pro Mini or Nano; firmware forked from DB9_2_Keyboard | PS/2 only; adds a reset button (F11 in ESPectrum) |
| [PS2x2Pico-Joysticks](https://github.com/leorrr/ps2x2pico-JoySticks/tree/ESPectrumSpecialKeyCodes) | Leo Croms, to build with an RP2040 Zero; in beta | two DB9 joysticks, and also USB keyboard, mouse and pads (Xbox 360 ones too). Connecting several USB devices takes a hub |

The PS2x2Pico-Joysticks has not been tested with the loader: going by its code, it sends the same joystick codes.

**Wireless pads over DB9.** The [8BitDo Retro Receiver](https://www.8bitdo.com/retro-receiver-genesis-mega-drive/) for Mega Drive takes Bluetooth pads and
plugs into one of these adapters as a Mega Drive pad. It also works in emulators without Bluetooth and on boards without
PSRAM. Not tested with the loader.

| Board | Where the adapter goes |
|---|---|
| Lilygo TTGO VGA32 and other boards with two PS/2 ports | the second port (the mouse one); the keyboard stays on the first. Or the first port alone |
| ESPectrum, ESPectrum+ | the PS/2 port (USB-A socket); the ZX keyboard is the keyboard |

The loader finds the adapter when its first button is pressed.

**In the emulators.** With the option *Set up DB9 and mouse*, the loader leaves the
adapter already selected in the emulator it boots (its *second PS/2 device*). It must have detected it
before, and it changes nothing if another device other than the mouse is selected in the emulator. It works in
ESPectrum, in CPCESP from 1.0.rc2 and in MSPX from 0.1.

## PS/2 mouse
| Board | Where the mouse goes |
|---|---|
| Lilygo TTGO VGA32 and other boards with two PS/2 ports | the second port |
| ESPectrum, ESPectrum+ | the PS/2 port (USB-A socket); the keyboard is the ZX Spectrum one |

The loader recognises the mouse at start-up. With the same option as the DB9 adapter, it also selects it
and turns it on in the emulator:

| Emulator | Mouse |
|---|---|
| ESPectrum from 1.4 prerelease 2 | Kempston |
| CPCESP from 1.0.rc2 | AMX (SYMBiFACE II is chosen in its options) |
| MSPX | none |

A port holds a single device: the DB9 adapter or the mouse. To use a mouse and joysticks together, one of
them must be Bluetooth: a Bluetooth mouse with ESPectrum 1.5, or Bluetooth pads.

## Bluetooth
Two pads and a keyboard can be used. Pads for Xbox, DualShock, DualSense, Switch, Wii, Wii U, 8BitDo and
the others [Bluepad32](https://github.com/ricardoquesada/bluepad32) supports work, both classic Bluetooth
and BLE.

The *Bluetooth* section of the [options](menu.md#options) turns it off (the loader restarts to apply it, and asks
first) and [shares it with the emulators](#shared-with-the-emulators).

The devices have their own screen, which opens with **B** in the menu, or with *Bluetooth devices* in that section:

<img src="../images/bluetooth.png" width="480" alt="Bluetooth devices screen">

**To pair a device:**

1. Choose *Pair a new device*.
2. Set the pad or keyboard to pairing mode within 60 seconds. The menu can be used in the meantime.
3. The loader accepts and remembers the first one it finds. A pad buzzes briefly and shows its number on
   its lights.

| Row | Enter |
|---|---|
| Pair a new device | starts or stops the pairing |
| each device paired (up to 4), with its state and battery | forget it (asks for confirmation) |

- **Connection.** A paired device connects automatically when it is switched on. Those that are not paired are
  ignored.
- **Pad number.** The first one paired is pad 1 and the second pad 2, regardless of which is switched on first. A
  third one takes the number that is free.
- **Mark at the foot of the menu.** Grey: Bluetooth on. Cyan with a number: devices connected. Amber:
  pairing.
- **When an emulator is booted**, the loader lets the devices go so the emulator can use them.
- **Mice.** They are paired here, but only the emulators use them (ESPectrum 1.5). They are listed *for the
  emulators* and do not stay connected to the loader.

### Shared with the emulators
With *Share Bluetooth devices* (in the options, in Bluetooth), pairing once is enough. The emulator gets the devices of the
loader when it is booted, and the loader adds those paired in the emulator on return. If
one is forgotten on one side, it is also forgotten on the other. It works with ESPectrum 1.5, MSPX 0.1 and other
emulators that use the same Bluetooth software.

In ESPectrum 1.5 and MSPX 0.1 the loader also sets it up:

- pad 1 is Joystick 1 and pad 2 is Joystick 2;
- the Bluetooth of the emulator is turned on if any device is paired;
- *Scan on boot* is turned on if there is a pad and the emulator has that option (ESPectrum 1.5 pr4 to rc5,
  and MSPX);
- in ESPectrum 1.5, the mouse is assigned and turned on.

How it is done: [Bluetooth pairings](technical.md#bluetooth-pairings).

### On boards without PSRAM
In the menu Bluetooth works the same if there is memory for it, some 64 KB, which depends on how many emulators the
card has. Otherwise the menu starts without it. To flash an image that is inside a `.zip`,
the menu restarts for a moment without Bluetooth.

It cannot be used in the emulators: every one that has Bluetooth needs PSRAM for it, and the loader leaves
it off there.

### In case of failure
If the loader crashes when it starts with Bluetooth, the next start leaves it off and shows a notice.

The boards the loader recognises and their pins: [Boards and GPIO](boards.md).
