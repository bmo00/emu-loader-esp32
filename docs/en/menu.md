# Menu and video modes

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · **Menu** · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · [Settings](loader-ini.md) · [Español](../es/menu.md)

<img src="../images/menu-cards.png" width="480" alt="Main menu">

1. Choose an emulator with Left and Right.
2. Choose a version with Up and Down.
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

**List**: the emulators in a column, the versions of the selected one in a table.

<img src="../images/menu.png" width="480" alt="List view">

**Carousel**: one big card at a time, three versions under it.

<img src="../images/menu-carousel.png" width="480" alt="Carousel view">

### Themes
The colours of every screen: Graphite (the default), Night, Greys, Spectrum, Amstrad and MSX.

<img src="../images/themes.png" width="640" alt="The six themes">

## Keys
The help on the board shows them too, with the buttons of each pad and the meaning of the marks on the
screen. Open it with F1, with EDIT on the ZX keyboard, or with a pad in Options > General > Help. The
arrows change the section.

<img src="../images/help.png" width="480" alt="Help, the buttons of the pads">

| Key | Action |
|---|---|
| Left / Right | emulator |
| Up / Down | version (Page Up / Page Down: 10 at a time; Home / End: newest / oldest) |
| Enter | boot the version |
| 1-9 | boot the emulator of that card, without pressing Enter ([below](#number-keys)) |
| digit + letter together | boot the version with the [boot keys of the emulator](#boot-keys-of-the-emulators) |
| Delete | *Reset settings*: delete the saved settings of the version (asks for confirmation) |
| F | show only one kind of version: release, release candidate, prerelease, beta, alpha |
| V | [video modes](#video-modes) |
| O | [options](#options) |
| W | [WiFi mode and web page](wifi.md) |
| B | [Bluetooth](controllers.md#bluetooth) |
| R | [custom ROMs](emulator-settings.md#custom-roms), on ESPectrum |
| C | thanks screen |
| X | [diagnosis panel](#diagnosis-panel) |
| F1 | help, with these keys |
| Print Screen | screenshot to `/.loader/screenshots/` (any screen; the top left corner flashes) |
| Ctrl+Alt+Delete, F12 | restart the loader |

Joysticks, pads and the ZX Spectrum keyboard have their own keys: see
[Controllers](controllers.md).

### Number keys
1 boots the emulator of the first card, 2 the second, and so on up to 9. Extra emulators count too. If
that emulator is not the one on the board, the loader flashes it first.

It boots the first of these versions that exists:

1. The one of `default` in [loader.ini](loader-ini.md#start-up), if it is of that emulator.
2. The one loaded on the board.
3. The last one booted of that emulator or, if none has been booted, its newest release.

To boot another version, select it with the arrows and press Enter.

The emulator starts when the key is **released**, because a digit held with a letter has [another
use](#boot-keys-of-the-emulators). Digits held while switching the board on choose the [video
mode](#video-modes), not an emulator.

### Diagnosis panel
X opens and closes it, in the WiFi mode too, and the web page has the same one. It shows:

- the internal memory: free, largest block and the lowest it has been;
- the PSRAM;
- the load of each core;
- the two tasks with the least free stack.

Values that are running short are in amber or red.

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
| `4/9 (31)` | the same with a filter on: number 4 of the 9 shown, out of 31 |
| `(upg)` | it is an [update file](sd-card.md#emulator-images) |
| `loaded` | it is already on the board: it boots immediately, without flashing |
| `needs PSRAM`, `old partitions`, `no ZX keyboard` | it cannot run, or will not work fully: see [What can run](sd-card.md#what-can-run) |

In the list view these are under the table; in the cards and minimal views, in the version box.

**The foot** has the board and the video mode on the left. On the right, the keyboards and joysticks
found, the Bluetooth mark and the version of the loader.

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

## Options
<img src="../images/options.png" width="480" alt="Options screen">

O opens them. The sections are on the left (General, Appearance, Video, Emulators, Bluetooth, FTP
and Updates), the options of the section on the right, and the explanation of the selected option under them.

| Key | Action |
|---|---|
| Up / Down | another section, or another option of the section |
| Right, Left | from the sections to the options, and back |
| Enter, Space (fire on a joystick) | change the option; on a section, go to its options |
| Tab, Page Down / Page Up | the next section, the previous one |
| ESC | save and go back |

*Picture, horizontal* and *vertical* (CRT modes) move the picture with the four arrows: Enter accepts it
and ESC leaves it as it was.

The full list of options and their values is in [Settings](loader-ini.md).

## Video modes
There are three ways to choose the mode:

1. **Automatically, the first time** (and whenever `video=auto`). The loader shows the modes one after
   another, a few seconds each, the most compatible ones first. Press Enter when the picture is
   displayed correctly.
2. **With V, in the menu.** Choose a mode from the list and the loader tries it. If the picture is correct,
   press Enter within 10 seconds. If not, the previous mode is restored automatically.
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
  [Emulator settings](emulator-settings.md#what-the-loader-writes-before-booting).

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
