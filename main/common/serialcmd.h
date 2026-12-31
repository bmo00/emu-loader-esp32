// Commands over the serial port (serialctl.h): what does not need the ESP32. A command is a line that starts with
// SERIAL_MARK; anything else on the port is noise, and does nothing. Plain C++, tested on the PC (tests/).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

#define SERIAL_MARK "@emu"
// of a command, without its line end: the port keeps 128 bytes between two reads (serialctl.cpp)
static constexpr size_t SERIAL_LINE_MAX = 120;

// The bytes of the port, into lines: true when `c` ends one, which is then in `line`. A line that does not start
// with the mark and a space, is too long or has a byte that is not text is dropped whole, so noise never grows in
// memory nor ends up as a command
class SerialLines {
public:
  bool feed(uint8_t c, std::string & line);
  // Nothing has come for a while: noise without a line end does not take the next command with it
  void quiet();
  // A command is on its way: what has come of this line is the start of one
  bool command() const { return !bad && !text.empty(); }

private:
  std::string text;
  bool bad = false;
};

// A line as a command: its name, in lower case, and its arguments, which spaces separate (the last one keeps its
// spaces when `name` takes text at the end: serialTakesText). False if it is not one
bool serialParse(std::string const & line, std::string & name, std::vector<std::string> & args);

// The key a name is, for the command `key`: a letter or a digit as itself, or one of the names of SERIAL_KEYS.
// The code of its character below 256, SerialKey from there on, 0 if it is none
enum SerialKey {
  SK_UP = 256,
  SK_DOWN,
  SK_LEFT,
  SK_RIGHT,
  SK_ENTER,
  SK_ESC,
  SK_SPACE,
  SK_TAB,
  SK_DELETE,
  SK_BACKSPACE,
  SK_HOME,
  SK_END,
  SK_PAGEUP,
  SK_PAGEDOWN,
  SK_PRINT,
  SK_F1,  // to SK_F1 + 11
};
int serialKey(std::string const & name);

// A path of the card that a command may read: relative to its root, without `..`, and not loader.ini, which the
// command `settings` gives without its passwords
bool serialPathOk(std::string const & path);
// A line of loader.ini that holds a password
bool serialSecret(std::string const & line);
// Up to 57 bytes as a line of base64
std::string serialBase64(const uint8_t * data, size_t size);
