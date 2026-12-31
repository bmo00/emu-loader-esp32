// The loader used from a computer through its serial port (the USB one of the board), for tests without anybody at
// it. Off unless loader.ini has serial_control=1. A command is a line of text at the speed of the log:
//
//   @emu <command> [arguments]
//
// and its answer, lines that start with the same mark, so that a program tells them from the log:
//
//   @emu: <a line of what was asked for>      none, one or many
//   @emu ok                                    or: @emu error <code>
//
// Commands (docs/en/serial.md): help, info, list, boot <id> [preset], key <name>, shot, log [bytes], settings, nvs,
// ls [folder], get <file>, restart. They are attended while a screen waits for a key, in the task of that screen.
// Anything that is not a command is noise (serialcmd.h): on the ESPectrum the pin of the port is also a column of the
// keyboard, which is why this is off by default, and why that column waits while bytes come (zxkeyboard.h).
#pragma once
#include <string>

// What the program that runs gives the commands; a null one answers "error menu"
struct SerialHost {
  // more lines for `info`, as "key=value"
  void (*info)(void (*put)(std::string const & line)) = nullptr;
  // the versions of the card, one a line: "<id> TAB <version> TAB <loaded|-> TAB <hidden|->"
  void (*list)(void (*put)(std::string const & line)) = nullptr;
  // whether that id is a version of the card
  bool (*has)(std::string const & id) = nullptr;
};

// Starts listening: from then on waitKeyOf (input.h) attends the commands. zxColumn: the pin of the port is a
// column of the membrane keyboard (the ESPectrum board)
void serialStart(SerialHost const & host, bool zxColumn);
