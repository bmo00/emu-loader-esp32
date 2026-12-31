// What the handlers of the web server share (web.cpp, webfiles.cpp, webversions.cpp, websettings.cpp and webdiag.cpp).
#pragma once
#include <mutex>
#include <stdlib.h>
#include <string>

#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "cardfile.h"
#include "config.h"
#include "github.h"
#include "web.h"

namespace web {
// The state of the server (web.cpp)
extern Lang language;
extern std::string runningOn;
extern int psramKB;
extern Config * settings;
extern std::mutex activityLock;
extern Activity activity;
extern std::recursive_mutex card;

// The card can stop answering while WiFi sends: it is mounted again. With the card locked
bool remount(const char * why);
void cardCheck();                                                     // before each request
void event(NStr what, std::string const & name, bool images = true);  // images: what the menu shows may have changed
void imagesChanged();
void working(NStr doing, std::string const & name, uint32_t done, uint32_t total);
void restartSoon();  // back to the menu, which does what was asked for

static const int CHUNK = 4096;
// A piece of a transfer, reserved only while a request needs it: the memory is for TLS otherwise
struct Piece {
  char * data;  // whole sectors go straight from and to the card
  // waitForMemory() lets a request in with less than this in one piece: it is waited for a moment
  Piece() {
    for (int i = 0; !(data = (char *)cardBuffer(CHUNK)) && i < 20; ++i) vTaskDelay(pdMS_TO_TICKS(100));
  }
  ~Piece() { free(data); }
  Piece(Piece const &) = delete;
  Piece & operator=(Piece const &) = delete;
};

// The whole body of a request, whose length was checked. Not a std::string: a `new` that fails restarts the board
struct Body {
  char * data = nullptr;
  size_t size = 0;
  Body() {}
  ~Body() { free(data); }
  Body(Body const &) = delete;
  Body & operator=(Body const &) = delete;
  std::string text() const { return std::string(data, size); }
};

// A JSON answer sent in pieces while it is written: a long list is never whole in memory (without PSRAM it did not
// always fit, and a `new` that fails restarts the board)
class Pieces {
public:
  explicit Pieces(httpd_req_t * r) : r(r) {
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  }
  void add(std::string const & s) {
    text += s;
    if (text.size() >= 1024) send();
  }
  // A member of the object of the answer: its key and its value, which is JSON already, or a number (a flag is 0 or
  // 1). The first one opens the object; close() ends it
  void member(const char * key, std::string const & value);
  void member(const char * key, int64_t value);
  esp_err_t close() {
    add("}");
    return end();
  }
  esp_err_t end() {
    send();
    return ok ? httpd_resp_send_chunk(r, nullptr, 0) : ESP_FAIL;
  }

private:
  void send() {
    ok = ok && (text.empty() || httpd_resp_send_chunk(r, text.data(), text.size()) == ESP_OK);
    text.clear();
  }
  httpd_req_t * r;
  std::string text;
  bool ok = true, opened = false;
};

// A request: its parameters and its answers
std::string query(httpd_req_t * r, const char * key);
bool readBody(httpd_req_t * r, Body & body, esp_err_t & e);
esp_err_t json(httpd_req_t * r, std::string const & body, const char * status = "200 OK");
esp_err_t error(httpd_req_t * r, const char * status, const char * code);
esp_err_t noMemory(httpd_req_t * r);
bool waitForMemory();
// How long a request waits for the end of a connection of the search (TlsMemory): each takes about 6 s
static constexpr int TURN_MS = 15000;
bool memoryTurn(TlsMemory const & alone);
// A download that the page asked for keeps the web server for itself, and without PSRAM it needs nearly all the memory:
// takeServer() closes the other connections before it, and turnAway() answers 503 to the ones that come meanwhile. Left
// waiting, each one held 2 KB and one of the 6 buffers the WiFi receives with, and the download was cut
void takeServer(httpd_req_t * r);
void turnAway();
esp_err_t sendPieces(httpd_req_t * r, CardFile & f, char * buffer, uint32_t at = 0, uint32_t end = ~0u);
void partOf(httpd_req_t * r, uint32_t size, uint32_t & from, uint32_t & end);

// Files received (webfiles.cpp)
static constexpr int PARTIAL_WAIT_MS = 20000;  // without another piece: the page was closed
void dropPartials(int waitMs = PARTIAL_WAIT_MS);
uint32_t fileSize(httpd_req_t * r);
esp_err_t receive(httpd_req_t * r, std::string const & part, std::string const & name, NStr doing = N_RECEIVING);
bool cardCrc(char * buffer, std::string const & path, uint32_t from, uint32_t end, uint32_t & crc);
std::string baseName(std::string const & p);
bool exists(std::string const & p);

// The handlers, by their file
// web.cpp
esp_err_t page(httpd_req_t * r);
esp_err_t info(httpd_req_t * r);
// webfiles.cpp
esp_err_t list(httpd_req_t * r);
esp_err_t upload(httpd_req_t * r);
esp_err_t erase(httpd_req_t * r);
esp_err_t hide(httpd_req_t * r);
esp_err_t move(httpd_req_t * r);
esp_err_t download(httpd_req_t * r);
esp_err_t sdFiles(httpd_req_t * r);
// webversions.cpp
esp_err_t updateApp(httpd_req_t * r);
esp_err_t versionsScan(httpd_req_t * r);
esp_err_t versionsGet(httpd_req_t * r);
esp_err_t bootRequest(httpd_req_t * r);
esp_err_t slotsApi(httpd_req_t * r);
esp_err_t database(httpd_req_t * r);
esp_err_t knownImages(httpd_req_t * r);
// websettings.cpp
esp_err_t nvsApi(httpd_req_t * r);
esp_err_t nvsEditApi(httpd_req_t * r);
esp_err_t presetsApi(httpd_req_t * r);
esp_err_t logo(httpd_req_t * r);
esp_err_t roms(httpd_req_t * r);
esp_err_t settingsApi(httpd_req_t * r);
// webdiag.cpp
esp_err_t clearLog(httpd_req_t * r);
esp_err_t sendLog(httpd_req_t * r);
esp_err_t lastFault(httpd_req_t * r);
esp_err_t shots(httpd_req_t * r);
esp_err_t statsApi(httpd_req_t * r);
}  // namespace web
