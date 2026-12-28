// FTP server of the WiFi mode: a connection of a client (RFC 959, with the MLSD, SIZE, MDTM and MFMT of RFC 3659 and
// its draft), passive mode only. This is the conversation with a client, plain C++ with POSIX sockets:
// tests/ftp_server.cpp runs it on the PC with real clients. The listening socket, the task and the
// memory of the board are in ftpserver.h.
//
// The whole card can be read. It can be changed except inside /.loader, where only the emulator images
// can (/.loader/firmwares, with the rules of the web page). The card is locked for each piece and not for
// a whole transfer, so the web page and the screen keep working.
#pragma once
#include <atomic>
#include <stdint.h>
#include <string>

#include "cardfile.h"
#include "files.h"
#include "net_i18n.h"

struct FtpSettings {
  FtpSettings() = default;
  FtpSettings(bool on, std::string const & user, std::string const & password)
      : on(on), user(user), password(password) {}
  bool on = false;
  std::string user, password;  // empty: any
};

// What the session needs from the rest of the WiFi mode
class FtpHost {
public:
  virtual ~FtpHost() = default;
  virtual void lockCard() = 0;
  virtual void unlockCard() = 0;
  // With the card locked, after an error: mounts it again if it stopped answering
  virtual void checkCard() = 0;
  virtual uint64_t freeBytes() = 0;  // of the card, locked
  virtual void working(NStr doing, std::string const & name, uint32_t done, uint32_t total) = 0;
  virtual void event(NStr what, std::string const & name) = 0;
  virtual void imageReceived(std::string const & relative, std::string const & absolute) = 0;  // card locked
  virtual void changed(std::string const & absolute) = 0;  // a file written, renamed or deleted; card locked
  virtual void log(std::string const & text) = 0;
};

// Where a path of the client is: 'path' from the folder 'cwd' ("" for the root), with "." and ".."
// solved, relative to the root and without a '/' at either end
std::string ftpResolve(std::string const & cwd, std::string const & path);
// Absolute path on the card to change it, or empty if it is not allowed. file: something is written
// there, so inside /.loader/firmwares the name must be that of an image
std::string ftpWritable(std::string const & relative, bool file);

class FtpSession {
public:
  static const int PIECE = 4096;
  static const int IDLE_MS = 120000;  // a client that says nothing for this long is let go

  FtpSession(int control, FtpSettings const & settings, FtpHost & host);
  ~FtpSession();
  FtpSession(FtpSession const &) = delete;
  FtpSession & operator=(FtpSession const &) = delete;

  void run();                           // until the client leaves; closes its connection
  void stop() { stopping = true; }      // from another task: run() ends soon
  bool busy() const { return moving; }  // a file is being sent or received
  int idleMs() const { return idle; }   // waiting for a command; 0 during one
  void cardGone();                      // the card is about to be mounted again: with it locked
  uint32_t files = 0;                   // sent and received
  uint64_t sent = 0, received = 0;      // bytes

private:
  bool wait(int fd, bool write, int ms);
  bool sendAll(int fd, const char * data, size_t n);
  int receiveSome(int fd, char * data, size_t n);  // 0 at the end, -1 on error
  bool readLine(std::string & line);
  void reply(int code, std::string const & text);
  void command(std::string const & name, std::string const & arg);
  void login(std::string const & password);
  bool passive(bool extended);
  int openData();  // answers 150 and gives the data connection, or answers the error and gives -1
  void closePassive();
  void list(std::string const & arg, char kind);  // 'L' LIST, 'N' NLST, 'M' MLSD
  void sendFile(std::string const & arg);
  void receiveFile(std::string const & arg);
  bool aborted();  // the client gave the transfer up: ABOR, or its connection closed
  bool storedCrc(std::string const & path, uint8_t * piece, uint32_t at, uint32_t & crc);
  void changeFolder(std::string const & arg);
  void fact(std::string const & arg, char kind);  // 'S' SIZE, 'T' MDTM, 'M' MLST
  void setTime(std::string const & arg);
  void remove(std::string const & arg, bool folder);
  void makeFolder(std::string const & arg);
  void renameTo(std::string const & arg);

  int control, listener = -1;
  FtpSettings settings;
  FtpHost & host;
  std::atomic<bool> stopping{ false }, moving{ false };
  std::atomic<int> idle{ 0 };
  bool leaving = false, logged = false;
  int failures = 0;
  std::string pending;  // received and not read yet
  std::string user, cwd, renameFrom;
  uint32_t restart = 0;
  CardFile file;     // being sent
  SdDir folder;      // being listed
  int writing = -1;  // being received
  bool gone = false;
};
