// The FTP server on the board (the conversation with the client is in ftp.h): off unless ftp=1. One client
// at a time, in a task that exists only while it is connected; without a client there is only the listening
// socket, looked at from the loop of the WiFi mode.
// Without PSRAM there is no room for a client and the TLS of GitHub at once: a search or a download lets
// an idle client go and waits for none (ftpHold), and a client that comes meanwhile is told to try later.
#pragma once
#include "ftp.h"

void ftpConfigure(FtpSettings const & settings);  // at the start, and when the page changes them
void ftpPoll();                                   // often, from the loop of the WiFi mode
enum FtpState { FTP_OFF, FTP_WAITING, FTP_CONNECTED };
FtpState ftpState();
bool ftpHold();  // false: a file is on its way, not now. True: until ftpRelease() no client is taken
void ftpRelease();
void ftpCardGone();  // before the card is mounted again, with it locked
void ftpStop();      // lets the client go and waits for it; no more are taken
