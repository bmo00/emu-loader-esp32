# Emulator settings

[README](../../README.md) · [SD card](sd-card.md) · [Menu](menu.md) · [Settings](loader-ini.md) · [How the loader works](technical.md) · [Español](../es/emulator-settings.md)

Each emulator keeps its own settings on the board: model, video, joysticks... The loader keeps those of each
version apart and can set some options automatically.

## Integrations
What the loader sets up in ESPectrum, CPCESP and MSPX before starting them, so that it does not have to be
done in the menu of each one. They are in the *Integrations* section of the [options](menu.md#options),
except the Bluetooth one, which is in the *Bluetooth* section, and each one can be turned off.

| Integration | What the emulator gets | Emulators |
|---|---|---|
| [Same video in the emulators](#video) | the video mode of the menu, and the composite sync | the three; the sync, ESPectrum 1.5 and CPCESP 1.0 |
| [Audio input](#audio-input) | the GPIO of the tape input and, if chosen, on from the start | ESPectrum from 1.4.pr6, CPCESP from 1.0.rc1 |
| [Detect the board](#board) | the board and its PSRAM; on the ESPectrum+, also the tape input, the reset button and the AY chip | ESPectrum from 1.4.pr6, CPCESP from 1.0.rc1, MSPX |
| [Set up DB9 and mouse](#db9-adapter-and-mouse) | the DB9 adapter or the PS/2 mouse the loader found | ESPectrum from 1.4, CPCESP from 1.0.rc2, MSPX |
| [Share Bluetooth devices](#bluetooth) | the pads, keyboards and mice paired | ESPectrum 1.5, MSPX |
| [Remove the start message](#start-message) | the message, as already seen | ESPectrum from 1.2, CPCESP, MSPX |
| [Boot without the reset button](#reset-button) | no reset button, only once | ESPectrum from 1.4.11, CPCESP from 1.0.rc1, MSPX |
| [Custom ROMs](#custom-roms) | up to three ROMs, when it is flashed | ESPectrum |

- **The [extra emulators](extra-emulators.md) have no integrations.** The loader does not set up anything in
  them: it only saves and restores their settings. The video, the board or the controllers are chosen in the menu of
  each one.
- **They are settings of the emulator, not pins.** Except the ROMs, the loader writes the same options that are
  changed in the menu of the emulator. Only two hold a GPIO number: the tape input and the reset button.

In the parts below, in brackets, the name each value has in the settings of the emulator.

### Video
With *Same video in the emulators*, the emulator starts in the video mode of the menu
(`videomode`). [This table](#video-mode-written-for-each-mode-of-the-menu) shows which one each mode becomes.

If the menu is in a CRT mode, ESPectrum from 1.5 and CPCESP from 1.0 also get its [composite
sync](loader-ini.md#composite-sync) (`csync`).

#### A video mode for each emulator
ESPectrum, CPCESP and MSPX can each have a mode of their own, for example one on a VGA monitor and another on a CRT
television. An emulator with its own mode always starts in it, whatever the mode of the menu is and with *Same video
in the emulators* on or off. The others go on as above.

- **On the board**: in the list of video modes (V), Left and Right change who the mode is for: the menu, ESPectrum,
  CPCESP or MSPX. For an emulator, Enter keeps the mode, in green from then on, and *As the menu* takes it away.
- **On the web page**: *Video mode*, in the tab *Emulators*, part *Settings*.
- **In `loader.ini`**: `video_espectrum`, `video_cpcesp` and `video_mspx`, with the values of `video`; empty, as the
  menu.

<img src="../images/video-own.png" width="480" alt="Video mode of an emulator">

The menu does not change its picture for it, so **the mode of an emulator is not tried first**. With a mode the screen
does not show, the emulator starts in black: reset the board and change the mode back in the loader.

The composite sync is given to the emulator only when its mode is a CRT one. An emulator that goes back to *As the
menu* keeps the last mode written in its settings until the loader or its own menu changes it.

### Audio input
To load tapes from a player or a phone. It has two options:

- **Audio input** (`audio_in`): the GPIO the [circuit](boards.md#audio-input-circuit) is connected to (`AudioInGPIO`).
  On the TTGO VGA32 and the Olimex it is chosen among 34, 39, 26 and 27. On a board with its own socket there is nothing
  to choose: 3 on the ESPectrum, 36 on the ESPectrum+ and 34 on the RobGo-RG+. With *off*, the emulator keeps its own.
- **Listen from the start** (`audio_on`): the emulator listens to the input from the beginning (`AudioInMode`).
  Without it, the loader does not change that setting: Shift+F2 turns it on and off inside the emulator.

Then type `LOAD ""` (or `RUN"` in CPCESP) and start the player.

- **With a tape inserted** in the emulator, the audio input is not used.
- **Tested** with a real tape on an ESPectrum+, with ESPectrum 1.5. The circuit of the other boards has not been tested.
- **It only works at 100 % speed**: there is no turbo while it is on.
- **On an ESPectrum board**, a column of the keyboard does not work in ESPectrum or CPCESP while it is on, because it shares
  GPIO 3. It is better to turn it on only to load.
- **GPIO 26 and 27** are the second PS/2 port: with one of them chosen, the loader stops using that port from the next
  start.
- The loader does not write a GPIO that the emulator already uses for its reset button or its second PS/2 device.

`AudioInMode` is written as each version keeps it: the text `true` (ESPectrum 1.4.pr6 to 1.5.pr3) or the number 1
(ESPectrum from 1.5.pr4, CPCESP). MSPX does not read the audio input.

### Board
With *Detect the board* (`board_sync`), the emulator already knows which board it runs on and does not
have to ask. From it, it chooses the [pins](boards.md#gpio-reference) it uses: card, sound, second PS/2 port and
keyboard of the board. Those of the video are the same on every board. Without this option, some versions can start
with the picture out of sync or without a keyboard.

| Value | What is written | In which versions |
|---|---|---|
| Board (`Board`) | 0 TTGO VGA32, 1 Olimex, 2 ESPectrum without PSRAM, 3 ESPectrum with PSRAM, 4 ESPectrum+ | ESPectrum from 1.4.pr6, CPCESP from 1.0.rc1, MSPX |
| PSRAM in KB (`psram_size`) | what the board has | ESPectrum from 1.4.pr6.11, MSPX |

- On an ESPectrum or ESPectrum+ the loader always writes the board. On the others, only if the emulator has
  none chosen yet, or one with the card on another pin (the settings of an ESPectrum+ in a TTGO VGA32).
- The RobGo-RG+ is not written: the emulator detects it or asks for it.
- An Olimex with nothing on its second PS/2 port could also be a RobGo-RG+. ESPectrum from 1.5.rc6 and CPCESP then
  ask for the board on their first start; the other versions get the Olimex.
- A RobGo-RG is taken for a TTGO VGA32, and written as one. To choose it in the emulator, turn off *Detect the board*
  and reset the settings of that version (Delete in the menu): it asks again.
- An ESPectrum+ is written as 3 if that version does not read its keyboard.

When it writes the board, it also sets what the emulator itself would set for it:

| Board | Values |
|---|---|
| ESPectrum, ESPectrum+ | their only PS/2 port is left open for a keyboard or a DB9 adapter (`PS2Dev2` 1). The keyboard of the board does not depend on this value, but on `Board` |
| ESPectrum+ | reset button on GPIO 34 (`rst_button`; in CPCESP it is fixed and has no setting), tape input on 36 (`AudioInGPIO`) and, in ESPectrum 1.5 and CPCESP, its AY chip (`ayConfig` 1) |
| the others | 0 in all of them, in ESPectrum from 1.5.rc6 and in CPCESP |

### DB9 adapter and mouse
With *Set up DB9 and mouse*, if the loader found one of the two, it selects it as the
*second PS/2 device* of the emulator (`PS2Dev2`: 1 adapter, 2 mouse). It only changes that setting if it was
*none* or the other one of the two.

With a mouse, it also turns on the one of the emulator if it was off: Kempston in ESPectrum from 1.4.pr2
(`Mouse` 1) and AMX in CPCESP (`mouse` 1). MSPX has no mouse.

It works in ESPectrum, CPCESP from 1.0.rc2 and MSPX from 0.1.

### Reset button
*Boot without the reset button* is for a board that **restarts again and again** inside an emulator. It
happens when the emulator has the button set on a pin with nothing connected: it reads it as held down all
the time.

The option boots the next emulator without a button (`rst_button` 0) and then turns off automatically. It
works in ESPectrum from 1.4.11, CPCESP from 1.0.rc1 and MSPX.

In CPCESP it has no effect on the ESPectrum+, the RobGo-RG and the RobGo-RG+: their button is fixed and always on.

### Start message
When they start, the emulators show their logo, a link to Patreon and a countdown of a few seconds, until it
has been seen once. With *Remove the start message* (`start_msg_off`) it is skipped.

The loader writes `StartMsg` as each version keeps it: the text `false` (ESPectrum 1.2 to 1.5.pr3, CPCESP) or
the number 0 (ESPectrum from 1.5.pr4, MSPX). ESPectrum has it from 1.2. CPCESP and MSPX must have started once
before.

### Bluetooth
With *Share Bluetooth devices*, ESPectrum 1.5 and MSPX 0.1 get the paired devices already
assigned: see [Shared with the emulators](controllers.md#shared-with-the-emulators). The details are in
[Bluetooth pairings](technical.md#bluetooth-pairings).

On a board without PSRAM the loader always turns the Bluetooth of the emulator off, because none can use it
without PSRAM.

## Custom ROMs
ESPectrum can use a ROM of the user instead of those of its machines. Its own *Flash Custom ROM* does not work
with the loader (_Problem flashing ROM. Code = 261_), because it needs a [second app
partition](technical.md#flash-layout) that is not there. The loader puts the ROMs in instead, as it flashes
ESPectrum.

<img src="../images/custom-roms.png" width="480" alt="Custom ROMs screen">

1. Press R in the menu, or open *Custom ROMs* in the Integrations section of the options.
2. Choose a place and press Enter: the explorer shows the folders and the `.rom` files of the card. Delete,
   or *(none)* in the explorer, removes the ROM. The [web page](wifi.md#custom-roms) does the same, and can
   send a ROM from the computer.
3. Start ESPectrum from the menu. It is flashed again, only the part that changes, if the ROMs are not the
   ones it has.
4. In ESPectrum, choose the ROM named *Custom*.

| Place | Size of the ROM | Versions of ESPectrum |
|---|---|---|
| 48K | up to 16 KB | 1.0.4 on |
| 128K | 32 KB, or 16 KB | 1.0.4 on |
| TK | up to 16 KB | 1.3 on |

- The ROMs are the same for every version. One without the place of a ROM starts without it, and the loader
  says so when it flashes that version.
- The loader keeps its own copy: the original file can be moved or deleted.
- The image of ESPectrum on the card does not change, nor its fingerprint mark.
- A 128K ROM of 16 KB is only the first half, the menu and the editor. The loader completes it with the 48 BASIC
  of the Spectrum 128K, as ESPectrum does, and the screen then shows *16 KB + BASIC 48*. It takes that BASIC from
  any image of ESPectrum on the card, from 1.0 on, when the ROM is chosen, which takes a few seconds.
- A name that does not fit in its row is shown with `~` in place of its middle. In the selected row it scrolls, to
  show it whole.
- A ROM that uses TR-DOS when it starts, such as GLUK in the 128K place, may leave the screen black in ESPectrum 1.5
  with *Disk interface* set to *DivIDE no firmware (+3e)*: TR-DOS does not answer then. Set it to *Disabled* for
  that ROM.

<img src="../images/custom-roms-explorer.png" width="480" alt="Explorer of the card for a custom ROM">

## Presets
A preset is a short list of settings with a name: "128K in Spanish", "6128", "48K with scanlines"... It is not a whole
copy of the settings: only the values it names are written, over the settings of the version that is started with it.

- **Made on the web page**, tab *Emulators*, part *Settings*, in two ways that can be mixed: choosing the **model** of
  the machine (ESPectrum: the model and its ROM; CPCESP: 464, 664 or 6128), and **taking settings** from those of a
  version, marking the ones that go in. Any other setting can be added by its name. *Change* opens one again, also to
  give it another name; *Duplicate* makes a copy, which can be for other versions; *Delete* removes it.
- **For the versions of a release line**: those whose first two numbers match. A preset made for 1.5 serves 1.5.rc1,
  1.5.rc2 and 1.5, and is not offered to 1.4 nor to 1.6, where the settings may have other names or values. A copy taken
  to another line is written where that line keeps its settings.
- **Used in the menu** with [P or Shift+Enter](menu.md#presets), or with a [number key](menu.md#number-keys) that has
  one.
- **It stays applied.** After starting with a preset, the settings of that version keep what it wrote.
- **What the loader writes before booting** (video mode, DB9 adapter, Bluetooth) goes over the preset.

They are kept in `/.loader/presets/<emulator>.txt`, and the [backup](wifi.md#backup) has them.

Three things keep a preset from leaving the settings in a bad state:

- A setting the version already holds with another kind of value (a number where the preset has a text) is left as it
  is, and the log says so.
- The copy of the settings made before flashing is still there: the previous one is kept too, and Delete in the menu
  starts from empty settings.
- A preset whose file has a line that is not a setting is not used, and the menu says so.

The emulator has to know the model a preset names: an older version may not have one that a newer one has.

## Saved for each version
- **They are saved and restored automatically.** Before flashing another version, the loader copies the
  settings to the card, in `/.loader/settings/<emulator>/<version>/`. When that version is booted again, it
  restores them.
- **A new version can inherit the previous ones.** The loader offers to copy the settings of the last version
  used of that emulator if it is older and their first two numbers match: from 1.5.rc5 to 1.5.rc6, but
  not the other way round, nor from 1.4 to 1.5. The settings of the test versions of CPCESP 1.0 are not offered to
  1.0 either.
- **To delete them**, press Delete in the menu (*Reset settings*) on that version.
- **If a copy is damaged**, the previous one is used, which is always kept. If neither is good, the loader
  asks before booting with empty settings.

## Reference
### Where each emulator keeps its settings
The settings are in the NVS partition of the flash, in a namespace of the emulator:

| Emulator | Versions | Namespace |
|---|---|---|
| ESPectrum | 1.1 to 1.4.x | `storage` |
| ESPectrum | 1.5 | `espectrum` |
| CPCESP | 0.84.1 to 0.90.pr4 | `storage` |
| CPCESP | 0.90.pr5 and later | `cpcesp` |
| MSPX | all | `espectrum` |

### Video mode written for each mode of the menu
`videomode` is an unsigned 8 bit integer:

| Mode of the menu | CPCESP 1.0.rc2 on | CPCESP 0.84.1 to 1.0.rc1 | CPCESP 0.90.pr4 to pr8 | ESPectrum, MSPX |
|---|---|---|---|---|
| 0 VGA 384x288 60Hz | 0 | 0 | 0 | 0 |
| 1 VGA 400x300 60Hz | 1 | 1 | 1 | 0 |
| 2 VGA 720x288 60Hz | 2 | 2 | 0 | 0 |
| 3 VGA 384x288 50Hz | 3 | 3 | 3 | 1 |
| 4 VGA 400x300 50Hz | 4 | 4 | 4 | 1 |
| 5 VGA 720x288 50Hz | 5 | 5 | 3 | 1 |
| 6 CRT 384x288 50Hz | 6 | 6 | not changed | 2 |
| 7 CRT 384x288 50Hz | 7 | 7 | not changed | 2 |
| 8 CRT 768x288 50Hz | 8 | 8 | not changed | 2 |
| 9 VGA 720x576 50Hz | 9 | 5 | 3 | 1 |

- **ESPectrum and MSPX**: 0 is VGA at 60 Hz; 1, VGA at the frequency of the emulated machine (50 Hz, or 60 Hz
  for NTSC ones); 2, CRT at 15 kHz. The resolution is another option of theirs, which the loader does not
  change (`asp169` in ESPectrum: 4:3 320x240 or 16:9 360x200).
- **CPCESP 0.90.pr4 to pr8** only show 384x288 and 400x300 in VGA. The wide modes become 384x288 and the CRT
  ones are not changed.
- **CPCESP 0.84** has another table of modes and is left alone.

### Notes per emulator
- **ESPectrum before 1.4.11** sometimes starts in VGA even with the CRT mode chosen. If it does, press 3+Q
  several times on the PS/2 keyboard while it starts. The menu warns before booting one of these versions in
  CRT. The reason: it can detect a ZX keyboard that is not there and read 1+Q in it, which saves the VGA mode.
- **CPCESP** ignores all its settings, the video mode included, if the CPC model (`arch`) is missing. When it
  is, the loader writes it too, whenever it writes any other setting: the last model used in CPCESP, or `6128`.
- **CPCESP 1.0** starts with its preferred model, which is the 464 until another one is chosen in its menu. It starts
  with clean settings: those of its test versions are not offered to it.
- **ESPectrum 1.5** starts with clean settings: those of the 1.4 versions are not offered to it.
- **MSPX** has a free BIOS inside (C-BIOS 0.29). To use an MSX BIOS (BIOS + BASIC, 32 KB), copy it to
  `/.mspx/rom/` with the right name:

  | Version of MSPX | BIOS | Extension ROM (optional, 16 KB) |
  |---|---|---|
  | from 0.1, PAL | `msx1p.rom` | `msx1p_extra.rom` |
  | from 0.1, NTSC | `msx1n.rom` | `msx1n_extra.rom` |
  | 0.27.683 | `msx.rom` | |

### Keys held at power on, in the emulators
They choose the video mode of the emulator itself, when it shows no picture:

| Emulator | Digit | Letter |
|---|---|---|
| CPCESP | resolution: 1 384x288, 2 400x300, 3 720/768 wide (4+W: 720x576) | Q VGA 60 Hz, W VGA 50 Hz, E CRT |
| ESPectrum | 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT | Q 4:3, W 16:9 |
| MSPX | 1 VGA 60 Hz, 2 VGA 50 Hz (60 Hz for NTSC; from 0.27.683.1), 3 CRT (from 0.1); 320x240 | Q |

ESPectrum, CPCESP 1.0 and MSPX 0.1 also delete all their settings with 0+Z.
