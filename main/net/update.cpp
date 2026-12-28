#include "update.h"

#include <stdio.h>

#include "esp_ota_ops.h"

#include "catalog.h"
#include "expand.h"
#include "logger.h"
#include "sdcard.h"
#include "versions.h"

SystemResult installSystem(std::string const & part, AppInfo & app) {
  bool ok = checkApp(part, app);
  // the partition of the loader or, on a board with slots, one as big as the one it will go in
  const esp_partition_t * p =
      hasSlots() ? slotPartition(0)
                 : esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
  // a loader for this partition table (older ones were two apps), that fits
  bool loader = ok && app.project == LOADER_PROJECT &&
                parseVersion(app.version).release >= parseVersion(LOADER_MIN_VERSION).release &&
                // the versions before the slots do not start with their table
                (!hasSlots() || parseVersion(app.version).release > parseVersion(LAST_WITHOUT_SLOTS).release);
  if (!loader || !p || app.length > p->size) {
    remove(part.c_str());
    LOG("update rejected, %s %s", ok ? app.project.c_str() : "not a complete app image", ok ? app.version.c_str() : "");
    return SYSTEM_REJECTED;
  }
  sdWritable(UPDATE_BIN);  // one put there by hand may not let it be replaced
  if (!replaceFile(part, UPDATE_BIN)) return SYSTEM_FAILED;
  FILE * f = fopen(NETWORK_START, "wb");
  if (f) fclose(f);
  LOG("loader %s received, installing it", app.version.c_str());
  return SYSTEM_SAVED;
}
