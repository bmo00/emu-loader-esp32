// The FTP session of the WiFi mode (main/net/ftp.h) on the PC, for tests/test_ftp.py and for trying real
// clients: ftp_server [user password]. Serves the folder SD_ROOT on a free port of this computer, which it
// prints; each connection in its thread. After each one: files, bytes, and the memory it took.
#include <algorithm>
#include <arpa/inet.h>
#include <malloc.h>
#include <mutex>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <thread>

#include "catalog.h"
#include "ftp.h"

static size_t heapStart, heapPeak;
static void sample() { heapPeak = std::max(heapPeak, (size_t)mallinfo2().uordblks); }

struct Host : FtpHost {
  void lockCard() override { card.lock(); }
  void unlockCard() override {
    sample();
    card.unlock();
  }
  void checkCard() override {}
  uint64_t freeBytes() override { return 8u << 20; }
  void working(NStr, std::string const &, uint32_t, uint32_t) override { sample(); }
  void event(NStr, std::string const &) override {}
  void imageReceived(std::string const &, std::string const &) override {}
  void changed(std::string const & path) override { printf("changed: %s\n", path.c_str()); }
  void log(std::string const & s) override { printf("log: %s\n", s.c_str()); }
  std::mutex card;
};

int main(int argc, char ** argv) {
  setenv("TZ", "UTC", 1);  // the board has no time zone
  signal(SIGPIPE, SIG_IGN);
  setvbuf(stdout, nullptr, _IOLBF, 0);
  mkdir(SD_ROOT, 0777);
  mkdir(LOADER_DIR, 0777);
  mkdir(FIRMWARES_DIR, 0777);
  FtpSettings settings;
  if (argc > 2) {
    settings.user = argv[1];
    settings.password = argv[2];
  }
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t n = sizeof(a);
  if (bind(s, (struct sockaddr *)&a, n) != 0 || listen(s, 4) != 0) return 1;
  getsockname(s, (struct sockaddr *)&a, &n);
  printf("port %d\n", ntohs(a.sin_port));
  Host host;
  for (;;) {
    int c = accept(s, nullptr, nullptr);
    if (c < 0) return 1;
    heapPeak = heapStart = mallinfo2().uordblks;
    std::thread([c, &settings, &host] {
      FtpSession session(c, settings, host);
      session.run();
      printf("client gone: %u files, %llu sent, %llu received, heap %u\n", (unsigned)session.files,
             (unsigned long long)session.sent, (unsigned long long)session.received, (unsigned)(heapPeak - heapStart));
    }).detach();
  }
}
