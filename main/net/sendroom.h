// Room for the WiFi to hear the answers while something is sent, on a board without PSRAM. What is sent stays in memory
// until the other side says that it has it, and the WiFi needs 1.7 KB in one piece for each packet that comes. Without
// it the board does not hear those answers, nothing is given back, and the transfer is cut 20 s later.
#pragma once
#include <stddef.h>

#ifdef ESP_PLATFORM
// How many of `bytes` to send now to a socket: a packet, when there is room for the answers to it or nothing sent
// before is waiting for one. All of them with PSRAM
size_t roomToSend(int fd, size_t bytes);
#else
inline size_t roomToSend(int, size_t bytes) { return bytes; }
#endif
