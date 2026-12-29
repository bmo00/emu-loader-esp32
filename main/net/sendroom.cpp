#include "sendroom.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/api.h"
extern "C" {
#include "lwip/priv/sockets_priv.h"  // it has no extern "C" of its own
}
#include "lwip/priv/tcpip_priv.h"
#include "lwip/tcp.h"

#include "room.h"

namespace {
struct Unanswered {
  struct tcpip_api_call_data call;  // the first one: lwIP gives it back
  int fd;
  size_t bytes;
};
}  // namespace

// What was sent and not acknowledged yet; in the task of lwIP, the only one that may look at its connections
static size_t unanswered(int fd) {
  Unanswered u = {};
  u.fd = fd;
  tcpip_api_call(
      [](struct tcpip_api_call_data * call) -> err_t {
        Unanswered * u = (Unanswered *)call;
        struct lwip_sock * s = lwip_socket_dbg_get_socket(u->fd);
        if (s && s->conn && NETCONNTYPE_GROUP(s->conn->type) == NETCONN_TCP && s->conn->pcb.tcp &&
            s->conn->pcb.tcp->state == ESTABLISHED)
          u->bytes = TCP_SND_BUF - tcp_sndbuf(s->conn->pcb.tcp);
        return ERR_OK;
      },
      &u.call);
  return u.bytes;
}

size_t roomToSend(int fd, size_t bytes) {
  constexpr size_t PACKET = 1436, ANSWERS = 3 * 1700, LEFT = 4096;
  constexpr int WAIT_MS = 10000;  // as the web server: the other side is gone
  if (!roomIsShort()) return bytes;
  for (int ms = 0; ms < WAIT_MS && !roomFor(PACKET + ANSWERS, LEFT) && unanswered(fd); ms += portTICK_PERIOD_MS)
    vTaskDelay(1);
  return bytes < PACKET ? bytes : PACKET;
}
