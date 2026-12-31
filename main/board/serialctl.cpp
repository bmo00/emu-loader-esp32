#include "serialctl.h"

#include <algorithm>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <vector>

#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "hal/uart_ll.h"
#include "nvsread.h"
#include "rom/gpio.h"
#include "soc/gpio_sig_map.h"

#include "capture.h"
#include "catalog.h"
#include "input.h"
#include "logger.h"
#include "network.h"
#include "presets.h"
#include "restart.h"
#include "serialcmd.h"
#include "swap.h"
#include "zxkeyboard.h"

static SerialHost host;
static SerialLines lines;
static int pendingUp = 0;             // the key of the last `key`, to be released
static int64_t lastByteUs = 0;        // when the port last brought something
static int64_t commandUs = -1000000;  // when it last brought a part of a command
static QueueHandle_t ready;           // the lines that came whole
static constexpr int QUIET_US = 100000;

// A line of an answer. The port sends 11 KB a second and the menu waits for it: every few lines the other tasks
// get their turn, so a long file does not keep them waiting
static void data(std::string const & line) {
  static int sent = 0;
  printf(SERIAL_MARK ": %s\n", line.c_str());
  if (++sent % 8 == 0) vTaskDelay(1);
}
static void done() {
  printf(SERIAL_MARK " ok\n");
  fflush(stdout);
}
static void error(const char * code) {
  printf(SERIAL_MARK " error %s\n", code);
  fflush(stdout);
}

static fabgl::VirtualKey vkOf(int key) {
  if (key >= 'a' && key <= 'z') return (fabgl::VirtualKey)(fabgl::VK_a + key - 'a');
  if (key >= 'A' && key <= 'Z') return (fabgl::VirtualKey)(fabgl::VK_A + key - 'A');
  if (key >= '0' && key <= '9') return (fabgl::VirtualKey)(fabgl::VK_0 + key - '0');
  if (key >= SK_F1 && key < SK_F1 + 12) return (fabgl::VirtualKey)(fabgl::VK_F1 + key - SK_F1);
  switch (key) {
  case SK_UP: return fabgl::VK_UP;
  case SK_DOWN: return fabgl::VK_DOWN;
  case SK_LEFT: return fabgl::VK_LEFT;
  case SK_RIGHT: return fabgl::VK_RIGHT;
  case SK_ENTER: return fabgl::VK_RETURN;
  case SK_ESC: return fabgl::VK_ESCAPE;
  case SK_SPACE: return fabgl::VK_SPACE;
  case SK_TAB: return fabgl::VK_TAB;
  case SK_DELETE: return fabgl::VK_DELETE;
  case SK_BACKSPACE: return fabgl::VK_BACKSPACE;
  case SK_HOME: return fabgl::VK_HOME;
  case SK_END: return fabgl::VK_END;
  case SK_PAGEUP: return fabgl::VK_PAGEUP;
  case SK_PAGEDOWN: return fabgl::VK_PAGEDOWN;
  case SK_PRINT: return fabgl::VK_PRINTSCREEN;
  default: return fabgl::VK_NONE;
  }
}

static void info() {
  data(std::string("version=") + esp_ota_get_app_description()->version);
  cardLock();
  std::string loaded = loadedId();
  cardUnlock();
  data("loaded=" + loaded);
  data("uptime_ms=" + std::to_string(esp_timer_get_time() / 1000));
  data("heap_free=" + std::to_string(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
  data("heap_block=" + std::to_string(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
  data("heap_least=" + std::to_string(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
  data("psram_free=" + std::to_string(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
  if (host.info) host.info(data);
  done();
}

// The end of a file of text, line by line. Passwords never go out
static void sendText(const char * path, long last, bool settings) {
  cardLock();
  FILE * f = fopen(path, "rb");
  if (!f) {
    cardUnlock();
    return error("missing");
  }
  if (last > 0 && fseek(f, 0, SEEK_END) == 0) {
    long size = ftell(f);
    fseek(f, size > last ? size - last : 0, SEEK_SET);
    if (size > last) {  // from the start of a line
      int c;
      while ((c = fgetc(f)) != EOF && c != '\n') {}
    }
  }
  static char line[256];
  while (fgets(line, sizeof(line), f)) {
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    if (settings && serialSecret(line)) continue;
    data(line);
  }
  fclose(f);
  cardUnlock();
  done();
}

// The settings of the emulator loaded: "<namespace> TAB <key> TAB <type> TAB <value>"
static void nvs() {
  const esp_partition_t * p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
  if (!p) return error("missing");
  std::vector<NvsSetting> settings;
  bool noRoom = false;
  if (!nvsSettings([p](uint32_t o, uint8_t * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; },
                   p->size, settings, &noRoom))
    return error(noRoom ? "memory" : "read");
  for (auto const & s : settings) data(s.space + "\t" + s.key + "\t" + s.type + "\t" + s.value);
  done();
}

// A folder of the card: "<name> TAB <size, or dir>"
static void ls(std::string const & folder) {
  if (!folder.empty() && !serialPathOk(folder)) return error("path");
  std::string path = std::string(SD_ROOT) + (folder.empty() ? "" : "/" + folder);
  cardLock();
  DIR * d = opendir(path.c_str());
  if (!d) {
    cardUnlock();
    return error("missing");
  }
  while (dirent * e = readdir(d)) {
    struct stat st;
    if (stat((path + "/" + e->d_name).c_str(), &st) != 0) continue;
    data(std::string(e->d_name) + "\t" + (S_ISDIR(st.st_mode) ? "dir" : std::to_string((long)st.st_size)));
  }
  closedir(d);
  cardUnlock();
  done();
}

// A file of the card in base64, 57 bytes a line, after a line with its size
static void get(std::string const & file) {
  if (!serialPathOk(file)) return error("path");
  cardLock();
  FILE * f = fopen((std::string(SD_ROOT "/") + file).c_str(), "rb");
  struct stat st;
  if (!f || fstat(fileno(f), &st) != 0 || S_ISDIR(st.st_mode)) {
    if (f) fclose(f);
    cardUnlock();
    return error("missing");
  }
  data("size=" + std::to_string((long)st.st_size));
  uint8_t part[57];
  size_t n;
  while ((n = fread(part, 1, sizeof(part), f)) > 0) data(serialBase64(part, n));
  bool ok = !ferror(f);
  fclose(f);
  cardUnlock();
  if (ok)
    done();
  else
    error("read");
}

// A version flashed and started at the next start of the menu, as the web page asks for it (BOOT_REQUEST)
static void boot(std::vector<std::string> const & args) {
  if (args.empty()) return error("arguments");
  if (!host.has) return error("menu");
  if (!host.has(args[0])) return error("missing");
  if (args.size() > 1 && !presetNameOk(args[1])) return error("preset");
  cardLock();
  FILE * f = fopen(BOOT_REQUEST, "wb");
  bool ok = f != nullptr;
  if (f) {
    fprintf(f, "%s\tboot%s%s\n", args[0].c_str(), args.size() > 1 ? "\tpreset=" : "",
            args.size() > 1 ? args[1].c_str() : "");
    ok = fclose(f) == 0;
  }
  cardUnlock();
  if (!ok) return error("write");
  LOG("serial: booting %s requested", args[0].c_str());
  done();
  logFlush();
  vTaskDelay(pdMS_TO_TICKS(100));
  restartToMenu();
}

// One command; the key it presses, if it is `key`
static fabgl::VirtualKey run(std::string const & name, std::vector<std::string> const & args) {
  if (name == "help") {
    data("help, info, list, boot <id> [preset], key <name>, shot, log [bytes], settings, nvs, ls [folder], "
         "get <file>, restart");
    done();
  } else if (name == "info")
    info();
  else if (name == "list") {
    if (!host.list) {
      error("menu");
    } else {
      host.list(data);
      done();
    }
  } else if (name == "boot")
    boot(args);
  else if (name == "key") {
    int key = args.empty() ? 0 : serialKey(args[0]);
    fabgl::VirtualKey vk = vkOf(key);
    if (vk == fabgl::VK_NONE) {
      error("key");
    } else {
      pendingUp = (int)vk;
      done();
      return vk;
    }
  } else if (name == "shot") {
    captureRequest("serial");
    done();
  } else if (name == "log")
    sendText(SD_ROOT "/loader.log", args.empty() ? 8192 : atol(args[0].c_str()), false);
  else if (name == "settings")
    sendText(SD_ROOT "/loader.ini", 0, true);
  else if (name == "nvs")
    nvs();
  else if (name == "ls")
    ls(args.empty() ? "" : args[0]);
  else if (name == "get") {
    if (args.empty())
      error("arguments");
    else
      get(args[0]);
  } else if (name == "restart") {
    done();
    logFlush();
    vTaskDelay(pdMS_TO_TICKS(100));
    restartToMenu();
  } else
    error("command");
  return fabgl::VK_NONE;
}

// What has come, straight from the port: without the driver of ESP-IDF, which takes 10 KB and is not needed for
// lines this short. The port keeps 128 bytes, more than a command, and it is read many times a second; if noise fills
// it, what it held is dropped
static int readPort(uint8_t * bytes, int room) {
  if (UART0.int_raw.rxfifo_ovf) {
    uart_ll_rxfifo_rst(&UART0);
    UART0.int_clr.rxfifo_ovf = 1;
    return 0;
  }
  int n = std::min<int>(uart_ll_get_rxfifo_len(&UART0), room);
  if (n > 0) uart_ll_read_rxfifo(&UART0, bytes, n);
  return n;
}

// From the port to whole lines, which wait in `ready` for the menu. One reader only: the task of the keyboard when
// the pin is also its column (it has to know at once whether a command is coming), the menu otherwise
static void pump() {
  static uint8_t bytes[64];
  static char item[SERIAL_LINE_MAX + 1];
  int n;
  while ((n = readPort(bytes, sizeof(bytes))) > 0) {
    int64_t now = esp_timer_get_time();
    if (now - lastByteUs > QUIET_US) lines.quiet();
    lastByteUs = now;
    for (int i = 0; i < n; ++i) {
      std::string line;
      bool whole = lines.feed(bytes[i], line);
      if (whole || lines.command()) commandUs = now;
      if (!whole) continue;
      strlcpy(item, line.c_str(), sizeof(item));
      xQueueSend(ready, item, 0);  // no room: the program asked without waiting for its answers
    }
  }
}

// What waitKeyOf asks between two looks at the keyboard: the key of a command, pressed and then released
static fabgl::VirtualKey poll(bool * down) {
  if (pendingUp) {
    fabgl::VirtualKey vk = (fabgl::VirtualKey)pendingUp;
    pendingUp = 0;
    *down = false;
    return vk;
  }
  if (!zxColumnBusy) pump();
  static char item[SERIAL_LINE_MAX + 1];
  while (xQueueReceive(ready, item, 0) == pdTRUE) {
    std::string name;
    std::vector<std::string> args;
    if (!serialParse(item, name, args)) continue;
    fabgl::VirtualKey vk = run(name, args);
    if (vk != fabgl::VK_NONE) {
      *down = true;
      return vk;
    }
  }
  return fabgl::VK_NONE;
}

// The column of the keyboard that is also the pin of the port: a key of it looks like bytes to the port, and bytes
// look like its keys. They are told apart by what comes: only the start of a command, and a moment after it, makes
// the column wait. Asked by the task of the keyboard after each scan
static bool columnBusy() {
  pump();
  return esp_timer_get_time() - commandUs < QUIET_US;
}

void serialStart(SerialHost const & h, bool zxColumn) {
  host = h;
  ready = xQueueCreate(2, SERIAL_LINE_MAX + 1);
  if (!ready) return;
  uart_ll_rxfifo_rst(&UART0);  // what came before anybody listened
  if (zxColumn) {
    // the keyboard took the pin for itself (zxSetup): the port reads it too, next to it
    gpio_matrix_in(GPIO_NUM_3, U0RXD_IN_IDX, false);
    zxColumnBusy = columnBusy;
  }
  serialKeyHook = poll;
  LOG("serial: commands on, %s", zxColumn ? "next to the keyboard" : "alone on their pin");
}
