// The files of the card on the web page: the images of the emulators, and the explorer of the whole card.
#include <algorithm>
#include <errno.h>
#include <memory>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <utime.h>
#undef INADDR_NONE  // Arduino has a constant with this name

#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_timer.h"

#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "config.h"
#include "emulators.h"
#include "files.h"
#include "fingerprint.h"
#include "github.h"
#include "hidden.h"
#include "logger.h"
#include "sdcard.h"
#include "store.h"
#include "swap.h"
#include "text.h"
#include "updates.h"
#include "webparts.h"
#include "zipedit.h"

using namespace web;

// Files that come in pieces, each in its own request (at= and total=), so that the card and the web server are free
// between them. With the card locked.
struct Partial {
  std::string part;                 // the file written
  uint32_t at, total, crc, stored;  // the CRC32 of what came, and of what the card gives back
  int64_t lastMs;
};
static std::vector<Partial> partials;

static void forgetPartial(std::string const & part) {
  for (size_t i = partials.size(); i-- > 0;)
    if (partials[i].part == part) partials.erase(partials.begin() + i);
}

void web::dropPartials(int waitMs) {
  int64_t now = esp_timer_get_time() / 1000;
  for (size_t i = partials.size(); i-- > 0;) {
    if (now - partials[i].lastMs < waitMs) continue;
    std::string part = partials[i].part;
    LOG("web: %s not finished, %u of %u bytes", part.c_str(), (unsigned)partials[i].at, (unsigned)partials[i].total);
    partials.erase(partials.begin() + i);
    remove(part.c_str());
    if (part.compare(0, sizeof(FIRMWARES_DIR), FIRMWARES_DIR "/") == 0) removeEmptyParents(part);
    std::string name = baseName(part);
    event(N_REJECTED, name.substr(0, name.rfind(UPLOAD_SUFFIX)));
    working(N_COUNT, "", 0, 0);
  }
}

// Size of the file a request brings, whole or a piece of it
uint32_t web::fileSize(httpd_req_t * r) {
  std::string total = query(r, "total");
  return total.empty() ? r->content_len : strtoul(total.c_str(), nullptr, 10);
}

// Whether a version runs on this board, as the menu says it (Problem, catalog.h); -1 while its image has not been
// looked at (the menu does): it is not opened here
static int fitHere(Version const & v) {
  if (v.compat < 0) return -1;
  Problem p = problem(v);
  return p == PROBLEM_NONE && v.features < 0 ? -1 : p;
}

// What the menu knows of an image: its version (from the fingerprint database when it is there),
// kind, fingerprint, where it is published, the version an update file updates, loaded, PSRAM; id: as the number
// keys take it (key_1... of loader.ini); hidden: left out of the menu (hidden.h)
static std::string described(Version const * v, std::string const & loaded, std::vector<std::string> const & flashed,
                             std::vector<std::string> const & hidden) {
  if (!v) return "";
  std::string shown = v->shown();
  bool psram = v->features > 0 && (v->features & FEATURE_NEEDS_PSRAM) && psramKB == 0;
  return ",\"id\":" + jsonString(v->id) + ",\"v\":" + jsonString(shown) + ",\"stage\":" + decimal(v->stage) +
         ",\"check\":" + decimal(v->check) + ",\"origin\":" + decimal(v->origin) +
         (v->date ? ",\"date\":" + decimal(v->date) : std::string()) +
         (v->app() ? std::string(",\"upg\":true") : std::string()) +
         (v->id == loaded                                                     ? ",\"loaded\":true"
          : std::find(flashed.begin(), flashed.end(), v->id) != flashed.end() ? ",\"flashed\":true"
                                                                              : "") +
         (psram ? ",\"psram\":true" : "") +
         (std::find(hidden.begin(), hidden.end(), v->id) != hidden.end() ? ",\"hidden\":true" : "") +
         ",\"fit\":" + decimal(fitHere(*v));
}

esp_err_t web::list(httpd_req_t * r) {
  std::string emu = query(r, "emu");
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  cardLock();
  cardCheck();
  bool cut;
  std::vector<FileInfo> files = listFirmwares(emu, cut);
  std::string loaded = loadedId();
  std::vector<std::string> flashed = flashedIds();
  std::vector<std::string> hidden = hiddenIds();
  cardUnlock();
  if (files.empty()) return json(r, "[]");
  // What the menu knows of them, with the fingerprints it cached: of that emulator alone (the whole card took 3.5 s
  // for each list of the page). Without PSRAM a few files at a time: those of ESPectrum at once did not fit, and a
  // `new` that fails restarts the board
  const size_t together = heap_caps_get_total_size(MALLOC_CAP_SPIRAM) ? files.size() : 12;
  std::vector<Emulator> catalog;
  auto look = [&](size_t from) {
    catalog.clear();
    std::vector<ScanFile> some;
    for (size_t i = from; i < files.size() && i < from + together; ++i)
      some.push_back({ FIRMWARES_DIR "/" + files[i].path, files[i].size, (uint32_t)files[i].time });
    cardLock();
    catalog.push_back(scanFiles(emu, some));
    loadFingerprints(catalog);
    cardUnlock();
  };
  auto find = [&](std::string const & rel, std::string const & entry) -> Version const * {
    std::string path = FIRMWARES_DIR "/" + rel;
    for (auto const & e : catalog)
      for (auto const & v : e.versions)
        if (v.path == path && v.entry == entry) return &v;
    return nullptr;
  };
  Pieces s(r);
  s.add("[");
  for (size_t i = 0; i < files.size(); ++i) {
    if (i % together == 0) {
      // cut short, and the page says that it could not be read
      if (!waitForMemory()) return ESP_FAIL;
      look(i);
    }
    s.add(std::string(i ? "," : "") + "{\"path\":" + jsonString(files[i].path) + ",\"size\":" + decimal(files[i].size) +
          ",\"time\":" + decimal(files[i].time) + described(find(files[i].path, ""), loaded, flashed, hidden));
    // the entries of a zip, as a subtree
    std::string const & p = files[i].path;
    ZipDir zip;
    ZipEntry z;
    // the card is not held, nor the zip open, while they are sent
    auto next = [&](bool first) {
      std::lock_guard<std::recursive_mutex> g(card);
      bool there = (first ? zip.open(FIRMWARES_DIR "/" + p) : zip.resume()) && zip.next(z);
      zip.pause();
      return there;
    };
    if (endsWithNoCase(p, ".zip")) {
      bool any = next(true);
      if (any || zip.whole()) {
        s.add(",\"entries\":[");
        for (bool first = true; any; any = next(false)) {
          if (zipJunk(z.name)) continue;
          s.add(std::string(first ? "" : ",") + "{\"name\":" + jsonString(z.name) + ",\"size\":" + decimal(z.size) +
                ",\"ok\":" + (zipSupported(z) ? "true" : "false") +
                described(find(p, z.name), loaded, flashed, hidden) + "}");
          first = false;
        }
        s.add("]");
      }
    }
    s.add("}");
  }
  if (cut) s.add(files.empty() ? "{\"cut\":true}" : ",{\"cut\":true}");  // more than fit in memory: the page says so
  s.add("]");
  return s.end();
}

// Goes on with the CRC32 of a file on the card, read back from a place to its end; mounted again if the card stops
// answering. False too when it does not end at `end`. The buffer (of CHUNK bytes) is the one of who asks: a second one
// did not fit with little memory, and that was told as an error of the card
bool web::cardCrc(char * buffer, std::string const & path, uint32_t from, uint32_t end, uint32_t & crc) {
  const uint32_t before = crc;
  for (int attempt = 0; attempt < 3; ++attempt) {
    {
      CardFile f(path);
      crc = before;
      uint32_t done = from;
      long n;
      while ((n = f.readSome(done, buffer, CHUNK)) > 0) {
        crc = crc32Update(crc, buffer, n);
        done += n;
      }
      if (n == 0) return done == end;
    }  // closed before the card is mounted again
    remount("read back");
  }
  return false;
}

static std::string hex(uint32_t v) {
  char t[9];
  snprintf(t, sizeof(t), "%08x", (unsigned)v);
  return t;
}

static constexpr size_t DRAINED = 256 * 1024;  // more than a piece of the page

// Writes the body of the request to a file. ESP_OK when complete; otherwise the answer was sent or
// the connection is to be closed, and the file is removed. Each piece is read back when it is written: with the
// whole file at the end, the last request took seconds, and the server attends one at a time.
esp_err_t web::receive(httpd_req_t * r, std::string const & part, std::string const & name, NStr doing) {
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) {
    noMemory(r);
    return ESP_ERR_INVALID_STATE;
  }
  // chunked, or without its length, it is not known what comes: taken as nothing, it left an empty file, over the one
  // there was. An empty file says that it is empty
  if (!httpd_req_get_hdr_value_len(r, "Content-Length")) {
    error(r, "411 Length Required", "net");
    return ESP_ERR_INVALID_STATE;
  }
  const uint32_t total = fileSize(r), first = strtoul(query(r, "at").c_str(), nullptr, 10);
  uint32_t received = 0, stored = 0;  // CRC32 of what came over the network, and of what is on the card
  bool follows = first == 0;
  for (auto const & p : partials)
    if (first && p.part == part && p.at == first && p.total == total) {
      follows = true;
      received = p.crc;
      stored = p.stored;
    }
  forgetPartial(part);  // again below, when this piece is on the card
  if (!follows || first > total || r->content_len > total - first) {
    remove(part.c_str());
    working(N_COUNT, "", 0, 0);
    error(r, "400 Bad Request", "net");
    return ESP_ERR_INVALID_STATE;
  }
  if (first == 0 && !sdFits((uint64_t)total + STORE_MARGIN)) {
    error(r, "507 Insufficient Storage", "space");
    return ESP_ERR_INVALID_STATE;
  }
  int f = ::open(part.c_str(), first ? O_WRONLY : O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (f >= 0 && first && lseek(f, first, SEEK_SET) != (off_t)first) {
    ::close(f);
    f = -1;
  }
  if (f < 0) {
    remove(part.c_str());
    working(N_COUNT, "", 0, 0);
    error(r, "500 Internal Server Error", "write");
    return ESP_ERR_INVALID_STATE;
  }
  if (first == 0) LOG("web: receiving %s, %u bytes", name.c_str(), (unsigned)total);
  size_t left = r->content_len;
  int timeouts = 0, writeRetries = 0;
  bool ok = true, full = false;
  working(doing, name, first, total);
  while (left > 0) {
    // whole pieces: what comes from the network at a time is not a whole number of sectors, and the card would
    // read and write each one several times
    size_t want = std::min<size_t>(left, CHUNK), n = 0;
    while (n < want) {
      int got = httpd_req_recv(r, buffer + n, want - n);
      if (got == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
      if (got <= 0) break;
      timeouts = 0;
      n += got;
    }
    if (n < want) {
      ok = false;
      break;
    }
    errno = 0;
    const ssize_t wrote = ::write(f, buffer, n);
    if (wrote != (ssize_t)n && (errno == ENOSPC || (wrote >= 0 && !errno))) {
      LOG("web: the card is full");  // it does answer: not mounted again, which would cut what goes over FTP
      ok = false;
      full = true;
      left -= n;
      break;
    }
    if (wrote != (ssize_t)n) {
      // the card stopped answering: mounted again, and the piece written again at its place
      long at = first + r->content_len - left;
      ::close(f);
      f = -1;
      LOG("web: write error at %ld", at);
      if (++writeRetries > 3 || !remount("write error") || (f = ::open(part.c_str(), O_WRONLY)) < 0 ||
          lseek(f, at, SEEK_SET) != (off_t)at || ::write(f, buffer, n) != (ssize_t)n) {
        if (f >= 0) ::close(f);
        f = -1;
        ok = false;
        break;
      }
    }
    received = crc32Update(received, buffer, n);
    left -= n;
    working(doing, name, first + r->content_len - left, total);
  }
  if (f >= 0) ok = ::close(f) == 0 && ok;
  const uint32_t end = first + r->content_len;
  if (ok && end == total) working(N_CHECKING, name, 0, 0);  // whole in one request, it takes a moment
  bool same = ok && cardCrc(buffer, part, first, end, stored) && stored == received;
  if (same && end < total) {  // more to come: the screen goes on with it
    partials.push_back({ part, end, total, received, stored, esp_timer_get_time() / 1000 });
    json(r, "{}");
    return ESP_ERR_INVALID_STATE;  // answered
  }
  if (!ok) working(N_COUNT, name, 0, 0);
  if (ok) {
    // the CRC32 the page computed, what arrived, and what the card holds now must be the same
    std::string want = query(r, "crc");
    const char * bad = nullptr;
    if (!same)
      bad = "crc_card";
    else if (!want.empty() && strtoul(want.c_str(), nullptr, 16) != received)
      bad = "crc_net";
    LOG("web: %s CRC32 page %s, received %s, on the card %s", name.c_str(), want.empty() ? "-" : want.c_str(),
        hex(received).c_str(), hex(stored).c_str());
    if (!bad) return ESP_OK;  // the caller says when it is done (working N_COUNT)
    working(N_COUNT, "", 0, 0);
    remove(part.c_str());
    event(N_REJECTED, name);
    json(r,
         std::string("{\"error\":\"") + bad + "\",\"received\":\"" + hex(received) + "\",\"card\":\"" + hex(stored) +
             "\"}",
         "422 Unprocessable Entity");
    return ESP_ERR_INVALID_STATE;
  }
  remove(part.c_str());
  event(N_REJECTED, name);
  LOG("web: %s not received", name.c_str());
  // the rest of a piece is taken, or the page would not read the answer: it said that the connection was lost
  for (int got = 1; full && left > 0 && left <= DRAINED && got > 0; left -= std::max(got, 0))
    got = httpd_req_recv(r, buffer, std::min<size_t>(left, CHUNK));
  if (full && !left) {
    error(r, "507 Insufficient Storage", "space");
    return ESP_ERR_INVALID_STATE;
  }
  if (left > 0) return ESP_FAIL;  // closes the connection
  error(r, "500 Internal Server Error", "write");
  return ESP_ERR_INVALID_STATE;  // answered
}

esp_err_t web::upload(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, true), name = baseName(rel);
  if (path.empty()) return error(r, "400 Bad Request", "path");
  bool replace = query(r, "replace") == "1";
  long mtime = atol(query(r, "mtime").c_str());
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (exists(path) && !replace) return error(r, "409 Conflict", "exists");
  std::string part = path + UPLOAD_SUFFIX;
  if (!makeParents(path)) return error(r, "500 Internal Server Error", "write");
  esp_err_t e = receive(r, part, name);
  if (e != ESP_OK) {
    removeEmptyParents(path);
    return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
  }
  Content c = checkContent(part, name);
  if (c != CONTENT_OK) {
    working(N_COUNT, "", 0, 0);
    remove(part.c_str());
    removeEmptyParents(path);
    event(N_REJECTED, name);
    LOG("web: %s rejected, content %d", rel.c_str(), (int)c);
    return error(r, "422 Unprocessable Entity", c == CONTENT_NO_BIN_IN_ZIP ? "zip" : "content");
  }
  // the loader notices replaced files by size and date: the date of the original file is kept
  if (mtime > 0) {
    struct utimbuf t = { mtime, mtime };
    utime(part.c_str(), &t);
  }
  if (!replaceFile(part, path)) {
    working(N_COUNT, "", 0, 0);
    return error(r, "500 Internal Server Error", "write");
  }
  event(N_RECEIVED, name);
  LOG("web: %s received", rel.c_str());
  // its fingerprint next, so the page and the menu know what it is (zips: the menu does it)
  if (endsWithNoCase(name, ".bin") || endsWithNoCase(name, ".upg")) webFingerprint(rel.substr(0, rel.find('/')), path);
  working(N_COUNT, "", 0, 0);
  return json(r, "{}");
}

// Deletes (newName empty) or renames an entry of a zip, through a new copy of the zip
static esp_err_t rewriteZip(httpd_req_t * r, std::string const & path, std::string const & entry,
                            std::string const & newName) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return error(r, "404 Not Found", "missing");
  if (!sdFits((uint64_t)st.st_size + STORE_MARGIN)) return error(r, "507 Insufficient Storage", "space");
  std::string tmp = path + UPLOAD_SUFFIX, name = baseName(path);
  LOG("web: %s %s in %s%s%s", newName.empty() ? "deleting" : "renaming", entry.c_str(), path.c_str(),
      newName.empty() ? "" : " to ", newName.c_str());
  working(N_REWRITING, name, 0, 100);
  bool ok = zipRewrite(path, entry, newName, tmp, [&](int pc) { working(N_REWRITING, name, pc, 100); });
  working(N_COUNT, "", 0, 0);
  if (!ok) {
    remove(tmp.c_str());
    return error(r, "422 Unprocessable Entity", "zipedit");
  }
  ZipDir left;
  ZipEntry any;
  bool empty = left.open(tmp) && !left.next(any) && left.whole();
  left.pause();
  if (empty) {  // nothing left in it
    remove(path.c_str());
    remove(tmp.c_str());
    removeEmptyParents(path);
  } else if (!replaceFile(tmp, path))
    return error(r, "500 Internal Server Error", "write");
  event(newName.empty() ? N_DELETED : N_RENAMED, baseName(newName.empty() ? entry : newName));
  return json(r, "{}");
}

esp_err_t web::erase(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, false), entry = query(r, "entry");
  if (path.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (!entry.empty()) return rewriteZip(r, path, entry, "");
  if (remove(path.c_str()) != 0) return error(r, "404 Not Found", "missing");
  removeEmptyParents(path);
  event(N_DELETED, baseName(rel));
  LOG("web: %s deleted", rel.c_str());
  return json(r, "{}");
}

// A version left out of the menu of the board (hide=1), or back in it (hide=0), by its id
esp_err_t web::hide(httpd_req_t * r) {
  std::string id = query(r, "id");
  bool hidden = query(r, "hide") != "0";
  if (id.empty()) return error(r, "400 Bad Request", "id");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (!setHidden(id, hidden)) return error(r, "500 Internal Server Error", "write");
  LOG("web: %s %s", id.c_str(), hidden ? "hidden" : "shown again");
  imagesChanged();
  return json(r, "{}");
}

// The new name comes in the body: with both names in the address, long ones would not fit in it
static constexpr size_t MAX_TO = 1400;  // 4 folders and a file

esp_err_t web::move(httpd_req_t * r) {
  std::string rel = query(r, "path"), path = firmwarePath(rel, false);
  std::string entry = query(r, "entry");
  if (r->content_len > MAX_TO) return error(r, "400 Bad Request", "path");
  Body name;
  esp_err_t e;
  if (!readBody(r, name, e)) return e;
  std::string to = name.text();
  std::string target = firmwarePath(to, false);
  if (!entry.empty()) {  // to: the new name inside the zip
    if (path.empty() || !zipEntryName(to)) return error(r, "400 Bad Request", "path");
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    return rewriteZip(r, path, entry, to);
  }
  if (path.empty() || target.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  if (!exists(path)) return error(r, "404 Not Found", "missing");
  if (exists(target)) return error(r, "409 Conflict", "exists");
  if (sdInside(target, path)) return error(r, "400 Bad Request", "path");  // a folder into itself
  if (!makeParents(target) || rename(path.c_str(), target.c_str()) != 0) {
    removeEmptyParents(target);
    return error(r, "500 Internal Server Error", "write");
  }
  removeEmptyParents(path);
  event(N_RENAMED, baseName(to));
  LOG("web: %s renamed to %s", rel.c_str(), to.c_str());
  return json(r, "{}");
}

// A file, or the data of an entry of a zip as it is stored: decompressing needs about 44 KB in one
// piece, more than this app has, so the page decompresses it (headers X-Zip-Method, X-Zip-Size,
// X-Zip-Crc) and checks its CRC32.
esp_err_t web::download(httpd_req_t * r) {
  TlsMemory alone(TURN_MS);
  if (!memoryTurn(alone)) return noMemory(r);
  Piece piece;
  char * buffer = piece.data;
  if (!buffer) return noMemory(r);
  std::string rel = query(r, "path"), path = firmwarePath(rel, false), entry = query(r, "entry");
  if (path.empty()) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  uint32_t start = 0, length = 0, sent = 0, end = 0;
  char method[8], size[16], crc[16];
  if (!entry.empty()) {
    ZipData d;
    if (!zipData(path, entry, d)) return error(r, "404 Not Found", "missing");
    start = d.start;
    length = d.compressed;
    snprintf(method, sizeof(method), "%u", (unsigned)d.method);
    snprintf(size, sizeof(size), "%u", (unsigned)d.size);
    snprintf(crc, sizeof(crc), "%08x", (unsigned)d.crc);
    httpd_resp_set_hdr(r, "X-Zip-Method", method);
    httpd_resp_set_hdr(r, "X-Zip-Size", size);
    httpd_resp_set_hdr(r, "X-Zip-Crc", crc);
    end = length;
  } else {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return error(r, "404 Not Found", "missing");
    length = st.st_size;
    partOf(r, length, sent, end);
  }
  CardFile f(path);
  if (!f.isOpen()) return error(r, "404 Not Found", "missing");
  std::string name = baseName(entry.empty() ? rel : entry), disposition = "attachment; filename=\"";
  for (char c : name) disposition += c == '"' ? '_' : c;
  disposition += "\"";
  httpd_resp_set_type(r, "application/octet-stream");
  httpd_resp_set_hdr(r, "Content-Disposition", disposition.c_str());
  if (!sent)
    LOG("web: sending %s%s%s, %u bytes, %u bytes free", rel.c_str(), entry.empty() ? "" : " : ", entry.c_str(),
        (unsigned)length, (unsigned)esp_get_free_heap_size());
  esp_err_t e = ESP_OK;
  uint32_t shown = sent;
  int retries = 0;
  while (e == ESP_OK && sent < end) {
    uint32_t n = std::min<uint32_t>(CHUNK, end - sent);
    if (!f.read(start + sent, buffer, n)) {
      // the card stopped answering: mounted again, and the file read again from where it was
      LOG("web: read error at %u", (unsigned)sent);
      f.close();
      if (++retries > 3 || !remount("read error") || !f.open(path)) {
        e = ESP_FAIL;
        break;
      }
      continue;
    }
    e = httpd_resp_send_chunk(r, buffer, n);
    if (e != ESP_OK) {
      LOG("web: send error 0x%x at %u, %u bytes free", (unsigned)e, (unsigned)sent, (unsigned)esp_get_free_heap_size());
      break;
    }
    sent += n;
    if (sent - shown >= 65536 || sent == length) {
      working(N_SENDING, name, sent, length);
      shown = sent;
    }
  }
  f.close();
  working(N_COUNT, "", 0, 0);
  if (e != ESP_OK) return ESP_FAIL;
  if (end < length) return httpd_resp_send_chunk(r, nullptr, 0);  // the page asks for the rest
  LOG("web: %s sent, lowest free memory %u bytes", name.c_str(),
      (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
  event(N_SENT, name);
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// The whole card, for the explorer of the page (files.h, sdPath): GET op=list&dir=D, op=get&path=P;
// POST op=upload&path=P&mtime=T&crc=C[&replace=1] (body: the file), op=mkdir&path=P,
// op=delete&path=P (a folder with everything inside), op=rename&path=P (the new path in the body). Nothing inside /.loader
// is changed here.
esp_err_t web::sdFiles(httpd_req_t * r) {
  std::string op = query(r, "op");
  bool post = r->method == HTTP_POST;
  if (!post && op == "list") {
    std::string dir = sdPath(query(r, "dir"), false);
    if (dir.empty()) return error(r, "400 Bad Request", "path");
    // entry by entry as the card gives them, in no order: the page sorts them. A folder with thousands of files
    // did not fit in memory as a list
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    SdDir folder;
    if (!folder.open(dir)) return error(r, "404 Not Found", "missing");
    Pieces s(r);
    s.add("[");
    SdEntry e;
    for (bool first = true; folder.next(e); first = false)
      s.add(std::string(first ? "" : ",") + "{\"name\":" + jsonString(e.name) + (e.dir ? ",\"dir\":true" : "") +
            ",\"size\":" + decimal(e.size) + ",\"time\":" + decimal(e.time) + "}");
    s.add("]");
    return s.end();
  }
  std::string rel = query(r, "path"), path = sdPath(rel, post);
  if (path.empty())
    return error(r, "400 Bad Request", post && strncasecmp(rel.c_str(), ".loader", 7) == 0 ? "readonly" : "path");
  // a file that goes or comes: not next to a connection of the search (memoryTurn)
  std::unique_ptr<TlsMemory> alone;
  if (post ? op == "upload" : op == "get") {
    alone.reset(new TlsMemory(TURN_MS));
    if (!memoryTurn(*alone)) return noMemory(r);
  }
  if (!post && op == "get") {
    Piece piece;
    if (!piece.data) return noMemory(r);
    std::lock_guard<std::recursive_mutex> g(card);
    cardCheck();
    CardFile f(path);
    if (!f.isOpen()) return error(r, "404 Not Found", "missing");
    std::string name = baseName(rel), disposition = "attachment; filename=\"";
    for (char c : name) disposition += c == '"' ? '_' : c;
    disposition += "\"";
    httpd_resp_set_type(r, "application/octet-stream");
    httpd_resp_set_hdr(r, "Content-Disposition", disposition.c_str());
    uint32_t size = f.size(), from, end;
    partOf(r, size, from, end);
    if (sendPieces(r, f, piece.data, from, end) != ESP_OK) return ESP_FAIL;
    f.close();
    if (end == size) event(N_SENT, name);
    return httpd_resp_send_chunk(r, nullptr, 0);
  }
  if (!post) return error(r, "400 Bad Request", "path");
  std::lock_guard<std::recursive_mutex> g(card);
  cardCheck();
  std::string name = baseName(rel);
  if (op == "upload") {
    if (exists(path) && query(r, "replace") != "1") return error(r, "409 Conflict", "exists");
    if (!sdMakeParents(path)) return error(r, "500 Internal Server Error", "write");
    std::string part = path + UPLOAD_SUFFIX;
    noteUpload(part);
    esp_err_t e = receive(r, part, name);
    if (e != ESP_OK) return e == ESP_FAIL ? ESP_FAIL : ESP_OK;
    working(N_COUNT, "", 0, 0);
    long mtime = atol(query(r, "mtime").c_str());
    if (mtime > 0) {
      struct utimbuf t = { mtime, mtime };
      utime(part.c_str(), &t);
    }
    if (!replaceFile(part, path)) return error(r, "500 Internal Server Error", "write");
    event(N_RECEIVED, name, false);
    webCardChanged(path);
    LOG("web: card %s received", rel.c_str());
    return json(r, "{}");
  }
  if (op == "mkdir") {
    if (exists(path)) return error(r, "409 Conflict", "exists");
    if (!sdMakeParents(path) || mkdir(path.c_str(), 0777) != 0) return error(r, "500 Internal Server Error", "write");
    LOG("web: card folder %s made", rel.c_str());
    return json(r, "{}");
  }
  if (op == "delete") {
    if (!exists(path)) return error(r, "404 Not Found", "missing");
    bool ok = sdRemove(path);
    LOG("web: card %s deleted%s", rel.c_str(), ok ? "" : " in part");
    if (!ok) return error(r, "500 Internal Server Error", "write");
    event(N_DELETED, name, false);
    webCardChanged(path);
    return json(r, "{}");
  }
  if (op == "rename") {
    if (r->content_len > MAX_TO) return error(r, "400 Bad Request", "path");
    Body name;
    esp_err_t e;
    if (!readBody(r, name, e)) return e;
    std::string toRel = name.text();
    std::string to = sdPath(toRel, true);
    if (to.empty())
      return error(r, "400 Bad Request", strncasecmp(toRel.c_str(), ".loader", 7) == 0 ? "readonly" : "path");
    if (!exists(path)) return error(r, "404 Not Found", "missing");
    if (exists(to)) return error(r, "409 Conflict", "exists");
    if (sdInside(to, path)) return error(r, "400 Bad Request", "path");  // into itself
    if (!sdMakeParents(to) || rename(path.c_str(), to.c_str()) != 0)
      return error(r, "500 Internal Server Error", "write");
    LOG("web: card %s renamed to %s", rel.c_str(), toRel.c_str());
    event(N_RENAMED, baseName(toRel), false);
    webCardChanged(path);
    webCardChanged(to);
    return json(r, "{}");
  }
  return error(r, "400 Bad Request", "path");
}
