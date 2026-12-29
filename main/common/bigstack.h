// Tasks with their stack in PSRAM: the ones of the web server, HTTPS, Bluetooth and the names on the network take
// 25 KB of the internal memory that WiFi and Bluetooth need. Only with PSRAM and a chip of revision 3: on the older ones the ROM
// code reads wrong data from PSRAM now and then, and a stack is no place for that.
// Such a task cannot touch the flash (the PSRAM is out of reach while the flash is read or written):
// the calls of ESP-IDF that do it are taken over by the linker (--wrap, CMakeLists.txt) and made by a
// small task of their own.
#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

bool bigStacksInPsram();
// As xTaskCreatePinnedToCore, on core 0; the task ends with bigStackEnd(), not with vTaskDelete()
bool bigStackTask(TaskFunction_t f, const char * name, uint32_t bytes, void * arg, UBaseType_t priority);
[[noreturn]] void bigStackEnd();
