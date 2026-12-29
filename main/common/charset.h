// The letters of names and texts: UTF-8 on the card, on the network and in the texts of the loader, one
// byte a letter in the fonts of the screen (Latin-1). Plain C++, tested on the PC (tests/).
#pragma once
#include <string>

// For the screen, a byte for each letter: what the fonts lack goes as the plain letter or sign nearest to
// it (dashes, curly quotes, letters of Central Europe), an accent apart joins its letter (as macOS
// writes them), Cyrillic is written in Latin letters, some of them two or more, and '?' stands for the rest.
std::string latin1(std::string const & utf8);
std::string utf8(std::string const & latin1);  // back, for text cut in that codepage

// Latin-1 text in `room` letters at most, "~" in place of its middle: names that only differ at the end
// (beta1, beta2) are told apart.
std::string shorten(std::string const & latin1, size_t room);

// The first `bytes` bytes of the text at most, without cutting a letter in two.
std::string utf8Cut(std::string const & s, size_t bytes);

// The name with a '_' for each byte FAT does not take: control characters, \\ / : * ? " < > |, 0x7F and what
// is not UTF-8 (a name inside a zip, or of a card written by a PC, can have them). The same name if it is
// good. One of only dots and spaces, which FAT takes as empty, gets a '_' at its end.
std::string fatName(std::string const & s);

// A name inside a zip as UTF-8: old zips have it in codepage 437. marked: the zip says it is UTF-8
// (bit 11 of its flags); some tools write UTF-8 without saying it, so a name that reads as such stays.
std::string zipName(std::string const & raw, bool marked);
