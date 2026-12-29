// The rest of the flash of a board with more than 4 MB: a new partition table with slots (slots.h) and
// the bootloader that starts them, written by the loader itself, once, after asking. A board of 4 MB,
// or with a table that is not the one of the loader, is left as it is.
#pragma once
#include <functional>

#include "esp_partition.h"

#include "bootrecord.h"
#include "swap.h"

// The table of this board has slots
bool hasSlots();
const esp_partition_t * slotPartition(unsigned n);  // nullptr if there is none
// Slot this loader runs from, BOOT_NO_SLOT without slots
uint8_t runningSlot();
bool readBootRecord(boot_record_t & r);
esp_err_t writeBootRecord(boot_record_t r);  // over the older copy; number and check are set here

// Bytes of the flash chip, by its JEDEC id, whatever the table uses; 0 if it does not say
uint32_t flashChipSize();
// More flash than the table uses
bool canExpand();
// Whether to ask at this start: until the user says no, or once after choosing it in the options (askSlots)
bool offerExpand();
void askSlots();
// Asks, and makes the slots: restarts when done. NO_FAILURE: the user said no. A failure before the
// table is written leaves the board starting as before. beforeWriting: saves what the emulator loaded has
Failure expand(SwapUi & ui, std::function<Failure()> const & beforeWriting);
