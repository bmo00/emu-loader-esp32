// The WiFi mode as the menu sees it (net_main.cpp). With PSRAM and a chip of revision 3 (bigstack.h) it is a
// screen of the menu, and with wifi_start=1 its servers also go on behind the menu: the card is then used by both,
// at the clock of the WiFi mode, and everything is closed before the flash is written or an emulator starts.
#pragma once
struct BoardInfo;
struct Config;
struct Screen;

// The WiFi mode as an app of its own, on the other boards
[[noreturn]] void networkMain();
// As a screen, until it is left; true to open it again (a test)
bool networkPage(Screen const & menu, BoardInfo const & board);

// Behind the menu. False if there is no network set or no memory
bool networkStart(Screen const & menu, Config const & config, BoardInfo const & board);
void networkStop();  // waits for the request in progress; the card goes back to its clock
bool networkRunning();
bool networkBusy();  // a file comes in or is being written
void cardLock();     // web.h: loader.ini is written by both
void cardUnlock();
void networkSettings(Config const & config);  // the menu changed them
// What happened since the last call, several at once
enum { NETWORK_MARK = 1, NETWORK_IMAGES = 2, NETWORK_SETTINGS = 4, NETWORK_PAGE = 8 };  // PAGE: it needs its screen
bool networkAsks();           // a loader to install or a version to boot waits for the menu
int networkNews(int & mark);  // mark: for Screen::wifiMark
