// Keyboards and joysticks, for the menu and the WiFi mode.
//   PS/2 port 0 (GPIO 33/32, the keyboard port, the USB-A one on ESPectrum boards): a keyboard or
//     a DB9 adapter
//   PS/2 port 1 (GPIO 26/27, the mouse port of the TTGO VGA32): a DB9 adapter (or a second keyboard),
//     only on boards where those GPIO are free (not ESPectrum: membrane, not ESPectrum+: MCP23017)
// The joystick buttons become the keys of pad.h in the keyboard queue, which every screen reads.
// A DB9 adapter does not answer the reset of a keyboard, so it is found when its first code arrives.
#pragma once
#include "fabgl.h"

#include "board.h"
#include "pad.h"

// What goes on behind the screens while they wait for a key (the servers of the WiFi mode, net/net_main.cpp):
// called with true when the wait starts and every fifth of a second in it, and with false when it ends
extern void (*keyWaitHook)(bool waiting);
struct KeyWait {
  KeyWait() {
    if (keyWaitHook) keyWaitHook(true);
  }
  ~KeyWait() {
    if (keyWaitHook) keyWaitHook(false);
  }
};
// The commands of the serial port (serialctl.h), asked between two looks at the keyboard: the key one of them
// presses, or VK_NONE. Null: nobody listens
extern fabgl::VirtualKey (*serialKeyHook)(bool * down);
// getNextVirtualKey() for the screens of the menu
fabgl::VirtualKey waitKeyOf(fabgl::Keyboard * keyboard, bool * down, int ms);

// Port 0 at once (the boot keys need it); port 1 is only prepared. On a board with a keyboard of its own
// port 0 is asked in a task: an empty port took 2.2 s, and the membrane has the boot keys too
void inputBegin(fabgl::PS2Controller & ps2, BoardInfo const & board);
// When a keyboard answered on port 0 in that task (esp_timer, ms), 0 if none did yet
int64_t inputPort0At();
// Waits until port 0 has been asked: what is there is known from then on
void inputSettle();
// Listens on port 1 too, if the board has it free (ps2_port2 in loader.ini, known later). After classifyBoard(): its
// pins depend on the board
void inputStartPort1(BoardInfo const & board);
// Stops the PS/2 coprocessor (the ULP program of FabGL) and gives its pins back as they are at power
// on, before another firmware starts: a restart of the CPU leaves both running otherwise.
void inputStop();

// Pads seen so far: bit 0 pad 1, bit 1 pad 2
int inputPads();
// What they are: the PadType of pad 1 in bits 0-3, of pad 2 in bits 4-7 (the source of the last button)
int inputPadTypes();
// Ports where a joystick was seen: bit 0 port 0, bit 1 port 1
int inputPadPorts();
// Ports with a PS/2 mouse: bit 0 port 0, bit 1 port 1. The emulators take one as their second PS/2
// device (swapsettings.cpp). Port 1 is known once it started; port 0 after inputCheckMouse
int inputMousePorts();
// Whether a PS/2 keyboard is on that port
bool inputPortKeyboard(int port);
// Whether a joystick or a mouse was seen on port 1: its pins (GPIO 26 and 27; 2 and 27 on the RobGo-RG+) are not free
inline bool inputPort1Used() { return ((inputPadPorts() | inputMousePorts()) & 2) != 0; }
// Whether what answered on port 0 is a mouse; once, after the boot keys (asking a keyboard what it is
// could make it forget the keys held). True when it is one: it is no longer taken for a keyboard.
// From then on the ports are asked now and then what is there: keyboards and mice come and go
// (inputMousePorts, inputKeyboard), and one where a DB9 adapter was takes away its joysticks.
bool inputCheckMouse();
// A Bluetooth pad (0 or 1) went: it is no longer among the pads seen
void inputPadGone(int pad);
// A PS/2 keyboard is there: it answered its reset at start-up, or one of its keys arrived since
bool inputKeyboard();
// The last key came from a joystick (true) or from a keyboard: the screens name its keys
bool inputPadLast();
// A keyboard that does not go through the PS/2 ports (the ZX membrane) was used
void inputKeyboardUsed();

// A source other than PS/2 (Bluetooth) reports a button of pad 0 or 1
void inputPadButton(int pad, PadButton b, bool down);
// The screen shown: the buttons of the pads do what they do there (pad.h); set by the menu and the WiFi
// mode while they wait for a key, PADSCREEN_OTHER by the screens they open
void inputPadScreen(PadScreen screen);
// What a Bluetooth pad (0 or 1) is, by its brand: before its buttons
void inputPadBrand(int pad, PadKind kind);
// What sent the last button: a DB9 joystick or a Bluetooth pad (the texts name its buttons)
PadKind inputPadKind();
// What the next screenshot of a pad was asked by, for the log (the raw buttons of a Bluetooth pad)
void inputPadFrom(int pad, const char * from);
// A Bluetooth keyboard sent a report (hid.h): its keys go to the screens as those of a PS/2 one;
// count 0 lets every key go
void inputHidKeys(uint8_t modifiers, const uint8_t * keys, int count);
