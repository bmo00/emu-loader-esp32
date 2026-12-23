# Settings

[README](../../README.md) · [Installation](installation.md) · [SD card](sd-card.md) · [Menu](menu.md) · [Controllers](controllers.md) · [Boards](boards.md) · [Keyboards](keyboards.md) · [WiFi and web page](wifi.md) · **Settings** · [Español](../es/loader-ini.md)

The settings of the loader are kept in `/loader.ini`, at the root of the card. The loader creates the file
on the first start and writes in it the changes made from the screens. It can also be edited on a computer:
comments are kept.

The column *Changed from* says where each setting can be changed, besides the file:

- **O**: the [options](menu.md#options) of the menu.
- **B**: the [Bluetooth screen](controllers.md#bluetooth).
- **web**: the *Loader* tab of the [web page](wifi.md#loader).
- Another letter: that key of the menu.

In the settings that are only 0 or 1, 1 is on and 0 is off.

## Start-up
| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| Auto boot | `autoboot` | seconds before the loaded version starts; 0 waits for a key | 3 | O, web |
| Version started by auto boot | `default` | `espectrum`, `espectrum/1.4.11`, `cpcesp/CPCESP 0.84.1 alpha`...; empty: the loaded one | empty | |
| Language | `language` | `en`, `es`, `pt`, `it`, `fr`; asked on the [first start](menu.md#first-start) | `en` | O, web |
| Theme | `theme` | the colours of the screens: `grafito` (black and cyan), `noche` (dark blue and magenta), `grises` (only greys), `spectrum`, `amstrad`, `msx` | `grafito` | O, web |
| Screen saver | `screensaver` | minutes without a key before the logo moves over a black screen; 0 never | 5 | O, web |
| Versions shown | `filter` | `all`, `release`, `rc`, `prerelease`, `beta`, `alpha` | `all` | F |
| Verify firmwares | `verify` | 1 shows the [fingerprint mark](menu.md#fingerprints-and-origin) of each image | 1 | O, web |
| Write the log file | `log` | 1 writes `/loader.log` (the WiFi mode too) | 0 | O, web |
| Card speed | `sd_khz` | clock of the card in kHz, 400 to 40000 (19000 is what ESPectrum uses) | 19000 | |

## Video
| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| [Video mode](menu.md#video-modes) | `video` | `auto`, `vga384_60`, `vga400_60`, `vga720_60`, `vga384_50`, `vga400_50`, `vga720_50`, `crt384`, `crt384_2e`, `crt768`, `vga720x576_50`, or its number | `auto` | V |
| Seconds on each mode (video search) | `scan_seconds` | 2 to 10 | 3 | O, web |
| Picture position, horizontal / vertical (CRT) | `center_x`, `center_y` | -16 to 16 | 0 | O |
| Apply the video mode to the emulators | `video_sync` | 1 starts the emulator in the mode of the menu | 1 | O, web |
| Composite sync in the CRT modes | `csync` | 1 for the [SCART cables](#composite-sync) that need it | 0 | O, web |

### Composite sync
Some SCART cables only use the HSync pin, or mix HSync and VSync with an XNOR gate. With `csync=1`, in the
CRT modes, both pulses come out together on the HSync pin (H xor V, active low) and the VSync pin stays at
1, as ESPectrum does.

If `video_sync` is on too, the loader sets the same in ESPectrum from 1.5 and in CPCESP from 1.0.

## Controllers
| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| Turn on DB9 adapter or mouse in emulators | `joystick_sync` | 1 leaves the [DB9 adapter](controllers.md#db9-joysticks) or the [PS/2 mouse](controllers.md#ps2-mouse) the loader found selected in the emulator | 1 | O, web |
| Turn off the reset button (once) | `reset_button_off` | 1 turns off the [reset button](emulator-settings.md#reset-button) of the next emulator booted. Then it returns to 0 automatically | 0 | O, web |
| Tell the emulators the board | `board_sync` | 1 tells the emulators [which board they run on](emulator-settings.md#board) and how much PSRAM it has | 1 | O, web |
| Emulators without their start message | `start_msg_off` | 1 removes the [start message](emulator-settings.md#start-message) of the emulators; 0 leaves it as it is. It needs `board_sync=1` | 0 | O, web |
| Second PS/2 port | `ps2_port2` | `auto` listens on it where the board has it free; `off` does not use it | `auto` | |
| Bluetooth | `bluetooth` | 1 starts it in the menu | 1 | B, web |
| Share the pairings with the emulators | `bluetooth_share` | 1 [shares the paired devices](controllers.md#shared-with-the-emulators) with the emulators that have Bluetooth. It does not apply on boards without PSRAM | 1 | B, web |

## WiFi
| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| Network | `wifi_ssid` | the network to join; the value is everything after `=` | empty | N in the WiFi mode |
| Password of the network | `wifi_password` | commented out: it is [kept in the flash](wifi.md#where-the-password-is-kept). Written here, this one is used | the one in the flash | N in the WiFi mode |
| Kind of network | `wifi_mode` | `station` joins `wifi_ssid`; `ap` creates the own network of the board | `station` | N in the WiFi mode |
| Password of the own network | `ap_password` | 8 to 63 characters. Commented out: generated and [kept in the flash](wifi.md#where-the-password-is-kept) | the one in the flash | |
| Name on the network | `hostname` | the page is at `http://<hostname>.local` | `esp32loader` | |
| Keyboard layout for typing | `keyboard` | `us`, `uk`, `es`, `it`, `fr`, `de`, `be`, `no`; empty: from the language | empty | F2 while typing |

## FTP
The [FTP server](wifi.md#ftp) of the WiFi mode.

| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| FTP server in the WiFi mode | `ftp` | 1 turns it on | 0 | O, web |
| User | `ftp_user` | up to 63 characters; empty: any | empty | O, web |
| Password | `ftp_password` | commented out: the one typed in the options or on the page is kept in the flash of the board, as that [of the WiFi](wifi.md#where-the-password-is-kept). Written here, this one is used. Without one, none is asked for | the one in the flash | O, web |

## New versions
| Setting | In `loader.ini` | Values | Default | Changed from |
|---|---|---|---|---|
| Look for a new version of the loader when the WiFi mode starts | `loader_offer` | 1 only checks for a new loader, which is quick. If there is one, the board and the page offer it: ENTER installs it, ESC postpones it | 1 | O, web |
| Look for new versions of the emulators too when the WiFi mode starts | `update_check` | 1 looks for everything at the start; 0 only on request (U, or *Look for versions* on the web page) | 0 | O, web |
| Update the list of known versions (fingerprints) with each search | `db_update` | 1 downloads the [list of known images](technical.md#the-list-on-the-card) if there is a newer one; 0 only uses the one built into the loader | 1 | O, web |
| Include test versions | `update_channel` | `release`: only final versions; `prerelease`: test versions too, of the loader and of the emulators | `release` | O, web |
| Repository of the loader | `update_repo` | `owner/repo` on GitHub | `bmo00/emu-loader-esp32` | |
| Repositories of the emulators | `repo_espectrum`, `repo_cpcesp`, `repo_mspx` | `owner/repo`; empty: none | `EremusOne/ESPectrum`, `EremusOne/CPCESP_alpha`, empty | |
| Web installers of the emulators | `web_espectrum`, `web_cpcesp`, `web_mspx` | the address of the `manifest.json` of the official web installer of each emulator; empty: it is not searched | the official ones, below | |

**Web installers.** ESPectrum, CPCESP and MSPX are also published on their own web, with an installer that
flashes the board from the browser. The loader reads there which version there is and offers to download its
image, saved as `<emulator>.<version>.bin`. These installers give no SHA-256 to check the download against;
the [fingerprint](menu.md#fingerprints-and-origin) says whether the image is the official one.

The addresses are always the official ones. If the file has another, the loader corrects it at start-up:

    web_espectrum=https://retroespmachine.com/firmware/espectrum/manifest.json
    web_cpcesp=https://retroespmachine.com/firmware/cpcesp/manifest.json
    web_mspx=https://retroespmachine.com/firmware/mspx/manifest.json

## Extra emulators
Any other folder in `/.loader/firmwares` appears in the menu with its name. To give it a name, a system and
a place to look for versions, add a line to `loader.ini`. There is room for 16, from `extra_emulator1` to
`extra_emulator16`:

    extra_emulator1=<folder> | <name> | <system> | <models> | <owner/repo> | <files> | <web installer>

| Field | What it is |
|---|---|
| `folder` | its folder in `/.loader/firmwares` (letters, digits, `-` and `_`); the only one required |
| `name`, `system` | shown on its card of the menu; the name instead of a logo |
| `models` | the computers it emulates, scrolled on its card when it is selected |
| `owner/repo` | the GitHub repository of its releases, for the [WiFi mode](wifi.md) (its last 5 releases) |
| `files` | which files of each release are offered, separated by commas. Empty: the `.bin` and `.zip` whose name starts with that of the emulator or its folder and has the version in it |
| `web installer` | the address of the `manifest.json` of its web installer, as `web_espectrum` |

Each file is saved as `<name>.<tag>.bin`, where the tag of the release is the version. If an emulator
publishes several, add `:<suffix>` to tell them apart: they are saved as `<name>.<tag>.<suffix>.bin`.

For example, an emulator that publishes `firmware.bin` and `firmware_lite.bin` in every release:

    extra_emulator1=myemu | MyEmu | ZX Spectrum | 48K · 128K | owner/myemu | firmware.bin, firmware_lite.bin:lite

The loader [saves and restores](emulator-settings.md) the settings of the extra emulators like those of the
others, but writes nothing in them: not the video mode, nor the DB9 adapter, nor Bluetooth. Images that
cannot run on the board are marked like the others.

**Logo.** Without one, the card shows the name. One can be added from the [web page](wifi.md#emulators)
(*Change logo*, any image) or with `tools/make_logo.py <image.png> <folder> <card>`; it is saved as
`/.loader/logos/<folder>.img`.

[Extra emulators](extra-emulators.md) lists emulators for these boards with their line and a logo.

[`tools/loader.ini.example`](../../tools/loader.ini.example) is the file with every option and a comment
on each.
