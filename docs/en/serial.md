# Commands over the serial port

[README](../../README.md) · [Settings](loader-ini.md) · [How the loader works](technical.md) · [Building](building.md) · [Español](../es/serial.md)

The loader used from a computer through the USB port of the board, with nobody at it: for automatic tests and to
see what it is doing. A program lists the versions of the card, starts one, presses keys of the menu, takes a
screenshot and reads the log, the settings and any file.

- [Turning it on](#turning-it-on)
- [A command and its answer](#a-command-and-its-answer)
- [Commands](#commands)
- [Errors](#errors)
- [From the command line](#from-the-command-line)
- [Limits](#limits)

## Turning it on
It is off unless `loader.ini` has `serial_control=1`. It can also be changed on the web page (Board, Settings),
and counts from the next start. The port is the one of the log: 115200 baud, 8 bits, no parity, one stop bit.

Leave it off on a board that is not used this way. On the **ESPectrum** board the pin where the port listens is also
a column of the ZX Spectrum keyboard (Caps Shift, A, Q, 1, 0, P, Enter and Space): with the setting on, that column
waits for a moment while a command arrives. The ESPectrum+ and the other boards do not share the pin.

## A command and its answer
A command is a line of text that starts with `@emu` and a space, and ends with a line end (`\n`, `\r` or both):

    @emu <command> [arguments]

The answer is none, one or many lines of data, and a last line that says how it ended:

    @emu: <a line of what was asked for>
    @emu ok

or, when it could not be done:

    @emu error <code>

Every line of an answer starts with `@emu`, so a program tells them from the lines of the log, which go out of the
same port. Anything the board receives that is not a command does nothing: a line that does not start with `@emu `,
is longer than 120 characters or holds control bytes is dropped whole. A program does well to send an empty line
before each command, and to wait for the end of an answer before the next one.

    @emu info
    @emu: version=1.2.0
    @emu: loaded=espectrum/ESPectrum.1.5
    @emu: uptime_ms=18230
    @emu: heap_free=96312
    @emu: heap_block=65536
    @emu: heap_least=90104
    @emu: psram_free=4169728
    @emu: board=ESPectrum+
    @emu: psram_kb=4096
    @emu: video=vga384_60
    @emu: language=en
    @emu ok

## Commands
The name of a command may be in upper or lower case.

| Command | What it does | Lines of the answer |
|---|---|---|
| `help` | the commands there are | one, with all of them |
| `info` | the board and the loader now | `key=value`: `version` of the loader, `loaded` (the id of the version in the flash, empty if none), `uptime_ms`, `heap_free`, `heap_block` and `heap_least` (bytes of internal RAM free, its largest block and its lowest since the start), `psram_free`, `board`, `psram_kb`, `video` and `language` (as in `loader.ini`) |
| `list` | the versions of the card | one for each: its id, its version, `loaded` or `-`, `hidden` or `-`, separated by tabs |
| `boot <id> [preset]` | flashes that version, if it is not the loaded one, and starts it, as Enter does in the menu; with the name of a [preset](emulator-settings.md#presets), with its settings. The board restarts right after the answer, and the loader is not there again until the emulator restarts into it | none |
| `key <name>` | presses and releases a key in the screen that is waiting: a letter or a digit as itself (`w`, `W`, `3`), or `up`, `down`, `left`, `right`, `enter`, `esc`, `space`, `tab`, `del`, `backspace`, `home`, `end`, `pageup`, `pagedown`, `print`, `f1` to `f12` | none |
| `shot` | a screenshot into `/.loader/screenshots/`, as Print Screen does; `ls .loader/screenshots` shows it a moment later | none |
| `log [bytes]` | the end of `/loader.log`, from the start of a line: the last 8192 bytes, or as many as said. It needs `log=1` | the lines of the log |
| `settings` | `loader.ini` as it is on the card, without the lines of the passwords | its lines |
| `nvs` | the settings of the emulator in the flash | one for each: namespace, key, type and value, separated by tabs |
| `ls [folder]` | a folder of the card; without one, its root | one for each entry: its name and its size in bytes, or `dir`, separated by a tab |
| `get <file>` | a file of the card. Not `loader.ini`: `settings` gives it without passwords | `size=<bytes>`, then the file in base64, 57 bytes a line |
| `restart` | restarts the board into the menu | none |

The id of a version is the one `list` gives, such as `espectrum/ESPectrum.1.5`. Paths are relative to the root of the
card, with `/` between folders and without `..`. The name of a preset and a path may have spaces: they go to the end
of the line.

## Errors

| Code | Meaning |
|---|---|
| `command` | there is no such command |
| `arguments` | one is missing |
| `key` | there is no key with that name |
| `missing` | that version, file or folder is not there (for `log`: there is no log file) |
| `preset` | that cannot be the name of a preset |
| `path` | a path that is not allowed |
| `write` | the card could not be written |
| `read` | the file or the settings of the emulator could not be read |
| `memory` | not enough memory for it now |
| `menu` | the screen that is on cannot answer that |

A preset that is not on the card is not an error of `boot`: the menu says so on the screen and in the log, and the
version starts with the settings it had.

## From the command line
`tools/board_test.py serial` sends one command and prints its answer without the marks. It ends with 0 after `ok`,
with 1 after an error (the code goes to the standard error) and with 2 if the board does not answer. It needs
pyserial (see [Building](building.md)).

    tools/board_test.py serial --port /dev/ttyUSB0 info
    tools/board_test.py serial --port /dev/ttyUSB0 list
    tools/board_test.py serial --port /dev/ttyUSB0 key down
    tools/board_test.py serial --port /dev/ttyUSB0 boot espectrum/ESPectrum.1.5 128K
    tools/board_test.py serial --port /dev/ttyUSB0 get loader.log --out board.log
    tools/board_test.py serial --port COM5 get .loader/screenshots/screen-0001.bmp

`get` writes the file, here with its own name or where `--out` says, and checks its size. `--timeout` is how many
seconds without anything from the board it waits (10). `tools/board_test.py monitor` shows the log of the same port.

Opening the port restarts many boards (their USB chip does it through the DTR and RTS lines): the tool opens it
with both lines released. With another program, turn that off in it.

## Limits
- Commands are attended **while a screen of the menu waits for a key**: the list, the options, the help, a
  question. While the loader flashes, downloads or searches, a command waits for the end.
- **Not in the WiFi mode** nor in the emulators: there the web page and its API do the same and more
  ([Web API](technical.md#web-api)). `key w` goes into the WiFi mode; from then on the port only brings the log.
- A message that goes away by itself after some seconds is not held by a command: `shot` right after the key that
  brings it catches it.
- The port sends about 11 KB a second, and `get` in base64 a third less: a screenshot takes some 15 seconds.
