// The passwords of the WiFi and of the FTP server, in the partition of the loader (ldrnvs) and not on the card, where anyone
// who has it, or the web page open, could read them. They are not encrypted: a copy of the flash holds them.
#pragma once
#include <string>

static const char * const SECRET_WIFI = "wifi";  // of the network joined: its name, a line end and its password
static const char * const SECRET_AP = "ap";      // of the own network
static const char * const SECRET_FTP = "ftp";    // of the FTP server

// Empty if there is none. The partition is left as it was: open for Bluetooth, or not
std::string secretRead(const char * key);
bool secretWrite(const char * key, std::string const & value);
