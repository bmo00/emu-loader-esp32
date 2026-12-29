#include "logger.h"

#include <mutex>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>

#include "esp_timer.h"

#include "catalog.h"

#define LOG_FILE SD_ROOT "/loader.log"
#define OLD_FILE SD_ROOT "/loader.old.log"
static constexpr long LOG_LIMIT = 64 * 1024;

static constexpr size_t PENDING_LIMIT = 3072;  // bytes kept while the card is in use

static bool toCard = false;
static bool (*tryCard)() = nullptr;
static void (*unlockCard)() = nullptr;
static std::mutex pendingLock;
static std::string pending;  // lines not in the file yet
static int lost = 0;         // lines that did not fit in it

void logCardLock(bool (*tryLock)(), void (*unlock)()) {
  tryCard = tryLock;
  unlockCard = unlock;
}

void logFlush() {
  if (tryCard && !tryCard()) return;  // in use: the next time
  std::string lines;
  int missing;
  {
    std::lock_guard<std::mutex> g(pendingLock);
    lines.swap(pending);
    missing = lost;
    lost = 0;
  }
  if (!lines.empty()) {
    struct stat st;
    if (stat(LOG_FILE, &st) == 0 && st.st_size > LOG_LIMIT) {
      remove(OLD_FILE);
      if (rename(LOG_FILE, OLD_FILE) != 0) remove(LOG_FILE);  // the old one cannot be deleted: this does not grow on
    }
    // opened and closed every time: the board can be reset at any moment
    FILE * f = fopen(LOG_FILE, "ab");
    if (f) {
      fwrite(lines.data(), 1, lines.size(), f);
      if (missing) fprintf(f, "             (%d lines more, not kept)\r\n", missing);
      fclose(f);
    }
  }
  if (tryCard) unlockCard();
}

void logToCard(bool enabled) {
  if (toCard && !enabled) logFlush();
  toCard = enabled;
}

void logf_(const char * format, ...) {
  char line[200];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  printf("loader: %s\n", line);
  if (!toCard) return;
  char when[20];
  snprintf(when, sizeof(when), "%8d ms  ", (int)(esp_timer_get_time() / 1000));
  {
    std::lock_guard<std::mutex> g(pendingLock);
    if (pending.size() + strlen(line) + sizeof(when) > PENDING_LIMIT)
      ++lost;
    else
      pending.append(when).append(line).append("\r\n");
  }
  logFlush();
}
