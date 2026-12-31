# Menu and video modes

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · **Menu** · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/menu.md)

<img src="../images/menu-cards.png" width="480" alt="Main menu">

1. Choose an emulator with Left and Right.
2. Choose a version with Up and Down (in the list view, [another way](#views)).
3. Press Enter.

The loader saves the settings of the previous emulator, flashes the one chosen, restores the
settings it had and starts it. To return to the menu, press the reset button or switch the board off
and on.

Each emulator with at least one image on the SD card has a card in the menu, with the system it
emulates and how many versions there are. Three are shown at a time; if there are more, they scroll. A
box under them shows the selected version. There are other views: [Appearance](#appearance).

If there are no images, the menu says where to copy them. You can also upload them over WiFi: press W to
open the [WiFi mode](wifi.md).

<img src="../images/menu-empty.png" width="320" alt="Menu without emulator images">

**Auto boot.** If the board already has an emulator loaded, it starts automatically after a few seconds.
The countdown shows at the top right; any key stops it.

## Appearance
The view and the theme are chosen in Options, Appearance. Also on the web page and in `loader.ini`.

The selected card scrolls through the computers it emulates (in every view but the list):

| Emulator | Computers |
|---|---|
| ESPectrum | 48K, 128K, +2, +2A, +3, Pentagon, TK90X, TK95 and ZX81 (with its ROM) |
| CPCESP | CPC 464, 664 and 6128 |
| MSPX | MSX1 PAL and NTSC |

### Views
**Cards** (the default): three cards side by side, the version in a box under them.

<img src="../images/menu-cards.png" width="480" alt="Cards view">

**Minimal**: the cards without the title and the keys, taller. The keys work the same; F1 shows them.

<img src="../images/menu-minimal.png" width="480" alt="Minimal view">

**List**: the emulators in a column, the versions of the selected one in a table. Left and Right change
column; Up and Down move in it. The column in use has its selection lit.

<img src="../images/menu.png" width="480" alt="List view">

**Carousel**: one big card at a time, three versions under it.

<img src="../images/menu-carousel.png" width="480" alt="Carousel view">

### Themes
The colours of every screen: Graphite (the default), Night, Greys, Spectrum, Amstrad and MSX.

<img src="../images/themes.png" width="640" alt="The six themes">

## Keys
The menu shows the four most used: Enter, O, W and F1 (with a pad, [its buttons](controllers.md#buttons-of-joysticks-and-pads)).
The others work without being on the screen, and what they open is in the [options](#options) too.

The help on the board shows them too, with the buttons of each pad and the meaning of the marks on the
screen. Open it with F1, with EDIT on the ZX keyboard, or with a pad in Options > General > Help. The
arrows change the section.

<img src="../images/help.png" width="480" alt="Help, the buttons of the pads">

| Key | Action |
|---|---|
| Left / Right | emulator (in the [list view](#views), from the emulators to the versions and back) |
| Up / Down | version (Page Up / Page Down: 10 at a time; Home / End: newest / oldest). In the list view, move in the column in use |
| Enter | boot the version |
| 1-9 | boot the emulator and version of that number, without pressing Enter ([below](#number-keys)) |
| N | [choose what each number boots](#number-keys) |
| P, Shift+Enter | boot the version with one of its [presets](emulator-settings.md#presets) |
| digit + letter together | boot the version with the [boot keys of the emulator](#boot-keys-of-the-emulators) |
| Delete | *Reset settings*: delete the saved settings of the version (asks for confirmation) |
| F | show only one kind of version: release, release candidate, prerelease, beta, alpha |
| V | [video modes](#video-modes) |
| O | [options](#options) |
| W | [WiFi mode and web page](wifi.md) |
| B | [Bluetooth](controllers.md#bluetooth) |
| R | [custom ROMs](emulator-settings.md#custom-roms) of ESPectrum |
| S | [flash slots](#flash-slots), on boards that have them |
| I | [board information](#board-information) |
| X | show or hide the [diagnosis panel](#diagnosis-panel) |
| C | thanks |
| F1 | help, with these keys |
| Print Screen | screenshot to `/.loader/screenshots/` (any screen; the top left corner flashes) |
| Ctrl+Alt+Delete, F12 | restart the loader |

Joysticks, pads and the ZX Spectrum keyboard have their own keys: see
[Controllers](controllers.md).

### Number keys
Each number from 1 to 9 can have an emulator and a version of its own: 1 for ESPectrum 1.5, 2 for ESPectrum 1.4.12, 3
for CPCESP 1.0... They are chosen on the board with N, or in Options > General > *Numbers 1-9*, and on the [web
page](wifi.md#numbers-1-9). They are kept in [loader.ini](loader-ini.md#start-up).

<img src="../images/numbers.png" width="480" alt="What each number starts">

- Enter chooses the emulator and its version, Delete leaves the number without anything, and a number selects its line.
- All the versions of the card are offered, whatever the filter of the menu shows, and the number boots its version even
  if the filter hides it.
- If the version is no longer on the card, its line is in red and the number starts nothing: it says so.

Without anything chosen, 1 boots ESPectrum, 2 CPCESP and 3 MSPX, if they are on the card, and 4 to 9 do nothing. Of
that emulator, the first of these versions that exists:

1. The one of `default` in [loader.ini](loader-ini.md#start-up), if it is of that emulator.
2. The one loaded on the board.
3. The last one booted of that emulator or, if none has been booted, its newest release.

If the version is not on the board, the loader flashes it first. To boot another one, select it with the arrows and
press Enter.

The emulator starts when the key is **released**, because a digit held with a letter has [another
use](#boot-keys-of-the-emulators). Digits held while switching the board on choose the [video
mode](#video-modes), not an emulator.

### Presets
A [preset](emulator-settings.md#presets) is a short list of settings with a name, made on the [web
page](wifi.md#emulators): the model of the machine, its ROM...

- **P**, or **Shift+Enter**, on a version lists the presets it can use; Enter boots it with the one chosen, and Esc goes
  back. On the ZX Spectrum keyboard, use P.
- A [number key](#number-keys) can have a preset next to its version: it is chosen on the web page. If that preset is
  no longer there, the number starts nothing and says so.
- Without presets for that version, the menu says where they are made.

What the preset writes stays in the settings of the version, as if it had been changed inside the emulator.

### Hiding versions
A version that is not used can be left out of the menu without deleting it:

- **H** hides the selected version.
- **Shift+H** lists the hidden ones too, in grey and with the word `hidden`; there, H shows the selected one again.
  Shift+H again leaves them out.
- On the [web page](wifi.md#versions), *Hide in the menu* and *Show in the menu*, under **⋯** of each version.

With some hidden, the number of versions is in amber, as with a filter: `4/9 (31)`. An emulator with all its versions
hidden leaves the menu, and Shift+H brings it back. If none is left, the menu says so.

A hidden version is only out of the lists: it still boots by itself if it is the one loaded or the one of `default`,
and with the [number key](#number-keys) that has it. Its file and its settings stay on the card. The list is kept in
`/.loader/hidden.txt`.

### Diagnosis panel
X, or Options > System > *Diagnosis panel*, shows and hides it; X does it in the WiFi mode too. The web page has the
same one. It shows:

- the internal memory: free, largest block and the lowest it has been;
- the PSRAM;
- the load of each core;
- the two tasks with the least free stack.

Values that are running short are in amber or red.

### Board information
I, or Options > System, shows on one screen what the loader knows of the board:

<img src="../images/info.png" width="480" alt="Board information screen">

- **Board**: its name, the chip and its revision, the flash (size and id), the keyboard and the video mode.
- **Memory**: free RAM, the lowest it has been, and the PSRAM.
- **SD card**: maker, model and date (as the card reports them), size, used and free space, format, clock and pin, and how many emulators and versions it has.
- **Network**: WiFi network, IP, signal and channel. Only with WiFi on in the menu, which needs PSRAM.
- **Inputs**: what is on each PS/2 port, and the DB9 joysticks. A DB9 adapter shows once a button is pressed.
- **Bluetooth**: the paired devices, in green the ones connected, with their battery.

Any key closes it.

## On-screen information
**Each version** shows:

- its name, in green if it is the one loaded on the board;
- its kind: Release, RC, Pre, Beta or Alpha;
- the date it was published (`11/08/25`), if the loader knows it.

**The selected version** also shows its full name (one that does not fit scrolls), two marks ([where it comes from and its
fingerprint](#fingerprints-and-origin)) and some of these texts:

| Text | Meaning |
|---|---|
| `11/31` | it is number 11 of the 31 versions |
| `4/9 (31)` | the same, in amber, with a filter on or [versions hidden](#hiding-versions): number 4 of the 9 shown, out of 31 |
| `hidden` | it is [hidden](#hiding-versions), and listed because Shift+H asked for all |
| `(upg)` | it is an [update file](sd-card.md#emulator-images) |
| `loaded` | it is already on the board: it boots immediately, without flashing |
| `flashed` | it is in another of the [flash slots](#flash-slots): it boots without flashing, once the settings are changed |
| `needs PSRAM`, `old partitions`, `no ZX keyboard` | it cannot run, or will not work fully: see [What can run](boards.md#what-can-run) |

In the cards, minimal and carousel views they are with the version. The list view only has, under the table, the
number of the version and what keeps it from running; a name that does not fit scrolls in its row, which is
green if the version is loaded and cyan if it is flashed.

**The foot** has the board and the video mode on the left. On the right, the free
space of the card with an icon that empties as the card fills (amber with less than 10 % free, red with less than 50 MB),
the keyboards and joysticks found, the Bluetooth mark and the version of the loader.

### Fingerprints and origin
The loader has a list of known images and recognises them by their contents (their SHA-256
fingerprint), not by the file name. It checks them while the menu waits. For a known image it shows the
real version, even if the file has another name, and a mark of where it is published:

| Mark | Published on |
|---|---|
| white git branch | GitHub |
| coral P | Patreon |
| cyan monitor with an R | the web pages of the emulators |
| green envelope | private |

With the option *Check if they are official* a second mark says how sure the loader is:

| Mark | Meaning |
|---|---|
| green ✓ | verified: the same file as the official one |
| amber ✓ | known, not confirmed yet |
| red ✗ | not in the list, or different from the version its name says (asks for confirmation before booting) |
| grey ··· | not looked at yet |

What the list holds and how to add to it: [Fingerprints](technical.md#fingerprints).

## First start
If the card has no `loader.ini`, the loader first looks for the [video mode](#video-modes) and then asks
for the language. Choose a flag with the arrows and press Enter. After 10 seconds without a key, the
selected language stays, which is Spanish to begin with. It can be changed later in the options or on
the web page.

<img src="../images/first-language.png" width="480" alt="Language of the first start">

### If the loader cannot start
After failing three times in a row while it reads the card, the loader stops restarting and says so. Check the card on
a computer (the last things copied to it, first), or put another version of the loader in it as
`.loader/update.bin`: it is installed at the next start. Any key tries again. If there is no picture, hold the
[keys of a video mode](#video-modes) while you switch the board on.

## Options
<img src="../images/options.png" width="480" alt="Options screen">

O opens them. The sections are on the left (General, Appearance, Video, Integrations, Bluetooth, WiFi and
FTP, Updates and System), the options of the section on the right, and the explanation of the selected option under them.

| Key | Action |
|---|---|
| Up / Down | another section, or another option of the section |
| Right, Left | from the sections to the options, and back |
| Enter, Space (fire on a joystick) | change the option; on a section, go to its options |
| Tab, Page Down / Page Up | the next section, the previous one |
| ESC | save and go back |

*Picture, horizontal* and *vertical* (CRT modes) move the picture with the four arrows: Enter accepts it
and ESC leaves it as it was. These two and *Composite sync* are greyed in the VGA modes, which do not use them.

*Integrations* gathers what the loader [sets up in ESPectrum, CPCESP and MSPX](emulator-settings.md#integrations)
before starting them, in groups: Video, Audio, Controllers and mouse, Board and start, and ROMs. The list scrolls with
the arrows. It does not apply to the extra emulators.

*System* has the [board information](#board-information), the [diagnosis panel](#diagnosis-panel), the thanks screen,
*Reset the options* and, on boards that have them, the [flash slots](#flash-slots). The [custom ROMs](emulator-settings.md#custom-roms) are
in Integrations.

<img src="../images/options-system.png" width="480" alt="Options screen, the section System">

*Reset the options* puts every option of the loader back to its default, after a confirmation:

- The loader restarts as on the [first start](#first-start): it writes a new `loader.ini`, looks for the video mode and
  asks for the language.
- The images, the [extra emulators](extra-emulators.md), the settings of the emulators, the logos, the custom ROMs, the
  screenshots, the flash slots and the paired Bluetooth pads stay.
- The rest of `loader.ini` goes: also the WiFi network, the FTP server and the comments written by hand. The
  passwords of the WiFi and of FTP are erased from the flash.
- The search shows VGA modes too. With a CRT, hold the [keys of its mode](#video-modes) when the loader restarts,
  for example 1+E.

The full list of options and their values is in [Settings](loader-ini.md).

## Flash slots
The ESPectrum+, with 16 MB of flash, can keep **up to 7 emulators loaded at once**. Changing from one to another
does not flash it again: only the settings are saved and restored. The other boards, with 4 MB, keep one, as always
([what each board can do](boards.md#what-each-board-can-do)).

**What they are for.** A slot is a part of the flash where one emulator stays. For example, with ESPectrum, CPCESP, MSPX
and CoCo each in its slot, going from one to another takes a few seconds, against the time of erasing and writing
the program each time. The images and the settings are still on the card: the slots only save flashing again.

**The first time.** The loader asks whether to use the rest of the flash. No USB cable is needed, and the
settings, the WiFi passwords and the paired devices are kept.

- **The board must not be switched off while the flash is being prepared.** If the power fails at that
  moment, it may have to be [installed again over USB](installation.md).
- The question is asked once. If auto boot is on, 20 seconds without an answer count as *no*.
- It can be done later with S, or in Options > System > *Flash slots*.
- Afterwards, versions of the loader up to 1.0.9 cannot be installed from the board: only [over
  USB](installation.md#updating).

**Afterwards** there is nothing to choose: Enter boots a version as always, and the loader finds a slot
for it. Six slots of 1920 KB are for the loader, ESPectrum, CPCESP and MSPX, with one kept free for the next
version of the loader. Two bigger ones are for the [extra emulators](extra-emulators.md): each is divided in
two for small ones, or joined with the other for a program of up to 4544 KB. They are shown as 6 and 7; divided, 6a
and 6b, 7a and 7b; and joined, 6+7.

If a new version needs the place of other emulators, the loader names them and asks first. Their settings
stay on the card.

<img src="../images/slots.png" width="480" alt="Flash slots screen">

The screen of the slots opens with S, or in Options > System > *Flash slots*. Each slot shows its emulator, its version, its
size and one of these texts:

| Text | Meaning |
|---|---|
| `loaded` | the emulator that starts now |
| `flashed` | another emulator, ready to start |
| `before` | a version replaced by another one of the same emulator: it can still start, and its slot is the first to be used again |
| `free` | empty |
| `spare` | empty, and where the next version of the loader will go. It is not always the same one: the one the loader had is then left free. If a new version of an emulator takes it first, the spare is another one |
| `loader` | the loader itself. It changes to another slot with each update |

**Managing them** is optional. Enter shows what can be done with the slot selected:

- **Start its emulator**, without going through the menu.
- **Flash there the version selected in the menu**, to choose its place instead of leaving it to the loader.
- **Empty it**, to make room: any slot but the one of the loader. This does not delete the image nor the settings of the
  card, and those of the emulator loaded are saved there first.

The loader always keeps one slot for its own updates.

The [web page](wifi.md#flash-slots) shows the slots too. The layout is in [How the loader
works](technical.md#boards-with-16-mb).

## Video modes
There are three ways to choose the mode:

1. **Automatically, the first time** (and whenever `video=auto`). The loader shows the modes one after
   another, a few seconds each, first the usual one of a VGA
   monitor, of a CRT TV and of an HDMI converter, then the rest. Press Enter when the picture is
   displayed correctly. After three rounds of all of them without a key, the loader goes on, auto boot included, in
   the first one (VGA 400x300 at 60 Hz). As nobody chose it, it is not saved (the options show *auto*), it is not
   given to the emulators, and the next time the board is switched on the search starts again. Enter on it in the
   list of modes keeps it.
2. **With V in the menu, or in Options > Video > *Video mode*.** Choose a mode from the list and the loader tries it. If the picture is correct,
   press Enter within 10 seconds. If not, the previous mode is restored automatically. If
   `loader.ini` cannot be saved, the mode is not tried and the menu says so.
3. **While switching the board on, if there is no picture.** Hold a digit and a letter of the table
   while you switch it on. V alone starts the automatic search of point 1.

<img src="../images/video-modes.png" width="480" alt="List of video modes">

| # | Keys | Mode | Horizontal | Vertical |
|---|---|---|---|---|
| 0 | 1+Q | VGA 384x288 60Hz | 35.4 kHz | 59.1 Hz |
| 1 | 2+Q | VGA 400x300 60Hz | 37.9 kHz | 60.3 Hz |
| 2 | 3+Q | VGA 720x288 60Hz | 35.8 kHz | 60.0 Hz |
| 3 | 1+W | VGA 384x288 50Hz | 31.3 kHz | 50.1 Hz |
| 4 | 2+W | VGA 400x300 50Hz | 31.3 kHz | 50.1 Hz |
| 5 | 3+W | VGA 720x288 50Hz | 31.3 kHz | 50.1 Hz |
| 6 | 1+E | CRT 384x288 50Hz | 15.6 kHz | 50.1 Hz |
| 7 | 2+E | CRT 384x288 50Hz (same as 6) | 15.6 kHz | 50.1 Hz |
| 8 | 3+E | CRT 768x288 50Hz | 15.6 kHz | 50.1 Hz |
| 9 | 4+W | VGA 720x576 50Hz | 31.3 kHz | 50.1 Hz |

They are the modes of CPCESP 1.0, with the same numbers, keys and timing.

- **CRT** modes are for TV sets at 15 kHz. If the picture is not centred, move it with *Picture,
  horizontal (CRT)* and *vertical* in the options.
- With the option *Same video in the emulators*, the emulators start in the same mode: see
  [Integrations](emulator-settings.md#integrations).
- Left and Right in the list change who the mode is for: the menu, or ESPectrum, CPCESP or MSPX, which can each have
  [a mode of their own](emulator-settings.md#a-video-mode-for-each-emulator). That one is kept with Enter and is not
  tried.

### Boot keys of the emulators
Each emulator has its own keys to choose the video mode at power on. When it is started from the loader
it cannot detect them, so they are pressed in the menu: **hold the digit and press the letter**.
The selected version starts immediately in that video mode.

| Emulator | Keys |
|---|---|
| ESPectrum, MSPX | 1 VGA 60 Hz, 2 VGA 50 Hz, 3 CRT 15 kHz; with 1 or 2, Q is 4:3 (320x240) and W 16:9 (360x200) |
| CPCESP | the same as the loader (table above) |

- Always press the digit first: W alone opens the WiFi mode.
- They only apply to that boot. If *Same video in the emulators* is on, the next one uses the
  mode of the menu again.
- 0+Z of ESPectrum (erase its settings) does not work here: use Delete in the menu.
