// Screens of the WiFi mode, on the same layout as the loader (screen.h).
#pragma once
#include <string>
#include <vector>

#include "ftpserver.h"
#include "net_i18n.h"
#include "screen.h"
#include "textinput.h"
#include "updates.h"
#include "web.h"
#include "wifi.h"

class NetUi : public Screen {
public:
  // Main screen; full draws everything, otherwise only the lines that change
  void status(WifiStatus const & w, std::string const & apPassword, std::string const & hostname, Activity const & a,
              bool full, std::string const & versions = "");
  FtpState ftp = FTP_OFF;  // its address, and whether a client is connected
  void message(NStr s, RGB888 color = WHITE);
  void message(std::string const & text, RGB888 color = WHITE);
  // A step of a longer task, with what it works on under it (the progress goes under both)
  void step(std::string const & title, std::string const & detail);
  // New versions found (GitHub, web installers), without those the board has already or older ones of
  // the loader: index in r.offers of the chosen one, CHOOSE_SCAN, CHOOSE_ALL (all the new ones of the emulators) or
  // -1 (ESC). The older versions of the emulators go last, told as such
  int chooseOffer(ScanResult const & r, int selected);
  // A newer loader found: true to install it (ENTER), false to leave it (ESC)
  bool askLoader(std::string const & version);
  // An empty card: true to install what is listed (ENTER), false to leave it (ESC)
  bool askFirstInstall(std::vector<std::string> const & list);
  // The line of the main screen about versions (search running, how many are new, or that GitHub limited it), "" for
  // none
  std::string versionsLine(ScanState state, int fresh, bool limited);
  void progress(int percent);  // under a message
  // One small line more under the bar of a message
  void note(std::string const & text, RGB888 color = GREY) { line(0, 176, 53, text, color, true); }
  // A download: bar, bytes so far and speed (ms since it started)
  void transfer(uint32_t done, uint32_t total, int ms);
  // The search running: each step with what it is doing; full draws the frame too
  void searching(std::vector<ScanStep> const & steps, bool full);
  // When the search ends: what it found for each one; true with ENTER (the list of versions), false with ESC
  bool searchSummary(std::vector<ScanStep> const & steps);
  // List of networks: index of the chosen one, CHOOSE_HIDDEN, CHOOSE_OWN, CHOOSE_SCAN or -1 (ESC)
  int chooseNetwork(std::vector<Network> const & list, std::string const & current);
  enum { CHOOSE_HIDDEN = 1000, CHOOSE_OWN, CHOOSE_SCAN, CHOOSE_ALL };

private:
  int messageBar = -1, statusBar = -1;  // progress bars (Screen::bar)
  std::string qrShown;                  // what the QR code of the status says
  std::vector<std::string> searchRows;  // what each row of the search shows, to draw only changes
  bool sumKeys = false;                 // the summary of a search is shown: its keys go over the foot
  void footer();                        // foot(), with those keys
  RGB888 versionsColor = GREY;          // of versionsLine
  std::string failedText(bool limited);
  std::string groupTitle(int kind);  // of a group of the search: the emulator, the loader, the database
  void qr(std::string const & data);
  bool nextKey(fabgl::VirtualKeyItem & item);
  bool inputEnds() override;
  bool keysChanged = false;  // the last key came from another device: texts with key names drawn again
  const char * t(NStr s);    // with the key names of the keyboard in use (Screen::keys)
  void frame(std::string const & title);
};
