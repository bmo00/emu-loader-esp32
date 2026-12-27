// Messages for diagnosis: always on the serial port, and in /loader.log when log=1 in loader.ini.
#pragma once

void logToCard(bool enabled);
// Functions that try to keep the card for the log file (false: in use) and leave it, for apps with other tasks
// using the card. A message never waits for the card: it stays in memory until the next one, or logFlush().
void logCardLock(bool (*tryLock)(), void (*unlock)());
void logFlush();
void logf_(const char * format, ...) __attribute__((format(printf, 1, 2)));
#define LOG(...) logf_(__VA_ARGS__)
