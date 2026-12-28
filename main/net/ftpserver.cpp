#include "ftpserver.h"

#include <algorithm>
#include <errno.h>
#include <fcntl.h>
#include <mutex>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bigstack.h"
#include "logger.h"
#include "stats.h"
#include "text.h"
#include "web.h"

static const uint32_t STACK = 6144;  // as the web server, which does the same with the files
static const int PORT = 21;
static const int IDLE_MS = 1000;      // without a command: between two files there is less
static const int PATIENCE_MS = 8000;  // of a new connection without a place; the programs wait some 20 s

static std::mutex lock;  // of what follows; taken after the card, never before
static FtpSettings settings;
static std::vector<FtpSession *> sessions;
static int holds = 0;
static bool stopped = false;
static int listener = -1;  // only the loop of the WiFi mode uses it

static bool noPsram() { return !heap_caps_get_total_size(MALLOC_CAP_SPIRAM); }

static uint32_t internalFree() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }

namespace {
class BoardHost : public FtpHost {
public:
  void lockCard() override { cardLock(); }
  void unlockCard() override { cardUnlock(); }
  void checkCard() override { webCardCheck(); }
  uint64_t freeBytes() override { return webCardFree(); }
  void working(NStr doing, std::string const & name, uint32_t done, uint32_t total) override {
    int64_t now = esp_timer_get_time() / 1000;
    if (doing == N_COUNT || doing == N_CHECKING) {
      // how it went, for the log (diagnosis): this transfer, without the last reading back
      if (bytes) {
        int ms = std::max(1, (int)(now - started));
        LOG("ftp: %s, %u bytes in %d ms, %u KB/s, internal %u free", last.c_str(), (unsigned)bytes, ms,
            (unsigned)((uint64_t)bytes * 1000 / 1024 / ms), (unsigned)internalFree());
      }
      bytes = 0;
    } else {
      if (!bytes) started = before;
      bytes = done;
      last = name;
    }
    before = now;
    lowest = std::min(lowest, internalFree());
    webWorking(doing, name, done, total);
  }
  void event(NStr what, std::string const & name) override { webEvent(what, name); }
  void imageReceived(std::string const & relative, std::string const & absolute) override {
    // its fingerprint next, so the page and the menu know what it is (zips: the menu does it)
    if (!endsWithNoCase(relative, ".zip")) webFingerprint(relative.substr(0, relative.find('/')), absolute);
  }
  void changed(std::string const & path) override { webCardChanged(path); }
  void log(std::string const & text) override { LOG("ftp: %s", text.c_str()); }

  uint32_t lowest = internalFree();

private:
  std::string last;
  uint32_t bytes = 0;
  int64_t started = 0, before = esp_timer_get_time() / 1000;
};

struct Client {
  Client(int fd, FtpSettings const & s) : session(fd, s, host) {}
  // in the internal memory: its atomic counters are not reliable in PSRAM
  static void * operator new(size_t n) noexcept { return heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
  static void operator delete(void * p) { heap_caps_free(p); }
  BoardHost host;
  FtpSession session;
};
}  // namespace

static void clientTask(void * p) {
  Client * c = (Client *)p;
  logMemory("FTP client connected");
  c->session.run();
  logMemory("FTP client leaving");
  LOG("ftp: client gone, %u files, %u KB sent, %u KB received, lowest internal %u", (unsigned)c->session.files,
      (unsigned)(c->session.sent / 1024), (unsigned)(c->session.received / 1024), (unsigned)c->host.lowest);
  {
    std::lock_guard<std::mutex> g(lock);
    sessions.erase(std::find(sessions.begin(), sessions.end(), &c->session));
  }
  delete c;
  bigStackEnd();
}

void ftpConfigure(FtpSettings const & s) {
  std::lock_guard<std::mutex> g(lock);
  settings = s;
}

static void openListener() {
  listener = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  a.sin_port = htons(PORT);
  int yes = 1;
  if (listener >= 0) setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  if (listener < 0 || bind(listener, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(listener, 2) != 0) {
    LOG("ftp: no socket to listen on, %d", errno);
    if (listener >= 0) close(listener);
    listener = -1;
    return;
  }
  fcntl(listener, F_SETFL, fcntl(listener, F_GETFL, 0) | O_NONBLOCK);
  LOG("ftp: listening on port %d, internal %u free", PORT, (unsigned)internalFree());
}

static void refuse(int fd, const char * why) {
  std::string s = std::string("421 ") + why + "\r\n";
  LOG("ftp: connection refused: %s", why);
  send(fd, s.data(), s.size(), 0);
  close(fd);
}

// True if the connection was taken. If there is no place, the one idle for longest is told to leave.
static bool take(int fd) {
  std::lock_guard<std::mutex> g(lock);
  if (sessions.size() >= (noPsram() ? 1 : 2)) {
    FtpSession * idlest = nullptr;
    for (FtpSession * s : sessions)
      if (s->idleMs() >= IDLE_MS && (!idlest || s->idleMs() > idlest->idleMs())) idlest = s;
    if (idlest) idlest->stop();
    return false;
  }
  Client * c = new Client(fd, settings);
  if (!c) {
    LOG("ftp: no memory for a client");
    close(fd);
    return true;
  }
  sessions.push_back(&c->session);
  // core 0, with WiFi: core 1 generates the picture
  if (bigStackTask(clientTask, "ftp", STACK, c, 5)) return true;
  sessions.pop_back();
  LOG("ftp: no memory for a client, internal %u free", (unsigned)internalFree());
  delete c;  // closes the connection
  return true;
}

void ftpPoll() {
  static int waiting = -1;  // a connection without a place yet
  static int64_t since = 0, retryAt = 0;
  bool on, held;
  {
    std::lock_guard<std::mutex> g(lock);
    on = settings.on && !stopped;
    held = holds;
    if (!on)
      for (FtpSession * s : sessions) s->stop();
  }
  if (!on) {
    if (waiting >= 0) close(waiting);
    if (listener >= 0) close(listener);
    waiting = listener = -1;
    return;
  }
  int64_t now = esp_timer_get_time() / 1000;
  if (listener < 0) {
    if (now < retryAt) return;
    retryAt = now + 5000;
    openListener();
  }
  if (listener < 0) return;
  if (waiting < 0) {
    waiting = accept(listener, nullptr, nullptr);
    since = now;
  }
  if (waiting < 0) return;
  if (held)
    refuse(waiting, "Looking for versions: try again in a moment");
  else if (!take(waiting)) {
    if (now - since < PATIENCE_MS) return;
    refuse(waiting, "Too many connections: the others are in use");
  }
  waiting = -1;
}

FtpState ftpState() {
  std::lock_guard<std::mutex> g(lock);
  return !sessions.empty() ? FTP_CONNECTED : settings.on ? FTP_WAITING : FTP_OFF;
}

static bool waitGone(int ms) {
  for (;; ms -= 50) {
    {
      std::lock_guard<std::mutex> g(lock);
      if (sessions.empty()) break;
    }
    if (ms <= 0) return false;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  vTaskDelay(pdMS_TO_TICKS(50));  // the idle task gives the stack back
  return true;
}

bool ftpHold() {
  if (!noPsram()) return true;
  {
    std::lock_guard<std::mutex> g(lock);
    for (FtpSession * s : sessions)
      if (s->busy()) return false;
    ++holds;
    if (sessions.empty()) return true;
    for (FtpSession * s : sessions) s->stop();
  }
  if (waitGone(5000)) return true;
  ftpRelease();
  return false;
}

void ftpRelease() {
  if (!noPsram()) return;
  std::lock_guard<std::mutex> g(lock);
  --holds;
}

void ftpCardGone() {
  std::lock_guard<std::mutex> g(lock);
  for (FtpSession * s : sessions) s->cardGone();
}

void ftpStart() {
  std::lock_guard<std::mutex> g(lock);
  stopped = false;
}

void ftpStop() {
  {
    std::lock_guard<std::mutex> g(lock);
    stopped = true;
    for (FtpSession * s : sessions) s->stop();
  }
  ftpPoll();
  if (!waitGone(30000)) LOG("ftp: a client did not go");
}
