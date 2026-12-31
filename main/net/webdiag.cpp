// What the web page shows for a diagnosis: the log, the last fault, the screenshots and the state of the board.
#include <algorithm>
#include <dirent.h>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_http_server.h"

#include "cardfile.h"
#include "faultlog.h"
#include "files.h"
#include "github.h"
#include "logger.h"
#include "stats.h"
#include "webparts.h"

using namespace web;

// POST: the log files are deleted (a new one starts with the next message)
esp_err_t web::clearLog(httpd_req_t * r) {
  {
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    remove(SD_ROOT "/loader.old.log");
    remove(SD_ROOT "/loader.log");
  }
  LOG("web: log cleared");
  return json(r, "{}");
}

esp_err_t web::sendLog(httpd_req_t * r) {
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  for (const char * name : { SD_ROOT "/loader.old.log", SD_ROOT "/loader.log" }) {
    CardFile f(name);
    if (f.isOpen() && sendPieces(r, f, buffer) != ESP_OK) return ESP_FAIL;
  }
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The last fault of the loader (faultlog.h): GET says it, or null; POST op=clear deletes it
esp_err_t web::lastFault(httpd_req_t * r) {
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_POST && query(r, "op") == "clear") {
    remove(FAULT_FILE);
    LOG("web: the last fault deleted");
  }
  FaultInfo f;
  if (!faultLoad(f)) return json(r, "{\"fault\":null}");
  Pieces p(r);
  p.add("{\"fault\":");
  p.member("version", jsonString(f.version));
  p.member("elf", jsonString(f.elf));
  p.member("where", jsonString(f.where));
  p.member("reason", f.reason);
  p.member("trace", jsonString(f.trace));
  p.member("count", f.count);
  p.add("}");
  return p.close();
}

// Screenshots (Print Screen): the list, one of them, or deleting one
#define SHOTS LOADER_DIR "/screenshots"
static bool shotName(std::string const & n) {
  return !n.empty() && n.size() < 40 && n[0] != '.' && n.find('/') == std::string::npos &&
         n.find('\\') == std::string::npos;
}

esp_err_t web::shots(httpd_req_t * r) {
  std::string name = query(r, "name");
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (name.empty()) {
    std::vector<std::string> names;
    if (DIR * d = opendir(SHOTS)) {
      while (dirent * e = readdir(d))
        if (e->d_name[0] != '.') names.push_back(e->d_name);
      closedir(d);
    }
    std::sort(names.begin(), names.end());
    Pieces s(r);
    s.add("[");
    for (size_t i = 0; i < names.size(); ++i) {
      struct stat st = {};
      if (stat((std::string(SHOTS "/") + names[i]).c_str(), &st) != 0) st = {};  // deleted since it was listed
      s.add(std::string(i ? "," : "") + "{\"name\":" + jsonString(names[i]) + ",\"size\":" + decimal(st.st_size) +
            ",\"time\":" + decimal(st.st_mtime) + "}");
    }
    s.add("]");
    return s.end();
  }
  if (!shotName(name)) return error(r, "400 Bad Request", "path");
  std::string path = std::string(SHOTS "/") + name;
  if (r->method == HTTP_POST) {
    if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
    return json(r, "{}");
  }
  Piece piece;
  if (!piece.data) return noMemory(r);
  CardFile f(path);
  if (!f.isOpen()) return error(r, "404 Not Found", "missing");
  httpd_resp_set_type(r, "image/bmp");
  if (sendPieces(r, f, piece.data) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The figures of the diagnosis panel (stats.h): memory, load of the cores, stacks. POST, for the tests: to the log
// too, or leaving the WiFi mode
esp_err_t web::statsApi(httpd_req_t * r) {
  if (r->method == HTTP_GET) return json(r, sysStatsJson(sysStats()));
  if (query(r, "log") == "1") logMemory("asked from the page");  // with the stack left of every task
  if (query(r, "again") == "1") {
    std::lock_guard<std::mutex> g(activityLock);
    activity.again = true;
  }
  if (query(r, "leave") == "1") {
    std::lock_guard<std::mutex> g(activityLock);
    activity.leave = true;
  }
  return json(r, sysStatsJson(sysStats()));
}
