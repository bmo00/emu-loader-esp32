# WiFi mode and web page

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · [Menu](menu.md) · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · **WiFi and web page** · [Settings](loader-ini.md) · [Español](../es/wifi.md)

In the WiFi mode the board serves a web page to manage the card from a phone or a computer, without taking
it out: emulator images, games, updates and settings.

<img src="../images/wifi.png" width="480" alt="WiFi mode screen">

1. Press **W** in the menu. The first time, choose your network and type its password
   ([Network](#network)). The screen shows each step while it starts.
2. Open the page in a browser on the same network, in one of these ways:
   - scan the QR code of the screen with the phone;
   - type **`http://esp32loader.local`**;
   - if that name does not work (it happens on some Android phones and some networks), type the address the
     screen shows.
3. **ESC** on the board goes back to the menu (also F12 and Ctrl+Alt+Delete).

**With or without a restart.** On a board with PSRAM and an ESP32 of revision 3 ([which ones](boards.md#what-each-board-can-do)),
W opens WiFi as one more screen of the menu: Bluetooth pads stay connected and there is no restart. ESC switches WiFi
off. On the others, W restarts the loader into the WiFi mode, without Bluetooth, and ESC restarts it back.

**WiFi always on in the menu.** On those same boards, the option [*WiFi on in the menu*](loader-ini.md#wifi)
starts WiFi, the page and, if it is on, FTP behind the menu, without pressing W. It needs a network already chosen. A
mark at the foot shows it, the card works slower meanwhile, and it stops before an emulator starts. Off by default.

Keys on the board: **N** networks, **U** versions on GitHub, **X** diagnosis panel, **Print Screen** screenshot.

> **Safety.** The page has no password: anyone on the same network can change the card. Use it on
> your own network, or on the own network of the board. The WiFi password is not on
> the card: see [Where the password is kept](#where-the-password-is-kept).

## The page
It is in the language of the loader. At the top, the state of the board: network, board, the
emulator loaded and the free space, with a bar of what is used. If the board stops answering (it is restarting, or out of
range), a banner says so and the page keeps trying.

It has four tabs, each one with its parts in a second row:

| Tab | Parts |
|---|---|
| [Emulators](#emulators) | Versions, Settings, ROMs (ESPectrum) and Logo of the emulator chosen |
| [SD card](#sd-card) | Files and Screenshots |
| [News](#news) | New versions and Update the loader |
| [Board](#board) | Settings, Numbers 1-9, Slots (on the boards that have them), Backup and Diagnosis |

### Emulators
<img src="../images/web.png" width="640" alt="Emulators tab">

The list at the top chooses the emulator, and the parts below are about that one.

#### Versions
The images of each emulator, newest first, each one as the [menu](menu.md#on-screen-information)
shows it: version, kind, *loaded* or *flashed*, origin and fingerprint mark.

Over them, the board, its PSRAM and its keyboard, and the versions of that emulator that
[cannot run on it](boards.md#what-can-run) or that run with a warning, with the reason.

**To add images**: *Upload files*, or drop them anywhere on the page, into the folder chosen.
Before sending a file the page recognises it:

| The file is | What happens |
|---|---|
| a known image | it is sent immediately, named with its version |
| an image of another emulator | the page offers to send it to its own emulator |
| not known | it waits for *Upload anyway* or *Skip* |

The board checks every file received (that it is an image, and that what is on the card is exactly
what was sent) before it replaces an older one, which it asks first.

**On each image**: *Download*, and under **⋯**:

| Action | Function |
|---|---|
| Boot it | the board leaves the WiFi mode, flashes the version if needed and starts it, as Enter in the menu. The page stops answering; reset and W bring it back |
| Flash it, stay in WiFi | the board flashes it and comes back to the WiFi mode, in about a minute. The page waits and marks it as loaded |
| Hide in the menu, Show in the menu | the version leaves the menu of the board, or comes back to it; here it is in grey. See [Hiding versions](menu.md#hiding-versions) |
| Rename or move | a new name, or another folder |
| Delete | asks for confirmation. The settings saved for that version stay on the card |

On a board with [flash slots](menu.md#flash-slots), both also let the slot be chosen. *Automatic* leaves it to the loader.

It is not necessary to be next to the board while it flashes: if the version has no settings yet, it gets those of
the last version of the same emulator.

**Zip files** open as a list of the images inside, which can be downloaded, renamed, deleted or
flashed one by one.

<img src="../images/web-zip.png" width="640" alt="Images inside a zip">

#### NVS explorer
For ESPectrum, CPCESP and MSPX, the part *Settings* starts with *Video mode*: [a mode of its
own](emulator-settings.md#a-video-mode-for-each-emulator) for that emulator, kept as soon as it is chosen, or *As the
menu*.

*Presets* lists the [presets](emulator-settings.md#presets) of the emulator, with the versions each one is for. *New
preset* opens one to fill in: its name, the versions it is for, the model of the machine where the page knows it
(ESPectrum and CPCESP) and its settings, added by name or taken from those of a version. *Change*, *Duplicate* and
*Delete* are next to each one.

The part *Settings* shows what the emulator chosen keeps (in an area of the flash called NVS): its settings on
the board, if it is the one loaded, and the copy of each of its versions on the card. *Show* lists them and
*Compare* shows only what differs between two.

They can also be changed:

- Edit a value in place. Numbers are checked against their type.
- ✕ deletes a key; pressed again, it keeps it.
- The last row adds a key: namespace, key, type (`u8` to `i32`, or `str`) and value.
- *Save* writes all the changes at once and *Revert* drops them.

When the changes are applied:

| Settings | When |
|---|---|
| those of the emulator loaded | immediately. A copy is made first, and *Undo the last change* restores it |
| the copy of another version | when that version is booted. Until then they are in amber, and ↶ drops one |

Binary data (blobs), such as the Bluetooth pairings, is neither shown nor changed: only its size and the
start of its SHA-256 are seen. Previous copies cannot be changed either.

<img src="../images/web-nvs.png" width="640" alt="Two copies of the settings of ESPectrum compared">

#### Custom ROMs
Only in ESPectrum, in the part *ROMs*: the [48K, 128K and TK ROMs](emulator-settings.md#custom-roms) it is flashed with.
*Upload* sends a `.rom` from the computer, *From the card* chooses one that is there, and *Remove* takes it away.

#### Logo
The one on the card of the menu. *Change logo* takes any image (PNG, JPG...): the page
removes its transparent margins, fits it in 92x28 points of the 64 colours of the menu and saves it
as `/.loader/logos/<folder>.img`. It goes before the logo built in, so it also changes the logo of
ESPectrum, CPCESP or MSPX; *Remove logo* restores that one. The menu shows it the next time it
starts. Without a logo, the card shows the name of the emulator.

### SD card
<img src="../images/web-sd.png" width="640" alt="Explorer of the SD card">

#### Files
An explorer of the whole card, for games and programs:

- Click a folder to go in; the path at the top goes back.
- *Upload files here* (or drop them on the page) and *New folder*.
- On each file or folder, *Download* and under **⋯** *Rename or move* and *Delete* (a folder goes
  with all its contents, after confirmation). To move, type a path from the root of the card, such as
  `Games/Spectrum/game.tap`.
- Next to each file, the emulators that read it; *Files each emulator reads* opens
  [the whole table](sd-card.md#games-and-programs).

`/.loader`, the files of the loader, can be looked at but not changed here: its images are managed in
*Emulators*.

##### Send games
<img src="../images/web-games.png" width="320" alt="List of games before sending them, each with its folder">

*Send games*, or dropping the files at the root of the card, puts each one in the folder of the emulator
that reads it. It is meant for a few small files: the card and the WiFi of the board move about 200 KB
a second, so a whole collection is better copied with a card reader.

- First comes a list with each file, its emulator and its folder. Nothing is sent until *Send* is
  pressed, and only what is ticked goes.
- The emulator is chosen by the extension. A `.sna` and a `.zip` are looked into, as more than one
  emulator reads them. A `.dsk` is asked: the answer serves for the other disks of the list.
- A `.rom` can be a cartridge of MSPX or CPCESP, or a ROM of the Spectrum. The page proposes the first
  when it has the header of an MSX cartridge. A ROM of the Spectrum is only kept in its folder: it is
  chosen later in [Custom ROMs](#custom-roms) with *From the card*, or on the board.
- A file no emulator reads is told as such and is not ticked.
- Over 20 files or 10 MB, the list says about how long it will take.
- A file that is already there is asked: *Replace* or *Skip*, for that one or for all.

The folders are `SPECTRUM`, `CPC`, `MSX` and `SPECTRUM/ROMS`. They are changed in *Folders*, in the
same list, and are kept in [`loader.ini`](loader-ini.md#wifi). Files dropped inside a folder stay
in it.

#### Screenshots
Those taken with Print Screen in the menu. A click enlarges one, ↓ downloads it and ✕ deletes it.

### News
<img src="../images/web-versions.png" width="640" alt="Versions on GitHub">

#### New versions
*Look for versions* checks for new versions of the loader and of the emulators, on GitHub and in the web
installers of the emulators (ESPectrum from 1.5 and CPCESP from 1.0 are published there). The tab shows how
many are new.

Each version is marked *new*, *on the card*, *installed* or *older*, with a link to its notes when it has
them. *Download* saves it into the folder of its emulator, and *Get the N new ones* downloads them all.

- **Untested or not compatible versions.** They can still be downloaded, but the page and the board say why
  and ask for confirmation. *Get the N new ones* leaves them out.
  - *Untested*, in amber: the loader does not know that version yet, usually because it is very new.
    Some functions may not work.
  - *Not compatible*, in red: it needs PSRAM and the board has none, it does not read the keyboard of the
    ESPectrum+, or it uses [old partitions](boards.md#what-can-run).
- It needs a network with Internet (not the own network of the board). Downloads run at about
  100 KB/s and are checked against the SHA-256 GitHub gives. One that is cut goes on by itself where it
  was; after several attempts in a row with nearly nothing received, it is given up and has to be asked for again.
- GitHub answers 60 questions an hour to all the devices of a network together, and a search asks one for each
  repository. Past them, the page and the board say how many minutes are left; meanwhile only the web
  installers are looked at.
- Only releases on GitHub and the version of each web installer are found. Test versions, private
  or on Patreon, are uploaded in *Emulators*.
- Test versions are offered with *Include test versions*; the search can also run by
  itself when the WiFi mode starts. Both are in [Settings](loader-ini.md#new-versions), with the repositories and the web installers.

A version of an emulator is *new* only when it is more modern than the most modern one of that emulator on the
card: with the 1.1 there, the 1.0 is *older* and does not count. With no version of an emulator, only its last one
is new. The older ones can still be downloaded one by one. A new version that GitHub and the web installer both
offer counts once, and the other is *repeated*.

On the board, **U** searches and then lists what the board does not have: a loader newer than the one running and
the new versions of the emulators, and under them the older ones, told as such. Enter downloads a version, R
searches again. With two new ones or more, *Update all* downloads them one after another: it checks first that
they fit on the card, goes on if one fails and says at the end which ones did, and ESC stops it without leaving the
one half done. It leaves out the loader, which needs a restart, and the versions that are untested or not
compatible. Nothing that was on the card is deleted.

<img src="../images/versions.png" width="480" alt="Versions on GitHub, on the board">

#### Update the loader
Press *Install* if a new version was found on GitHub, or choose the file `loader-<version>.bin` of a release.

The board restarts twice and comes back in about a minute. The screen and the page show the steps. **Do not
switch it off meanwhile**; if the power fails, it recovers at the next start.

The emulator that was loaded is flashed again at the end, with its settings.

### Board
<img src="../images/web-loader.png" width="640" alt="Board tab">

#### Settings
The [settings](loader-ini.md) that have *web* in the column *Changed from*. They are applied when the menu
starts again.

#### Numbers 1-9
What each [number key](menu.md#number-keys) of the menu starts: an emulator and one of its versions on the card, those
inside a zip included. The first option of the list leaves the number without anything: 1 to 3 then start ESPectrum,
CPCESP and MSPX, and the others nothing. A version that is no longer on the card is in red. Each change is saved at once
in `loader.ini`.

If the version of a number has [presets](emulator-settings.md#presets), one more list chooses the one it starts with.
Choosing another version leaves the number without a preset.

#### Flash slots
Only on boards that have [them](menu.md#flash-slots): what each one holds, with its size. *Boot it* starts
its emulator and *Empty* frees the slot.

#### Backup
<img src="../images/web-backup.png" width="640" alt="A backup about to be restored">

*Download a copy* saves one `.zip` with `loader.ini`, the settings of every version of each emulator, those of the
version loaded included, and their presets: to take them to another card, or to go back after trying things.

- **No password is in it**: those of the WiFi, of the own network and of FTP are left out, also when they are
  written in `loader.ini`. On another board they are typed again.
- Images, games, logos and custom ROMs are not in it either.

*Restore a copy* reads a zip made here. The page checks it whole first and says when it was made, on which board,
with which loader and for which versions; a file that is cut or changed is refused and nothing is sent. Then:

- The settings of the versions in the copy are replaced, and the copy there was of each one stays as its previous
  one. The settings of the other versions are not touched.
- The board keeps its network and its passwords.
- *Keep the picture of this board* leaves its video mode, its centring and its composite sync as they are. It comes
  ticked when the copy was made on another model of board: a copy from a CRT would leave a VGA monitor without a
  picture.
- Nothing changes until all of it is on the card. The options of `loader.ini` are applied when the menu starts again.

#### Diagnosis
- **The last fault**, if one restarted the loader: where it was, a button to copy it, a link to open a
  report on GitHub, the debug files of that version and *Delete*.
- **The [diagnosis panel](menu.md#diagnosis-panel)**, updated once a second.
- **The log**, which can be reloaded, downloaded or cleared. It is only written with the option *Write the
  log file* on.

<img src="../images/web-phone.png" width="300" alt="The page on a phone">

## FTP
The card can also be used from an FTP program, such as FileZilla or WinSCP, while the web page keeps working. It
is **off by default**: it is turned on in *Options* of the menu, in the [settings](#settings) of the page (it
starts at once, without restarting) or with [`ftp=1`](loader-ini.md#ftp). The screen of the WiFi mode shows its address.

| In the program | Value |
|---|---|
| Protocol, encryption | FTP, plain (without TLS) |
| Server, port | `esp32loader.local` or the address on the screen, 21 |
| User, password | any (anonymous), unless they are set |
| Mode | passive (the usual one) |
| Connections at a time | 2 with PSRAM, 1 without it. They need no setting: when there is no more room, one that is doing nothing gives its place to the new one |

- **Who gets in.** It is anonymous until a user, a password or both are set, in the section *FTP* of the options
  (*FTP access*: *with a user*) or on the page. Going back to anonymous deletes them. The password is kept in the
  flash of the board and is never shown.
- **What can be changed:** the whole card, except the files of the loader (`/.loader`), which are read only. In
  the folder of each emulator (`/.loader/firmwares/<emulator>`) only its images are taken: `.bin`, `.upg` and `.zip`.
- **Uploads** are checked on the card before they replace the old file. One that is cut leaves the old file as it
  was, and starts again from the beginning; downloads can go on where they stopped.
- **On boards without PSRAM** the memory does not allow FTP and the search on GitHub at once. A search
  disconnects a client that is not transferring anything, and waits for a file that is on its way.
- A client that does nothing for two minutes is disconnected. Most programs connect again by themselves.

> **Safety.** FTP is not encrypted: the user, the password and the files can be read by others on the network. Use
> it only on your own network, with a password not used anywhere else.

## Network
The first time, and with **N**, the board lists the networks around:

- **A network**: press Enter and type its password. Tab shows or hides it, and F2 changes the keyboard
  layout. Without a keyboard, it is typed with a joystick or a pad on the on-screen keyboard:

  | Button | Action |
  |---|---|
  | D-pad | move over the keyboard |
  | A | write the character, or use the selected key |
  | B | delete the last character; with nothing written, go back |
  | START | accept |
  | MODE | show or hide the password |

  The special keys are `ABC` (capitals), `#+=` (symbols), `<-` (delete), `***` (show or hide) and `OK`.

  <img src="../images/osk.png" width="480" alt="Keyboard on the screen">
- **Other network**: for hidden networks; the name is typed too.
- **Own network**: for places without WiFi. The board creates `esp32loader-XXXX`, shows its
  password, and the page is at `http://192.168.4.1`.

<img src="../images/networks.png" width="480" alt="List of networks">

The network chosen is saved in `loader.ini`, without its password. Only 2.4 GHz networks are seen: the ESP32 has no 5 GHz radio.

### Where the password is kept
In the flash of the board, in the partition of the loader, and not in `loader.ini`. The same goes for the
password of the own network.

- **To keep it in `loader.ini`**, remove the `;` of `;wifi_password=` (or `;ap_password=`) and write it after
  the `=`. That one is used, and it stays in the file.
- **It has to be typed again** if the card goes to another board, or after an installation that erases the
  whole flash.
- **It is not encrypted.** Whoever has the board and a USB cable can read the flash, and a full backup of the
  board includes the password: it should not be shared.
- **When updating from 1.0.7 or earlier**, the first start moves the passwords from `loader.ini` to the flash.

## Technical notes
- The name `esp32loader.local` is announced with mDNS; Windows 10 and later, macOS, iOS and Linux
  with Avahi find it. `hostname` in `loader.ini` changes it.
- The menu and the WiFi mode are the same program, restarted so that WiFi has all the memory: see
  [Menu and WiFi mode](technical.md#menu-and-wifi-mode) and [Memory](technical.md#memory).
- How a loader update is installed: [Loader updates](technical.md#loader-updates).
- The WiFi mode does not touch the settings of the emulator loaded.
- What the page asks the board: [Web API](technical.md#web-api).
