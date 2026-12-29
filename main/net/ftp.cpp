#include "ftp.h"

#include <algorithm>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <memory>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include <vector>

#include "catalog.h"
#include "sendroom.h"
#include "store.h"
#include "text.h"
#include "zipedit.h"

static const int DATA_MS = 20000;             // without a byte in a transfer
static const uint32_t CHECK_BYTES = 1 << 20;  // received between two readings back
static const uint32_t CARD_MARGIN = 65536;    // left free on the card, as the web page does
static const char IMAGES[] = ".loader/firmwares";

namespace {
struct CardLock {
  explicit CardLock(FtpHost & h) : host(h) { host.lockCard(); }
  ~CardLock() { host.unlockCard(); }
  CardLock(CardLock const &) = delete;
  CardLock & operator=(CardLock const &) = delete;
  FtpHost & host;
};
}  // namespace

// The files being received, by any of the connections; with the card locked. FAT does not stop two from
// writing the same file, nor a folder from being deleted with one inside: the card would be damaged
static std::vector<std::string> receiving;

static bool beingReceived(std::string const & path) {  // the file, or one inside the folder
  for (auto const & r : receiving)
    if (strncasecmp(r.c_str(), path.c_str(), path.size()) == 0 && (r.size() == path.size() || r[path.size()] == '/'))
      return true;
  return false;
}

static std::string lastPart(std::string const & p) { return p.substr(p.rfind('/') + 1); }

static bool info(std::string const & path, struct stat & st) {
  if (path == SD_ROOT) {  // the root of the card has no entry of its own
    memset(&st, 0, sizeof(st));
    st.st_mode = S_IFDIR;
    return true;
  }
  return stat(path.c_str(), &st) == 0;
}

// Answers and the end of a file go at once, not after the client acknowledges what came before (up to 200 ms
// for each file)
static void prepare(int fd) {
  int yes = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}

static std::string stamp(int64_t t) {  // YYYYMMDDHHMMSS
  time_t s = (time_t)t;
  struct tm g;
  gmtime_r(&s, &g);
  char b[72];  // room for any int, as the compiler asks
  snprintf(b, sizeof(b), "%04d%02d%02d%02d%02d%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min,
           g.tm_sec);
  return b;
}

std::string ftpResolve(std::string const & cwd, std::string const & path) {
  std::vector<std::string> parts;
  auto add = [&](std::string const & p) {
    for (auto const & x : split(p, '/')) {
      if (x.empty() || x == ".") continue;
      if (x != "..")
        parts.push_back(x);
      else if (!parts.empty())
        parts.pop_back();
    }
  };
  if (path.empty() || path[0] != '/') add(cwd);
  add(path);
  std::string out;
  for (auto const & p : parts) out += (out.empty() ? "" : "/") + p;
  return out;
}

// Inside the folder of the images: what follows it
static bool imagePath(std::string const & relative, std::string & rest) {
  const size_t n = sizeof(IMAGES) - 1;
  if (strncasecmp(relative.c_str(), IMAGES, n) != 0 || (relative.size() > n && relative[n] != '/')) return false;
  rest = relative.size() > n ? relative.substr(n + 1) : "";
  return true;
}

std::string ftpWritable(std::string const & relative, bool file) {
  std::string rest;
  return imagePath(relative, rest) ? firmwarePath(rest, file) : sdPath(relative, true);
}

FtpSession::FtpSession(int c, FtpSettings const & s, FtpHost & h) : control(c), settings(s), host(h) {
  prepare(control);
}

FtpSession::~FtpSession() {
  closePassive();
  close(control);
}

void FtpSession::cardGone() {
  if (file.isOpen() || folder.isOpen() || writing >= 0) gone = true;
  file.close();
  folder.close();
  if (writing >= 0) close(writing);
  writing = -1;
}

// --- The connections -----------------------------------------------------------

bool FtpSession::wait(int fd, bool write, int ms) {
  for (int left = ms; left > 0 && !stopping; left -= 250) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    struct timeval t = { 0, 250000 };
    int n = select(fd + 1, write ? nullptr : &set, write ? &set : nullptr, nullptr, &t);
    if (n > 0) return true;
    if (n < 0 && errno != EINTR) return false;
    if (fd == control) idle += 250;
  }
  return false;
}

bool FtpSession::sendAll(int fd, const char * data, size_t n) {
  while (n > 0) {
    ssize_t r = send(fd, data, roomToSend(fd, n), MSG_NOSIGNAL);
    if (r > 0) {
      data += r;
      n -= r;
    } else if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
      return false;
    else if (!wait(fd, true, DATA_MS))
      return false;
  }
  return true;
}

int FtpSession::receiveSome(int fd, char * data, size_t n) {
  for (;;) {
    ssize_t r = recv(fd, data, n, 0);
    if (r >= 0) return (int)r;
    if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) return -1;
    if (!wait(fd, false, fd == control ? IDLE_MS : DATA_MS)) return -1;
  }
}

bool FtpSession::readLine(std::string & line) {
  for (;;) {
    size_t end = pending.find('\n');
    if (end != std::string::npos) {
      line = pending.substr(0, end);
      pending.erase(0, end + 1);
      while (!line.empty() && line.back() == '\r') line.pop_back();
      // the Telnet signals some clients send before ABOR
      size_t from = 0;
      while (from < line.size() && (unsigned char)line[from] >= 0xF0) ++from;
      line.erase(0, from);
      return true;
    }
    if (pending.size() > 1024) return false;
    char b[128];
    int n = receiveSome(control, b, sizeof(b));
    if (n <= 0) return false;
    pending.append(b, n);
  }
}

void FtpSession::reply(int code, std::string const & text) {
  std::string s = std::to_string(code) + " " + text + "\r\n";
  if (!sendAll(control, s.data(), s.size())) leaving = true;
}

bool FtpSession::aborted() {
  char b[128];
  ssize_t n;
  while ((n = recv(control, b, sizeof(b), 0)) > 0) pending.append(b, n);
  if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) return true;
  return pending.find("ABOR") != std::string::npos;
}

void FtpSession::closePassive() {
  if (listener >= 0) close(listener);
  listener = -1;
}

bool FtpSession::passive(bool extended) {
  closePassive();
  struct sockaddr_in a = {};
  socklen_t n = sizeof(a);
  if (getsockname(control, (struct sockaddr *)&a, &n) != 0) return false;
  a.sin_port = 0;
  listener = socket(AF_INET, SOCK_STREAM, 0);
  n = sizeof(a);
  if (listener < 0 || bind(listener, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(listener, 1) != 0 ||
      getsockname(listener, (struct sockaddr *)&a, &n) != 0) {
    closePassive();
    return false;
  }
  prepare(listener);
  const uint8_t * ip = (const uint8_t *)&a.sin_addr;
  int port = ntohs(a.sin_port);
  char b[80];
  if (extended)
    snprintf(b, sizeof(b), "Extended passive mode (|||%d|)", port);
  else
    snprintf(b, sizeof(b), "Passive mode (%d,%d,%d,%d,%d,%d)", ip[0], ip[1], ip[2], ip[3], port >> 8, port & 255);
  reply(extended ? 229 : 227, b);
  return true;
}

int FtpSession::openData() {
  if (listener < 0) {
    reply(425, "Passive mode first (PASV or EPSV)");
    return -1;
  }
  reply(150, "Opening the data connection");
  struct sockaddr_in peer = {}, client = {};
  socklen_t n = sizeof(peer), m = sizeof(client);
  int data = wait(listener, false, DATA_MS) ? accept(listener, (struct sockaddr *)&peer, &n) : -1;
  closePassive();
  // only the client of this session
  if (data >= 0 &&
      (getpeername(control, (struct sockaddr *)&client, &m) != 0 || client.sin_addr.s_addr != peer.sin_addr.s_addr)) {
    close(data);
    data = -1;
  }
  if (data < 0) {
    reply(425, "No data connection");
    return -1;
  }
  prepare(data);
  return data;
}

// --- The commands --------------------------------------------------------------

void FtpSession::run() {
  reply(220, "Emu Loader ESP32");
  std::string line;
  while (!leaving && !stopping && readLine(line)) {
    idle = 0;
    size_t space = line.find(' ');
    std::string name = line.substr(0, space);
    for (char & c : name) c = (char)toupper((unsigned char)c);
    command(name, space == std::string::npos ? "" : line.substr(space + 1));
  }
  if (!leaving) reply(421, stopping ? "The board needs the connection closed" : "Closed for being idle");
}

void FtpSession::login(std::string const & password) {
  if ((settings.user.empty() || user == settings.user) &&
      (settings.password.empty() || password == settings.password)) {
    logged = true;
    return reply(230, "Logged in");
  }
  host.log("wrong user or password");
  for (int i = 0; i < 4 && !stopping; ++i) usleep(250000);
  reply(530, "Wrong user or password");
  if (++failures >= 3) leaving = true;
}

void FtpSession::command(std::string const & name, std::string const & arg) {
  if (name == "USER") {
    user = arg;
    logged = false;
    return reply(331, "Password");
  }
  if (name == "PASS") return login(arg);
  if (name == "QUIT") {
    reply(221, "Bye");
    leaving = true;
    return;
  }
  if (name == "SYST") return reply(215, "UNIX Type: L8");
  if (name == "NOOP" || name == "ABOR") return reply(name == "ABOR" ? 226 : 200, "OK");
  if (name == "FEAT") {
    static const char TEXT[] =
        "211-Features:\r\n EPSV\r\n MDTM\r\n MFMT\r\n MLST type*;size*;modify*;\r\n REST STREAM\r\n SIZE\r\n"
        " UTF8\r\n211 End\r\n";
    if (!sendAll(control, TEXT, sizeof(TEXT) - 1)) leaving = true;
    return;
  }
  if (name == "OPTS") {
    bool known = strncasecmp(arg.c_str(), "UTF8", 4) == 0 || strncasecmp(arg.c_str(), "MLST", 4) == 0;
    return reply(known ? 200 : 501, known ? "OK" : "Unknown option");
  }
  if (!logged) return reply(name == "AUTH" ? 502 : 530, name == "AUTH" ? "No encryption" : "Log in first");
  // the place to go on from is only for the next command, and the name to change too
  uint32_t from = restart;
  restart = 0;
  std::string old;
  old.swap(renameFrom);
  if (name == "PWD" || name == "XPWD") {
    std::string quoted;
    for (char c : cwd) quoted += c == '"' ? std::string("\"\"") : std::string(1, c);
    return reply(257, "\"/" + quoted + "\"");
  }
  if (name == "CWD" || name == "XCWD") return changeFolder(arg);
  if (name == "CDUP" || name == "XCUP") return changeFolder("..");
  if (name == "TYPE" || name == "MODE" || name == "STRU" || name == "ALLO") {
    // files always go as they are: the text mode (TYPE A) of old clients too
    bool ok = name == "MODE" ? arg == "S" : name == "STRU" ? arg == "F" : true;
    return reply(ok ? 200 : 504, ok ? "OK" : "Not supported");
  }
  if (name == "PASV" || name == "EPSV") {
    if (!passive(name == "EPSV")) reply(425, "No free connection");
    return;
  }
  if (name == "PORT" || name == "EPRT") return reply(502, "Passive mode only");
  if (name == "LIST" || name == "NLST" || name == "MLSD") return list(arg, name[0]);
  if (name == "SIZE" || name == "MDTM" || name == "MLST")
    return fact(arg, name == "SIZE" ? 'S' : name == "MDTM" ? 'T' : 'M');
  if (name == "REST") {
    restart = strtoul(arg.c_str(), nullptr, 10);
    return reply(350, "From " + arg);
  }
  if (name == "RETR") {
    restart = from;
    sendFile(arg);
    restart = 0;
    return;
  }
  if (name == "STOR") {
    if (from) return reply(504, "An upload cannot go on: send the whole file");
    return receiveFile(arg);
  }
  if (name == "DELE") return remove(arg, false);
  if (name == "RMD" || name == "XRMD") return remove(arg, true);
  if (name == "MKD" || name == "XMKD") return makeFolder(arg);
  if (name == "MFMT") return setTime(arg);
  if (name == "RNFR") {
    std::string path = ftpWritable(ftpResolve(cwd, arg), false);
    struct stat st;
    CardLock g(host);
    host.checkCard();
    if (path.empty() || !info(path, st)) return reply(550, path.empty() ? "Read only" : "Not found");
    renameFrom = path;
    return reply(350, "New name");
  }
  if (name == "RNTO") {
    renameFrom.swap(old);
    renameTo(arg);
    renameFrom.clear();
    return;
  }
  reply(502, "Not supported");
}

void FtpSession::changeFolder(std::string const & arg) {
  std::string rel = ftpResolve(cwd, arg), path = sdPath(rel, false);
  struct stat st;
  {
    CardLock g(host);
    host.checkCard();
    if (path.empty() || !info(path, st) || !S_ISDIR(st.st_mode)) path.clear();
  }
  if (path.empty()) return reply(550, "No such folder");
  cwd = rel;
  reply(250, "/" + cwd);
}

// "type=file;size=1234;modify=20261222101500; name"
static std::string facts(SdEntry const & e) {
  return std::string("type=") + (e.dir ? "dir;" : "file;size=" + decimal(e.size) + ";") + "modify=" + stamp(e.time) +
         "; " + e.name;
}

void FtpSession::fact(std::string const & arg, char kind) {
  std::string rel = ftpResolve(cwd, arg), path = sdPath(rel, false);
  struct stat st;
  bool found;
  {
    CardLock g(host);
    host.checkCard();
    found = !path.empty() && info(path, st);
  }
  if (!found || (kind != 'M' && S_ISDIR(st.st_mode))) return reply(550, "Not found");
  if (kind == 'S') return reply(213, decimal(st.st_size));
  if (kind == 'T') return reply(213, stamp(st.st_mtime));
  SdEntry e = { "/" + rel, (bool)S_ISDIR(st.st_mode), (uint32_t)st.st_size, (int64_t)st.st_mtime };
  std::string s = "250-Facts\r\n " + facts(e) + "\r\n250 End\r\n";
  if (!sendAll(control, s.data(), s.size())) leaving = true;
}

void FtpSession::list(std::string const & arg, char kind) {
  // LIST and NLST can come with options of ls
  std::string name = arg;
  while (kind != 'M' && name[0] == '-') {
    size_t space = name.find(' ');
    name = space == std::string::npos ? "" : name.substr(space + 1);
  }
  std::string path = sdPath(ftpResolve(cwd, name), false);
  {
    CardLock g(host);
    host.checkCard();
    gone = false;
    if (path.empty() || !folder.open(path)) path.clear();
  }
  if (path.empty()) return reply(550, "No such folder");
  int data = openData();
  bool ok = data >= 0, more = ok;
  // entry by entry: a folder with thousands of games does not fit in the memory of a board without PSRAM
  std::string text;
  SdEntry e;
  while (ok && more) {
    text.clear();
    {
      CardLock g(host);
      while (text.size() < 1024 && (more = folder.next(e))) {
        if (kind == 'M')
          text += facts(e);
        else if (kind == 'N')
          text += e.name;
        else {
          time_t t = (time_t)e.time;
          struct tm g;
          gmtime_r(&t, &g);
          char date[32];
          snprintf(date, sizeof(date), "%.3s %02d  %d", &"JanFebMarAprMayJunJulAugSepOctNovDec"[g.tm_mon * 3],
                   g.tm_mday, g.tm_year + 1900);
          text += std::string(e.dir ? "drwxr-xr-x" : "-rw-r--r--") + " 1 ftp ftp " + decimal(e.size) + " " + date +
                  " " + e.name;
        }
        text += "\r\n";
      }
      ok = !gone;
    }
    ok = ok && sendAll(data, text.data(), text.size());
  }
  {
    CardLock g(host);
    folder.close();
  }
  if (data < 0) return;  // answered
  close(data);
  reply(ok ? 226 : 426, ok ? "Done" : "Not finished");
}

void FtpSession::sendFile(std::string const & arg) {
  std::string rel = ftpResolve(cwd, arg), path = sdPath(rel, false), name = lastPart(rel);
  struct stat st;
  bool found;
  uint32_t at = restart;
  std::unique_ptr<uint8_t, void (*)(void *)> piece(cardBuffer(PIECE), free);
  if (!piece) return reply(451, "No memory");
  {
    CardLock g(host);
    host.checkCard();
    gone = false;
    found = !path.empty() && info(path, st) && !S_ISDIR(st.st_mode) && file.open(path);
  }
  if (!found) return reply(550, "Not found");
  int data = openData();
  bool card = true, net = data >= 0;
  int retries = 0;
  moving = net;
  while (net && card) {
    long n;
    {
      CardLock g(host);
      if (!file.isOpen()) file.open(path);  // the card was mounted again
      n = file.readSome(at, piece.get(), PIECE - at % 512);
      if (n < 0) {
        file.close();
        host.checkCard();
        card = ++retries <= 3;
        continue;
      }
    }
    if (n == 0) break;
    net = sendAll(data, (const char *)piece.get(), n);
    at += n;
    sent += n;
    host.working(N_SENDING, name, at, (uint32_t)st.st_size);
  }
  {
    CardLock g(host);
    file.close();
  }
  moving = false;
  if (data < 0) return;  // answered
  close(data);
  host.working(N_COUNT, "", 0, 0);
  if (!net || !card) return reply(card ? 426 : 451, card ? "Connection closed" : "The card does not answer");
  ++files;
  host.event(N_SENT, name);
  reply(226, "Done");
}

// Goes on with the CRC32 of what the card holds, read back from 'at' to the end of the file
bool FtpSession::storedCrc(std::string const & path, uint8_t * piece, uint32_t at, uint32_t & crc) {
  long n = 1;
  int retries = 0;
  while (n > 0 && !stopping) {
    CardLock g(host);
    if (!file.isOpen()) file.open(path);
    n = file.readSome(at, piece, PIECE);
    if (n > 0) {
      crc = crc32Update(crc, piece, n);
      at += n;
    } else if (n < 0 && ++retries <= 3) {
      file.close();
      host.checkCard();
      n = 1;
    }
  }
  CardLock g(host);
  file.close();
  return n == 0;
}

void FtpSession::receiveFile(std::string const & arg) {
  std::string rel = ftpResolve(cwd, arg), path = ftpWritable(rel, true), name = lastPart(rel), image;
  bool isImage = imagePath(rel, image);
  if (path.empty()) return reply(553, isImage ? "Only .bin, .upg and .zip in the folder of an emulator" : "Read only");
  std::unique_ptr<uint8_t, void (*)(void *)> piece(cardBuffer(PIECE), free);
  if (!piece) return reply(451, "No memory");
  std::string part = path + UPLOAD_SUFFIX;
  uint64_t room;
  bool open = false, taken;
  {
    CardLock g(host);
    host.checkCard();
    gone = false;
    struct stat st;
    room = host.freeBytes();
    taken = beingReceived(path);
    if (!taken && !(info(path, st) && S_ISDIR(st.st_mode)) && room > CARD_MARGIN && (!isImage || makeParents(path))) {
      if (!isImage) noteUpload(part);
      writing = ::open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
      open = writing >= 0;
      if (open) receiving.push_back(path);
    }
  }
  if (taken) return reply(450, "Being received already");
  if (!open) return room > CARD_MARGIN ? reply(550, "Cannot be written") : reply(452, "The card is full");
  int data = openData();
  uint32_t total = 0, crc = 0, checked = 0, stored = 0;
  bool net = data >= 0, card = true, full = false;
  moving = net;
  if (net) host.working(N_RECEIVING, name, 0, 0);
  while (net && card && !full) {
    // whole pieces: the card takes them without copies
    size_t have = 0;
    int n = 1;
    while (have < (size_t)PIECE && (n = receiveSome(data, (char *)piece.get() + have, PIECE - have)) > 0) have += n;
    net = n >= 0;
    if (!net || !have) break;
    if ((full = total + have + CARD_MARGIN > room)) break;
    {
      CardLock g(host);
      card = writing >= 0 && write(writing, piece.get(), have) == (ssize_t)have;
      if (!card) host.checkCard();
    }
    crc = crc32Update(crc, piece.get(), have);
    total += have;
    received += have;
    host.working(N_RECEIVING, name, total, 0);
    if (n == 0) break;
    if (total - checked < CHECK_BYTES) continue;
    // Read back as it comes: at the end of a file of many MB it takes longer than the programs wait for the
    // answer (20 s FileZilla). Without the file open to write meanwhile, the card can even be mounted again
    {
      CardLock g(host);
      card = writing >= 0 && close(writing) == 0;
      writing = -1;
    }
    card = card && storedCrc(part, piece.get(), checked, stored) && stored == crc;
    checked = total;
    if (!card) break;
    CardLock g(host);
    gone = false;
    writing = ::open(part.c_str(), O_WRONLY);
    card = writing >= 0 && lseek(writing, 0, SEEK_END) == (off_t)total;
  }
  {
    CardLock g(host);
    if (writing >= 0) card = close(writing) == 0 && card;
    writing = -1;
    card = card && !gone;
  }
  if (data >= 0) close(data);
  int code = data < 0 ? 0 : full ? 452 : !card ? 451 : !net ? 426 : 226;
  std::string text = full    ? "The card is full"
                     : !card ? "The card does not answer"
                     : !net  ? "Connection closed"
                             : "Done";
  if (code == 226) {
    host.working(N_CHECKING, name, 0, 0);
    if (!storedCrc(part, piece.get(), checked, stored) || stored != crc) {
      code = 451;
      text = "Not what the card holds: send it again";
    } else if (aborted()) {  // the end of the data looks the same when the client cancels
      code = 426;
      text = "Cancelled";
    }
  }
  {
    CardLock g(host);
    if (code == 226 && isImage && checkContent(part, name) != CONTENT_OK) {
      code = 553;
      text = "Not an image of an emulator";
    }
    if (code == 226) {
      if (!replaceFile(part, path)) {
        code = 451;
        text = "Cannot be written";
      } else if (isImage)
        host.imageReceived(image, path);
      host.changed(path);
    }
    if (code != 226) {
      ::remove(part.c_str());
      if (isImage) removeEmptyParents(path);
    }
    receiving.erase(std::find(receiving.begin(), receiving.end(), path));
  }
  moving = false;
  if (!code) return;  // answered: no data connection
  host.working(N_COUNT, "", 0, 0);
  host.event(code == 226 ? N_RECEIVED : N_REJECTED, name);
  if (code == 226)
    ++files;
  else
    host.log(rel + " not received: " + text);
  reply(code, text);
}

void FtpSession::setTime(std::string const & arg) {  // MFMT YYYYMMDDHHMMSS path
  struct tm t = {};
  size_t space = arg.find(' ');
  std::string path = space == std::string::npos ? "" : ftpWritable(ftpResolve(cwd, arg.substr(space + 1)), false);
  bool ok = !path.empty() && sscanf(arg.c_str(), "%4d%2d%2d%2d%2d%2d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour,
                                    &t.tm_min, &t.tm_sec) == 6;
  if (ok) {
    t.tm_year -= 1900;
    t.tm_mon -= 1;
    struct utimbuf u;
    u.actime = u.modtime = mktime(&t);  // the board has no time zone
    CardLock g(host);
    ok = utime(path.c_str(), &u) == 0;
  }
  if (ok)
    reply(213, "Modify=" + arg);
  else
    reply(550, "Date not changed");
}

void FtpSession::makeFolder(std::string const & arg) {
  std::string rel = ftpResolve(cwd, arg), rest, path;
  // the folder of an emulator itself, too
  if (imagePath(rel, rest) && !firmwarePath(rest + "/x", false).empty())
    path = SD_ROOT "/" + rel;
  else
    path = ftpWritable(rel, false);
  if (path.empty()) return reply(550, "Read only");
  bool ok;
  {
    CardLock g(host);
    host.checkCard();
    ok = mkdir(path.c_str(), 0777) == 0;
  }
  if (ok) host.log("folder " + rel + " made");
  if (ok)
    reply(257, "\"/" + rel + "\"");
  else
    reply(550, "Not made");
}

void FtpSession::remove(std::string const & arg, bool dir) {
  std::string rel = ftpResolve(cwd, arg), path = ftpWritable(rel, false);
  if (path.empty()) return reply(550, "Read only");
  bool ok = false;
  {
    CardLock g(host);
    host.checkCard();
    struct stat st;
    if (!beingReceived(path) && info(path, st) && (bool)S_ISDIR(st.st_mode) == dir) {
      SdDir d;
      SdEntry e;
      // a folder must be empty; what an interrupted upload left in it does not show, and goes too
      bool empty = !dir || (d.open(path) && !d.next(e));
      d.close();
      ok = empty && sdRemove(path);
      if (ok) host.changed(path);
    }
  }
  if (!ok) return reply(550, dir ? "Not an empty folder" : "Not deleted");
  host.log(rel + " deleted");
  host.event(N_DELETED, lastPart(rel));
  reply(250, "Deleted");
}

void FtpSession::renameTo(std::string const & arg) {
  if (renameFrom.empty()) return reply(503, "RNFR first");
  std::string rel = ftpResolve(cwd, arg), rest, name = lastPart(rel);
  int code = 250;
  {
    CardLock g(host);
    host.checkCard();
    struct stat st, there;
    bool found = info(renameFrom, st), dir = found && S_ISDIR(st.st_mode);
    std::string to = ftpWritable(rel, !dir);
    bool inside = sdInside(to, renameFrom), same = inside && sdInside(renameFrom, to);  // only capitals change
    if (!found || to.empty() || beingReceived(renameFrom) || beingReceived(to) || (!same && info(to, there)) ||
        (inside && !same) || (!dir && imagePath(rel, rest) && checkContent(renameFrom, name) != CONTENT_OK))
      code = 553;
    else if (rename(renameFrom.c_str(), to.c_str()) != 0)
      code = 550;
    if (code == 250) {
      host.changed(renameFrom);
      host.changed(to);
    }
  }
  if (code != 250) return reply(code, "Not renamed");
  host.log("renamed to " + rel);
  host.event(N_RENAMED, name);
  reply(250, "Renamed");
}
