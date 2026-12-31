// The settings on the web page: loader.ini, those of the emulators, the logos and the custom ROMs.
#include <algorithm>
#include <dirent.h>
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_http_server.h"
#include "esp_partition.h"
#include "nvsedit.h"
#include "nvsread.h"

#include "bigstack.h"
#include "binfile.h"
#include "board.h"
#include "catalog.h"
#include "config.h"
#include "customrom.h"
#include "emulators.h"
#include "files.h"
#include "ftpserver.h"
#include "github.h"
#include "input.h"
#include "logger.h"
#include "logos.h"
#include "presets.h"
#include "room.h"
#include "screen.h"
#include "slotstate.h"
#include "store.h"
#include "swap.h"
#include "updates.h"
#include "video.h"
#include "webparts.h"

using namespace web;

// loader.ini written, renamed or deleted from the explorer or by FTP: the menu reads it again, and what is saved
// before does not undo it
void webCardChanged(std::string const & path) {
  if (strcasecmp(path.c_str(), SD_ROOT "/loader.ini") != 0) return;
  iniReplaced();
  std::lock_guard<std::mutex> g(activityLock);
  ++activity.settings;
}

// The settings of the emulators (nvsread.h). Without `from`: where they can be read, as
// [{"id":"flash","loaded":<id>}, {"id":<id>,"prev":<a previous copy too>}...]: the NVS partition in the
// flash (the settings of the version loaded) and the copy saved for each version. With
// from=flash|<id> (and prev=1 for the previous copy of a version): {"settings":[{"s","k","t","v"}...]}.
static std::vector<std::pair<std::string, bool>> savedSettings(bool & noRoom) {
  std::vector<std::pair<std::string, bool>> found;  // version id, has a previous copy
  noRoom = false;
  DIR * emulators = opendir(SETTINGS_DIR);
  if (!emulators) return found;
  while (dirent * e = readdir(emulators)) {
    if (e->d_name[0] == '.' || e->d_type != DT_DIR) continue;
    std::string folder = std::string(SETTINGS_DIR "/") + e->d_name;
    DIR * versions = opendir(folder.c_str());
    if (!versions) continue;
    while (dirent * v = noRoom ? nullptr : readdir(versions)) {
      struct stat st;
      std::string copy = folder + "/" + v->d_name + "/nvs.bin";
      if (v->d_name[0] == '.' || v->d_type != DT_DIR || stat(copy.c_str(), &st) != 0) continue;
      std::pair<std::string, bool> one(std::string(e->d_name) + "/" + v->d_name,
                                       stat((copy + ".prev").c_str(), &st) == 0);
      size_t text = one.first.size();
      noRoom = !addWithRoom(found, std::move(one), ROOM_SERVERS, text);
    }
    closedir(versions);
  }
  closedir(emulators);
  std::sort(found.begin(), found.end());
  return found;
}

esp_err_t web::nvsApi(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string from = query(r, "from");
  bool noRoom;
  std::vector<std::pair<std::string, bool>> saved = savedSettings(noRoom);
  if (noRoom) return noMemory(r);
  if (from.empty()) {
    Pieces s(r);
    s.add("[{\"id\":\"flash\",\"loaded\":" + jsonString(loadedId()) +
          ",\"undo\":" + (nvsUndoAvailable() ? "true" : "false") + "}");
    for (auto const & v : saved)
      s.add(",{\"id\":" + jsonString(v.first) + ",\"prev\":" + (v.second ? "true" : "false") + "}");
    s.add("]");
    return s.end();
  }
  // the whole partition, for a backup: the settings of the version loaded are only there
  if (from == "flash" && query(r, "raw") == "1") {
    const esp_partition_t * p =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    Piece piece;
    if (!p) return error(r, "404 Not Found", "missing");
    if (!piece.data) return noMemory(r);
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    for (uint32_t at = 0; at < p->size; at += CHUNK) {
      uint32_t n = std::min<uint32_t>(CHUNK, p->size - at);
      if (esp_partition_read(p, at, piece.data, n) != ESP_OK || httpd_resp_send_chunk(r, piece.data, n) != ESP_OK)
        return ESP_FAIL;
    }
    return httpd_resp_send_chunk(r, nullptr, 0);
  }
  std::vector<NvsSetting> settings;
  bool read = false;
  if (from == "flash") {
    const esp_partition_t * p =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    if (!p) return error(r, "404 Not Found", "missing");
    read = nvsSettings([p](uint32_t o, uint8_t * d, uint32_t n) { return esp_partition_read(p, o, d, n) == ESP_OK; },
                       p->size, settings, &noRoom);
  } else {
    // only the copies listed above: the id never becomes a path by itself
    auto known = std::find_if(saved.begin(), saved.end(),
                              [&](std::pair<std::string, bool> const & v) { return v.first == from; });
    if (known == saved.end()) return error(r, "404 Not Found", "missing");
    std::string path =
        std::string(SETTINGS_DIR "/") + known->first + "/nvs.bin" + (query(r, "prev") == "1" ? ".prev" : "");
    FILE * f = fopen(path.c_str(), "rb");
    struct stat st;
    if (!f || stat(path.c_str(), &st) != 0) {
      if (f) fclose(f);
      return error(r, "404 Not Found", "missing");
    }
    read = nvsSettings(
        [f](uint32_t o, uint8_t * d, uint32_t n) { return fseek(f, o, SEEK_SET) == 0 && fread(d, 1, n, f) == n; },
        st.st_size, settings, &noRoom);
    fclose(f);
  }
  if (!read) return noRoom ? noMemory(r) : error(r, "500 Internal Server Error", "read");
  // a saved copy with the changes still pending from the editor, marked
  std::vector<bool> pending(settings.size(), false);
  if (from != "flash" && query(r, "prev") != "1") {
    std::vector<NvsEdit> edits = nvsEditsRead(nvsEditsPath(from), &noRoom);
    if (noRoom || !roomFor(edits.size() * sizeof(NvsSetting), ROOM_SERVERS)) return noMemory(r);
    nvsEditsOverlay(settings, edits, pending);
  }
  // a piece at a time: the whole answer in one text did not always fit without PSRAM
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  bool ok = true;
  auto send = [&](std::string const & s) { ok = ok && httpd_resp_send_chunk(r, s.data(), s.size()) == ESP_OK; };
  send("{\"undo\":" + std::string(from == "flash" && nvsUndoAvailable() ? "true" : "false") + ",\"settings\":[");
  for (size_t i = 0; i < settings.size() && ok; ++i) {
    NvsSetting const & n = settings[i];
    send(std::string(i ? "," : "") + "{\"s\":" + jsonString(n.space) + ",\"k\":" + jsonString(n.key) + ",\"t\":\"" +
         n.type + "\",\"v\":" + jsonString(n.value) + (pending[i] ? ",\"p\":1" : "") + "}");
  }
  send("]}");
  if (!ok) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// A backup restored (the page makes and reads the zip). Nothing is changed until everything has arrived:
//   op=begin            forgets what a restore that was cut left
//   op=put&from=<id>    the body is the nvs.bin of a version, or loader.ini with from=ini: kept apart
//   op=apply            the body names what was sent, a line each: all of it is there, or nothing is done (check=1
//                       only looks). The copy there was of each version stays as its previous one, and the settings
//                       of the version loaded go to the flash too
#define INI_PATH SD_ROOT "/loader.ini"
static const char * const RESTORED = ".new";
static const uint32_t INI_MAX = 65536;

// What comes for a version: "ini", or <emulator>/<version> with nothing that leaves its folder
static std::string restorePath(std::string const & id) {
  if (id == "ini") return std::string(INI_PATH) + RESTORED;
  size_t bar = id.find('/');
  if (bar == std::string::npos || bar == 0 || bar + 1 >= id.size() || id.find('/', bar + 1) != std::string::npos ||
      id.size() > 200 || id[0] == '.' || id[bar + 1] == '.' || id.find('\\') != std::string::npos || !iniTextOk(id))
    return "";
  return std::string(SETTINGS_DIR "/") + id + "/nvs.bin" + RESTORED;
}

static void restoreForget() {
  remove((std::string(INI_PATH) + RESTORED).c_str());
  DIR * emulators = opendir(SETTINGS_DIR);
  if (!emulators) return;
  while (dirent * e = readdir(emulators)) {
    if (e->d_name[0] == '.' || e->d_type != DT_DIR) continue;
    std::string folder = std::string(SETTINGS_DIR "/") + e->d_name;
    DIR * versions = opendir(folder.c_str());
    if (!versions) continue;
    while (dirent * v = readdir(versions))
      if (v->d_name[0] != '.' && v->d_type == DT_DIR) {
        std::string dir = folder + "/" + v->d_name;
        remove((dir + "/nvs.bin" + RESTORED).c_str());
        rmdir(dir.c_str());  // only if a restore made it and left it empty
      }
    closedir(versions);
  }
  closedir(emulators);
}

static esp_err_t restoreApi(httpd_req_t * r, std::string const & op) {
  const uint32_t nvsSize =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs")->size;
  if (op == "begin") {
    restoreForget();
    return json(r, "{}");
  }
  if (op == "put") {
    std::string id = query(r, "from"), path = restorePath(id);
    uint32_t size = fileSize(r);
    if (path.empty()) return error(r, "400 Bad Request", "path");
    if (id == "ini" ? size == 0 || size > INI_MAX : size != nvsSize)
      return error(r, "422 Unprocessable Entity", "restore");
    if (id != "ini") {
      mkdir(SETTINGS_DIR, 0777);
      mkdir((std::string(SETTINGS_DIR "/") + id.substr(0, id.find('/'))).c_str(), 0777);
      mkdir((std::string(SETTINGS_DIR "/") + id).c_str(), 0777);
    }
    esp_err_t e = receive(r, path, id == "ini" ? "loader.ini" : id);
    if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
    working(N_COUNT, "", 0, 0);
    return json(r, "{}");
  }
  // op=apply: everything named has to be there, whole, before anything is touched
  if (r->content_len == 0 || r->content_len > 16384) return error(r, "400 Bad Request", "restore");
  Body body;
  esp_err_t e;
  if (!readBody(r, body, e)) return e;
  std::vector<std::string> ids;
  for (size_t at = 0; at < body.size;) {
    const char * end = (const char *)memchr(body.data + at, '\n', body.size - at);
    size_t n = end ? end - (body.data + at) : body.size - at;
    if (n) ids.emplace_back(body.data + at, n);
    at += n + 1;
  }
  for (auto const & id : ids) {
    struct stat st;
    std::string path = restorePath(id);
    if (path.empty() || stat(path.c_str(), &st) != 0 ||
        (id == "ini" ? st.st_size == 0 : (uint32_t)st.st_size != nvsSize))
      return error(r, "409 Conflict", "restore");
  }
  if (query(r, "check") == "1") return json(r, "{}");
  std::string loaded = loadedId();
  bool ok = true;
  for (auto const & id : ids) {
    if (id == "ini") continue;
    std::string part = restorePath(id), path = part.substr(0, part.size() - strlen(RESTORED));
    {
      CardFile f(part.c_str());
      Reader source = [&f](uint32_t o, uint8_t * d, uint32_t n) { return f.read(o, d, n); };
      SaveResult saved = f.isOpen() ? storeSave(path, nvsSize, source, true, [](int) {}) : SAVE_SOURCE_ERROR;
      ok = saved == SAVE_OK || saved == SAVE_UNCHANGED;
    }
    if (ok && id == loaded) ok = nvsReplace(path);
    if (!ok) {
      LOG("web: restore stopped at %s", id.c_str());
      return error(r, "500 Internal Server Error", "write");
    }
    remove(part.c_str());
  }
  // loader.ini last: with it the menu reads everything again
  if (std::find(ids.begin(), ids.end(), "ini") != ids.end()) {
    if (!replaceFile(std::string(INI_PATH) + RESTORED, INI_PATH)) return error(r, "500 Internal Server Error", "write");
    webCardChanged(INI_PATH);
  }
  LOG("web: backup restored, %u files", (unsigned)ids.size());
  imagesChanged();
  return json(r, "{}");
}

// NVS editor. op=save writes the changes in the body (nvsedit.h, one per line): from=flash into the
// settings of the emulator loaded, now (op=undo puts back the partition as it was before the last
// save); from=<a saved copy> as pending until that version is loaded (op=forget drops one, s and k,
// or all of them)
esp_err_t web::nvsEditApi(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string from = query(r, "from"), op = query(r, "op");
  if (op == "begin" || op == "put" || op == "apply") return restoreApi(r, op);
  bool flash = from == "flash";
  if (!flash) {
    bool noRoom;
    std::vector<std::pair<std::string, bool>> saved = savedSettings(noRoom);
    if (noRoom) return noMemory(r);
    if (std::none_of(saved.begin(), saved.end(),
                     [&](std::pair<std::string, bool> const & v) { return v.first == from; }))
      return error(r, "404 Not Found", "missing");
  }
  if (op == "undo" && flash) return nvsUndo() ? json(r, "{}") : error(r, "409 Conflict", "nvsundo");
  if (op == "forget" && !flash)
    return nvsEditsForget(nvsEditsPath(from), query(r, "s"), query(r, "k"))
               ? json(r, "{}")
               : error(r, "500 Internal Server Error", "write");
  if (op != "save") return error(r, "400 Bad Request", "op");
  if (r->content_len == 0 || r->content_len > 16384) return error(r, "400 Bad Request", "nvsline");
  std::vector<NvsEdit> edits;
  {
    Body body;
    esp_err_t e;
    if (!readBody(r, body, e)) return e;
    std::string bad;
    if (!nvsEditsParse(body.data, body.size, edits, bad))
      return bad == "memory" ? noMemory(r) : error(r, "400 Bad Request", ("nvs" + bad).c_str());
  }
  bool ok = flash ? nvsWriteEdits(edits) == ESP_OK : nvsEditsAdd(nvsEditsPath(from), edits);
  return ok ? json(r, "{}") : error(r, "500 Internal Server Error", "write");
}

// Whether a file has what a request brought: read again from the card, a piece at a time
static bool sameContent(std::string const & path, Body const & body) {
  FILE * f = fopen(path.c_str(), "rb");
  char piece[256];
  size_t n, at = 0;
  bool same = f != nullptr;
  while (same && (n = fread(piece, 1, sizeof(piece), f)) > 0) {
    same = n <= body.size - at && memcmp(piece, body.data + at, n) == 0;
    at += n;
  }
  if (f) fclose(f);
  return same && at == body.size;
}

// The logo of an emulator (logos.h). GET: the one on the card, or the one built in (header X-Logo:
// card or built-in). POST: the body is a new one for the card; with op=delete, the one on the card is
// deleted and the one built in, if any, is used again. The menu shows it the next time it starts.
esp_err_t web::logo(httpd_req_t * r) {
  std::string key = query(r, "emu"), path = logoPath(key);
  struct stat st;
  if (path.empty() || (!findEmulator(key) && stat((std::string(FIRMWARES_DIR "/") + key).c_str(), &st) != 0))
    return error(r, "400 Bad Request", "path");
  std::unique_ptr<TlsMemory> alone;  // the ones of a page are asked for all together, and are read without waiting
  if (r->method != HTTP_GET) {
    alone.reset(new TlsMemory(TURN_MS));
    if (!memoryTurn(*alone)) return noMemory(r);
  }
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_GET) {
    bool noRoom;
    std::string data = readLogo(key, &noRoom);
    if (noRoom) return noMemory(r);
    const char * source = "card";
    Image img;
    if (data.empty()) {
      img = loadImage(key);
      if (!img.data) return error(r, "404 Not Found", "missing");
      source = "built-in";
    } else {
      img.data = (const uint8_t *)data.data();
      img.size = data.size();
    }
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Logo", source);
    return httpd_resp_send(r, (const char *)img.data, img.size);
  }
  if (query(r, "op") == "delete") {
    if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
    LOG("web: logo of %s deleted", key.c_str());
    imagesChanged();
    return json(r, "{}");
  }
  if (r->content_len < 10 || r->content_len > LOGO_MAX_SIZE) return error(r, "400 Bad Request", "logo");
  Body data;
  esp_err_t e;
  if (!readBody(r, data, e)) return e;
  int w, h;
  if (!checkLogo((const uint8_t *)data.data, data.size, w, h)) return error(r, "400 Bad Request", "logo");
  mkdir(LOGOS_DIR, 0777);
  std::string tmp = path + ".tmp";
  FILE * f = fopen(tmp.c_str(), "wb");
  bool ok = f && fwrite(data.data, 1, data.size, f) == data.size;
  if (f) ok = fclose(f) == 0 && ok;
  if (!ok || !replaceFile(tmp, path) || !sameContent(path, data)) {
    remove(tmp.c_str());
    return error(r, "500 Internal Server Error", "write");
  }
  LOG("web: logo of %s saved, %dx%d", key.c_str(), w, h);
  imagesChanged();
  return json(r, "{}");
}

// The custom ROMs of ESPectrum (customrom.h). GET: what each place has. POST, with slot=: op=upload, the
// body is the ROM and path= its name; op=choose, path= is a file of the card; op=delete. ESPectrum gets
// them the next time it starts from the menu.
esp_err_t web::roms(httpd_req_t * r) {
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_GET) {
    std::string s = "[";
    for (int i = 0; i < ROM_SLOTS; ++i) {
      CustomRom rom = romChosen((RomSlot)i);
      s += std::string(i ? "," : "") + "{\"slot\":\"" + ROM_SLOT[i].key + "\",\"title\":\"" + ROM_SLOT[i].title +
           "\",\"max\":" + decimal(ROM_SLOT[i].size) + ",\"whole\":" + (ROM_SLOT[i].whole ? "true" : "false") +
           ",\"name\":" + jsonString(rom.name) + ",\"size\":" + decimal(rom.size) +
           ",\"joined\":" + (rom.joined ? "true" : "false") + "}";
    }
    return json(r, s + "]");
  }
  int at = romSlotByKey(query(r, "slot"));
  if (at < 0) return error(r, "400 Bad Request", "path");
  RomSlot slot = (RomSlot)at;
  std::string op = query(r, "op"), rel = query(r, "path"), name = baseName(rel);
  if (op == "delete") {
    if (!romRemove(slot)) return error(r, "500 Internal Server Error", "write");
    LOG("web: custom ROM %s removed", ROM_SLOT[at].title);
    return json(r, "{}");
  }
  auto failed = [r](RomResult result) {
    if (result == ROM_NO_BASIC) return error(r, "422 Unprocessable Entity", "rombasic");
    return error(r, "500 Internal Server Error", "write");
  };
  RomResult result;
  std::string path = sdPath(rel, false);
  if (path.empty() || rel.empty() || name[0] == '.' || (op != "upload" && op != "choose"))
    return error(r, "400 Bad Request", "path");
  if (op == "upload") {
    if (!romSizeFits(slot, fileSize(r))) return error(r, "422 Unprocessable Entity", "romsize");
    esp_err_t e = receive(r, romIncoming(slot), name);
    if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
    working(N_COUNT, "", 0, 0);
    result = romPlace(slot, name);
    if (result != ROM_OK) return failed(result);
    event(N_RECEIVED, name, false);
  } else {
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || S_ISDIR(st.st_mode)) return error(r, "404 Not Found", "missing");
    if (!romSizeFits(slot, st.st_size)) return error(r, "422 Unprocessable Entity", "romsize");
    result = romChoose(slot, path);
    if (result != ROM_OK) return failed(result);
  }
  LOG("web: custom ROM %s: %s", ROM_SLOT[at].title, rel.c_str());
  return json(r, "{}");
}

// The GPIOs the audio input can have here: the one of the board, or those to choose from
static std::string audioPins(Config const & c) {
  std::string s;
  int fixed = audioInputPin(hostBoard.board);
  if (fixed) return decimal(fixed);
  for (int pin : AUDIO_PINS)
    if (pin < 26 || pin > 27 || pin == c.audioIn || !inputPort1Used()) s += (s.empty() ? "" : ",") + decimal(pin);
  return s;
}

// The settings of loader.ini that make sense from the page (not the network: it is in use)
// Not inside settingsApi(): its pieces took 1.5 KB of the stack of the server while loader.ini was saved
static __attribute__((noinline)) esp_err_t settingsJson(httpd_req_t * r, Config const & c) {
  std::string numbers, folders, modes, own;
  for (int i = 0; i < GAME_FOLDERS; ++i) folders += (i ? "," : "") + jsonString(c.folderOf(i));
  // the video modes, [key, name], and the one of its own of each emulator that can have it, {emulator: key}
  for (int i = 0; i < VIDEO_COUNT; ++i)
    if (i != V_CRT384_2E)
      modes += std::string(modes.empty() ? "" : ",") + "[\"" + VIDEO_INFO[i].key + "\",\"" + VIDEO_INFO[i].name + "\"]";
  for (int i = 0; i < VIDEO_EMULATORS; ++i) {
    int mode = c.emulatorVideo[i] == V_CRT384_2E ? (int)V_CRT384 : c.emulatorVideo[i];
    own +=
        std::string(i ? "," : "") + "\"" + VIDEO_EMULATOR[i] + "\":\"" + (mode >= 0 ? VIDEO_INFO[mode].key : "") + "\"";
  }
  for (auto const & n : c.numberBoot) numbers += (numbers.empty() ? "" : ",") + jsonString(n);
  std::string numberPresets;
  for (auto const & n : c.numberPreset) numberPresets += (numberPresets.empty() ? "" : ",") + jsonString(n);
  int fixed = audioInputPin(hostBoard.board);
  Pieces p(r);
  p.member("language", jsonString(LANG_CODE[c.lang]));
  p.member("theme", jsonString(THEME_KEYS[c.theme]));
  p.member("menu", jsonString(MENU_KEYS[c.menu]));
  p.member("autoboot", c.autoboot);
  p.member("screensaver", c.screensaver);
  p.member("verify", c.verify);
  p.member("video_sync", c.videoSync);
  p.member("joystick_sync", c.joystickSync);
  p.member("reset_button_off", c.resetButtonOff);
  p.member("easter_eggs", c.easterEggs);
  p.member("board_sync", c.boardSync);
  p.member("start_msg_off", c.startMsgOff);
  p.member("audio_in", fixed ? fixed : c.audioIn);
  p.member("audio_on", c.audioOn);
  p.member("audio_pins", "[" + audioPins(c) + "]");
  p.member("loader_offer", c.loaderOffer);
  p.member("crt", videoIsCrt());
  p.member("csync", c.compositeSync && videoIsCrt());
  p.member("wifi_start", c.wifiStart);
  p.member("wifi_menu", bigStacksInPsram());
  p.member("bluetooth", c.bluetooth);
  p.member("bluetooth_share", c.bluetoothShare);
  p.member("log", c.log);
  p.member("prereleases", c.updatePrereleases);
  p.member("update_check", c.updateCheck);
  p.member("db_update", c.dbUpdate);
  p.member("scan_seconds", c.scanSeconds);
  p.member("ftp", c.ftp);
  p.member("serial_control", c.serialControl);
  p.member("ftp_user", jsonString(c.ftpUser));
  p.member("ftp_password", !c.ftpPassword.empty());
  p.member("keys", "[" + numbers + "]");
  p.member("key_presets", "[" + numberPresets + "]");
  p.member("folders", "[" + folders + "]");
  p.member("video_modes", "[" + modes + "]");
  p.member("video_own", "{" + own + "}");
  return p.close();
}

// A text that can be kept in loader.ini: a parameter that is there, even empty
static bool presetOrNone(std::string const & name) { return name.empty() || presetNameOk(name); }

static bool given(httpd_req_t * r, const char * key, std::string & value, bool (*ok)(std::string const &) = ftpTextOk) {
  size_t n = httpd_req_get_url_query_len(r);
  std::string q(n + 1, 0);
  char one[4];
  if (!n || httpd_req_get_url_query_str(r, &q[0], n + 1) != ESP_OK) return false;
  esp_err_t e = httpd_query_key_value(q.c_str(), key, one, sizeof(one));
  if (e != ESP_OK && e != ESP_ERR_HTTPD_RESULT_TRUNC) return false;
  value = query(r, key);
  return ok(value);
}

esp_err_t web::settingsApi(httpd_req_t * r) {
  if (!settings) return error(r, "500 Internal Server Error", "memory");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_POST) {
    Config & c = *settings;
    auto number = [&](const char * key, int & to, int low, int high) {
      std::string v = query(r, key);
      if (!v.empty()) to = std::max(low, std::min(high, atoi(v.c_str())));
    };
    auto flag = [&](const char * key, bool & to) {
      std::string v = query(r, key);
      if (!v.empty()) to = v == "1";
    };
    std::string lang = query(r, "language");
    for (int l = 0; l < LANG_COUNT; ++l)
      if (lang == LANG_CODE[l]) {
        c.lang = (Lang)l;
        language = (Lang)l;
      }
    int t = themeIndex(query(r, "theme"));
    if (t >= 0) c.theme = t;
    int m = menuIndex(query(r, "menu"));
    if (m >= 0) c.menu = m;
    number("autoboot", c.autoboot, 0, 30);
    number("screensaver", c.screensaver, 0, 60);
    number("scan_seconds", c.scanSeconds, 2, 10);
    flag("verify", c.verify);
    flag("video_sync", c.videoSync);
    flag("joystick_sync", c.joystickSync);
    flag("reset_button_off", c.resetButtonOff);
    flag("easter_eggs", c.easterEggs);
    flag("board_sync", c.boardSync);
    flag("start_msg_off", c.startMsgOff);
    if (!c.boardSync) c.startMsgOff = false;  // only with the board told (config.h)
    std::string pin = query(r, "audio_in");
    for (int p : AUDIO_PINS)
      if (!pin.empty() && atoi(pin.c_str()) == p) c.audioIn = p;
    flag("audio_on", c.audioOn);
    flag("loader_offer", c.loaderOffer);
    flag("update_check", c.updateCheck);
    flag("db_update", c.dbUpdate);
    if (videoIsCrt()) flag("csync", c.compositeSync);  // the other modes do not have it: what loader.ini has is kept
    if (bigStacksInPsram()) flag("wifi_start", c.wifiStart);  // the other boards cannot
    flag("bluetooth", c.bluetooth);
    flag("bluetooth_share", c.bluetoothShare);
    flag("log", c.log);
    flag("prereleases", c.updatePrereleases);
    flag("ftp", c.ftp);
    flag("serial_control", c.serialControl);
    // these two can be left empty: the parameter counts when it is there
    std::string user, password;
    if (given(r, "ftp_user", user)) c.ftpUser = user;
    if (given(r, "ftp_password", password)) {
      c.ftpPassword = password;
      c.keepFtpPassword();
    }
    for (int i = 0; i < NUMBER_KEYS; ++i) {
      std::string id;
      if (given(r, ("key_" + decimal(i + 1)).c_str(), id, iniTextOk)) c.numberBoot[i] = id;
      // its preset, by its name; empty: none
      if (given(r, ("preset_" + decimal(i + 1)).c_str(), id, presetOrNone)) c.numberPreset[i] = id;
    }
    for (int i = 0; i < VIDEO_EMULATORS; ++i) {
      // the mode of its own of an emulator, by its key; empty: as the menu. Another text changes nothing
      std::string mode;
      if (!given(r, VIDEO_KEY[i], mode)) continue;
      int found = -1;
      for (int m = 0; m < VIDEO_COUNT; ++m)
        if (mode == VIDEO_INFO[m].key) found = m;
      if (found >= 0 || mode.empty()) c.emulatorVideo[i] = found;
    }
    for (int i = 0; i < GAME_FOLDERS; ++i) {
      std::string folder;
      // the one it has without a line is not written: a later version may change it
      if (given(r, FOLDER_KEY[i], folder, folderTextOk)) c.gameFolder[i] = folder == GAME_FOLDER[i] ? "" : folder;
    }
    if (!c.save()) return error(r, "500 Internal Server Error", "write");
    ftpConfigure(FtpSettings(c.ftp, c.ftpUser, c.ftpPassword));
    logToCard(c.log);
    LOG("web: settings saved");
    std::lock_guard<std::mutex> a(activityLock);
    ++activity.settings;
  }
  return settingsJson(r, *settings);
}

// The presets of an emulator (presets.h), which the page makes and changes: it reads the whole file, and sends it whole.
//   GET  ?emu=<emulator>[&v=<version>]  {"text":<the file>,"max":<bytes it may take>,"space":<the namespace of the
//                                       settings of that version, "" if not known>}
//   POST ?emu=<emulator>                the body is the file as it has to be; without one, there are none left.
//                                       422 if something in it is not a preset: nothing is written then
esp_err_t web::presetsApi(httpd_req_t * r) {
  std::string emulator = query(r, "emu"), path = presetsPath(emulator);
  if (path.empty()) return error(r, "400 Bad Request", "emu");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (r->method == HTTP_GET) {
    std::string text;
    if (FILE * f = fopen(path.c_str(), "rb")) {
      text.resize(PRESETS_MAX);
      text.resize(fread(&text[0], 1, text.size(), f));
      fclose(f);
    }
    const char * space = emulatorNamespace(emulator.c_str(), query(r, "v"));
    Pieces p(r);
    p.member("text", jsonString(text));
    p.member("max", (int64_t)PRESETS_MAX);
    p.member("space", jsonString(space ? space : ""));
    return p.close();
  }
  if (r->content_len > PRESETS_MAX) return error(r, "413 Payload Too Large", "preset");
  if (r->content_len == 0) {
    remove(path.c_str());
    LOG("web: no presets left for %s", emulator.c_str());
    return json(r, "{}");
  }
  Body body;
  esp_err_t e;
  if (!readBody(r, body, e)) return e;
  std::vector<Preset> list;
  if (!presetsParse(body.data, body.size, list) || list.empty()) return error(r, "422 Unprocessable Entity", "preset");
  mkdir(LOADER_DIR, 0777);
  mkdir(PRESETS_DIR, 0777);
  std::string part = path + ".new";
  FILE * f = fopen(part.c_str(), "wb");
  bool ok = f && fwrite(body.data, 1, body.size, f) == body.size;
  if (f) ok = fclose(f) == 0 && ok;
  if (!ok || !replaceFile(part, path)) {
    remove(part.c_str());
    return error(r, "500 Internal Server Error", "write");
  }
  LOG("web: %d presets for %s", (int)list.size(), emulator.c_str());
  return json(r, "{}");
}
