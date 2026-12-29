// SD card on SPI, mounted at SD_ROOT. Same pins on every board but MISO: GPIO 2 (TTGO VGA32,
// ESPectrum) or GPIO 35 (Olimex ESP32-SBC-FabGL). Both are tried the first time.
#pragma once
#include <stdint.h>

// Mounts the card and then sets its clock explicitly, as ESPectrum does: with a big frame buffer
// the card may otherwise stay at the 400 kHz used to start it.
bool sdMount(int kHz);
void sdUnmount();
int sdClockKHz();  // the clock in use after mounting, for the log
int sdMisoPin();
// What the card says of itself (its CID), and its format; maker 0 without a card
struct SdCard {
  int maker, month, year;
  char name[8];
  const char * format;
};
SdCard sdCard();

// The space of the card, in bytes; total 0: not known. sdSpace() asks FatFs: at once when the card says how
// much is free, but it may count the whole FAT the first time, some seconds. sdSpaceKnown() is what the last
// one found, without using the card.
struct SdSpace {
  uint64_t free, total;
};
SdSpace sdSpace();
SdSpace sdSpaceKnown();
void sdSpaceKnow(SdSpace const & s);  // known from before a restart (Screen::resume)
// Whether that many bytes fit. The number the card gives may be wrong (it was taken out while something was
// being written), so the free clusters are counted before saying no. True if the space is not known.
bool sdFits(uint64_t bytes);

// Leaves FatFs next to free clusters, so the next file written does not wait for it to read the table: at once
// if it already is, under 1 s if not. From then on, writing over a file does not send it back to the clusters
// that file had, which may be in the middle of a full zone.
void sdFindFree();

// Takes the read-only attribute away from a file, which cannot be deleted nor written with it
void sdWritable(const char * path);

// While a folder is emptied: its sectors that are read no more (fatsweep.h); null at the end
class DeletedSectors;
void sdSkip(DeletedSectors * known);

uint64_t sdCapacity();  // bytes of the card mounted, 0 if none   // GPIO the card answered on, -1 if it never did
