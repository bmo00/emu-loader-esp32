// The commands over the serial port: lines, noise, names of keys and what a command may read.
#include <string.h>
#include <string>
#include <vector>

#include "serialcmd.h"
#include "test.h"

// The lines that come out of `bytes`, joined with '|'
static std::string lines(std::string const & bytes) {
  SerialLines port;
  std::string out, line;
  for (char c : bytes)
    if (port.feed((uint8_t)c, line)) out += line + "|";
  return out;
}

void testSerial() {
  // lines: both ends, empty ones, and what is not text or too long is dropped whole
  CHECK(lines("@emu info\r\n@emu list\n\n\r@emu help") == "@emu info|@emu list|");
  CHECK(lines(std::string("@emu in\x01"
                          "fo\n@emu list\n",
                          21)) == "@emu list|");
  CHECK(lines(std::string("\0\xff\x7f garbage\n@emu info\n", 22)) == "@emu info|");
  const std::string full = "@emu get " + std::string(SERIAL_LINE_MAX - 9, 'a');
  CHECK(lines(full + "\n") == full + "|" && lines(full + "a\n@emu info\n") == "@emu info|");
  CHECK(lines(std::string(5000, 'a') + " @emu restart\n").empty());
  // only what starts as a command is kept, and it is known from its first byte
  CHECK(lines("I (312) boot: ok\n @emu info\n@emuinfo\n@EMU info\n@emu\n@emu list\n") == "@emu|@emu list|");
  {
    SerialLines port;
    std::string line;
    CHECK(!port.command() && !port.feed('@', line) && port.command() && !port.feed('x', line) && !port.command());
    // noise without a line end takes what follows with it, unless the port was quiet in between
    for (char c : std::string("@emu info")) port.feed((uint8_t)c, line);
    CHECK(!port.command() && !port.feed('\n', line));
    port.feed(0x80, line);
    port.quiet();
    for (char c : std::string("@emu info")) port.feed((uint8_t)c, line);
    CHECK(port.command() && port.feed('\r', line) && line == "@emu info" && !port.command());
    // a command half typed is not lost by a pause
    port.feed('@', line);
    port.quiet();
    CHECK(port.command());
  }
  CHECK(lines("@emu boot espectrum/a 128K espa\xc3\xb1ol\n") == "@emu boot espectrum/a 128K espa\xc3\xb1ol|");

  // a command starts with the mark and a space; the rest of the port is noise
  std::string name;
  std::vector<std::string> args;
  CHECK(serialParse("@emu info", name, args) && name == "info" && args.empty());
  CHECK(serialParse("@emu   KEY   Enter  ", name, args) && name == "key" && args.size() == 1 && args[0] == "Enter");
  CHECK(serialParse("@emu log 2000 more", name, args) && name == "log" && args.size() == 2 && args[1] == "more");
  CHECK(!serialParse("info", name, args) && !serialParse("@emu", name, args) && !serialParse("@emu ", name, args));
  CHECK(!serialParse("@emuinfo", name, args) && !serialParse(" @emu info", name, args));
  CHECK(!serialParse("I (312) boot: @emu restart", name, args) && !serialParse("@EMU info", name, args));
  // text with spaces at the end: the preset of boot, the path of get and ls
  CHECK(serialParse("@emu boot espectrum/ESPectrum.1.5  128K es ", name, args) && args.size() == 2 &&
        args[0] == "espectrum/ESPectrum.1.5" && args[1] == "128K es");
  CHECK(serialParse("@emu boot msx/a", name, args) && args.size() == 1);
  CHECK(serialParse("@emu get my games/a b.txt", name, args) && args.size() == 1 && args[0] == "my games/a b.txt");
  CHECK(serialParse("@emu ls", name, args) && args.empty());
  CHECK(serialParse("@emu ls rom sets", name, args) && args.size() == 1 && args[0] == "rom sets");

  // keys
  CHECK(serialKey("w") == 'w' && serialKey("W") == 'W' && serialKey("7") == '7');
  CHECK(serialKey("up") == SK_UP && serialKey("Enter") == SK_ENTER && serialKey("ESC") == SK_ESC);
  CHECK(serialKey("pagedown") == SK_PAGEDOWN && serialKey("print") == SK_PRINT);
  CHECK(serialKey("f1") == SK_F1 && serialKey("F12") == SK_F1 + 11 && serialKey("f9") == SK_F1 + 8);
  CHECK(!serialKey("") && !serialKey("-") && !serialKey("f0") && !serialKey("f13") && !serialKey("f01"));
  CHECK(!serialKey("fx") && !serialKey("entr") && !serialKey("ab") && !serialKey("f123"));

  // files: inside the card, and never the settings with their passwords
  CHECK(serialPathOk("loader.log") && serialPathOk("espectrum/roms/a b.rom") && serialPathOk("loader.ini.old"));
  CHECK(!serialPathOk("") && !serialPathOk("/loader.log") && !serialPathOk("../x") && !serialPathOk("a/../b"));
  CHECK(!serialPathOk("a//b") && !serialPathOk("a/") && !serialPathOk("./a") && !serialPathOk("a\\b"));
  CHECK(!serialPathOk("loader.ini") && !serialPathOk("LOADER.INI") && !serialPathOk(std::string(181, 'a')));
  CHECK(serialSecret("wifi_password=x") && serialSecret("  AP_Password = y") && serialSecret("ftp_password\t=z"));
  CHECK(!serialSecret("wifi_ssid=Home") && !serialSecret("; wifi_password: the key") && !serialSecret(""));
  CHECK(!serialSecret("wifi_passwords=1") && !serialSecret("ftp=1") && !serialSecret("   "));

  // base64
  CHECK(serialBase64((const uint8_t *)"", 0).empty() && serialBase64((const uint8_t *)"f", 1) == "Zg==");
  CHECK(serialBase64((const uint8_t *)"fo", 2) == "Zm8=" && serialBase64((const uint8_t *)"foobar", 6) == "Zm9vYmFy");
  const uint8_t high[] = { 0xFB, 0xFF, 0xFE, 0x00 };
  CHECK(serialBase64(high, 4) == "+//+AA==" && serialBase64(std::vector<uint8_t>(57, 0).data(), 57).size() == 76);
}
