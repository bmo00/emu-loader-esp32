#include "ftpserver.h"

#include <algorithm>
#include <errno.h>
#include <fcntl.h>
#include <mutex>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "fingerprint.h"
#include "logger.h"
#include "stats.h"
#include "text.h"
#include "web.h"

static const uint32_t STACK = 6144;  // as the web server, which does the same with the files
static const int PORT = 21;

static std::mutex lock;  // of what follows; taken after the card, never before
static FtpSettings settings;
static FtpSession * session = nullptr;
static int holds = 0;
static bool stopped = false;
static int listener = -1;  // only the loop of the WiFi mode uses it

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
      // how it went, for the log (diagnosis): this transfer, without the reading back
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
    // its fingerprint now, so the page and the menu know what it is (zips: the menu does it)
    if (!endsWithNoCase(relative, ".zip")) fingerprintFile(relative.substr(0, relative.find('/')), absolute);
  }
  void log(std::string const & text) override { LOG("ftp: %s", text.c_str()); }

  uint32_t lowest = internalFree();

private:
  std::string last;
  uint32_t bytes = 0;
  int64_t started = 0, before = esp_timer_get_time() / 1000;
};

struct Client {
  Client(int fd, FtpSettings const & s) : session(fd, s, host) {}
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
    session = nullptr;
  }
  delete c;
  vTaskDelete(nullptr);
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

void ftpPoll() {
  bool on;
  {
    std::lock_guard<std::mutex> g(lock);
    on = settings.on && !stopped;
    if (!on && session) session->stop();
  }
  if (!on) {
    if (listener >= 0) close(listener);
    listener = -1;
    return;
  }
  static int64_t retryAt = 0;
  if (listener < 0) {
    int64_t now = esp_timer_get_time() / 1000;
    if (now < retryAt) return;
    retryAt = now + 5000;
    openListener();
  }
  if (listener < 0) return;
  int fd = accept(listener, nullptr, nullptr);
  if (fd < 0) return;
  const char * no = nullptr;
  {
    std::lock_guard<std::mutex> g(lock);
    if (session)
      no = "421 Only one connection at a time\r\n";
    else if (holds)
      no = "421 Looking for versions: try again in a moment\r\n";
    else {
      Client * c = new Client(fd, settings);
      session = &c->session;
      // core 0, with WiFi: core 1 generates the picture
      if (xTaskCreatePinnedToCore(clientTask, "ftp", STACK, c, 5, nullptr, 0) == pdPASS) return;
      session = nullptr;
      LOG("ftp: no memory for a client, internal %u free", (unsigned)internalFree());
      delete c;  // closes the connection
      return;
    }
  }
  send(fd, no, strlen(no), 0);
  close(fd);
}

FtpState ftpState() {
  std::lock_guard<std::mutex> g(lock);
  return session ? FTP_CONNECTED : settings.on ? FTP_WAITING : FTP_OFF;
}

static bool waitGone(int ms) {
  for (;; ms -= 50) {
    {
      std::lock_guard<std::mutex> g(lock);
      if (!session) break;
    }
    if (ms <= 0) return false;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  vTaskDelay(pdMS_TO_TICKS(50));  // the idle task gives the stack back
  return true;
}

static bool noPsram() { return !heap_caps_get_total_size(MALLOC_CAP_SPIRAM); }

bool ftpHold() {
  if (!noPsram()) return true;
  {
    std::lock_guard<std::mutex> g(lock);
    if (session && session->busy()) return false;
    ++holds;
    if (!session) return true;
    session->stop();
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
  if (session) session->cardGone();
}

void ftpStop() {
  {
    std::lock_guard<std::mutex> g(lock);
    stopped = true;
    if (session) session->stop();
  }
  ftpPoll();
  if (!waitGone(30000)) LOG("ftp: the client did not go");
}
