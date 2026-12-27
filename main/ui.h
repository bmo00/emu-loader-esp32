// Screens of the loader. tools/preview.js mirrors this layout.
#pragma once
#include <string>
#include <vector>

#include "catalog.h"
#include "config.h"
#include "layout.h"
#include "screen.h"
#include "swap.h"

class Ui : public Screen, public SwapUi {
public:
  void help();
  void credits();                // thanks demo, until a key is pressed
  void countdown(int seconds);   // the auto boot countdown, or "Select an emulator" when 0
  void versionArrows(int lit);   // lit: 2 up, 3 down (white), -1 none
  void scanScreen(int seconds);  // "can you see this?" screen of the mode search
  // Asks to keep the current video mode; false on ESC or after a timeout
  bool confirmVideoMode();
  void yesNoLine();
  int chooseVideo();  // list of video modes; -1 if cancelled
  // Language, checkboxes and values of loader.ini; changes them in place (the picture moves at once)
  void options(Config & c);
  void firstLanguage(Config & c);  // the first start: the language, by its flag
  // Bluetooth devices (bt.h): pair one, those paired and forget one; from the options or with B. It is
  // turned on and off in the options
  void bluetooth();
  void info(struct BoardInfo const & board, int emulators, int versions);  // with I (info.cpp)
  // The custom ROMs of ESPectrum (customrom.h): one per place, chosen on the card; from the options or
  // with R
  void customRoms();
  // The slots of the flash (swap.h), with S or from the options. chosen: the version of the menu, which can
  // be flashed in the slot pointed at; nullptr if none. True to boot `id`, in `slot` if it is not -1
  bool slots(std::vector<Emulator> const & list, Version const * chosen, std::string & id, int & slot);
  int answerWithin = 0;              // ms to answer a question, then it is no; 0: no limit
  bool openSlots = false;            // chosen in the options: the menu opens them
  std::vector<std::string> flashed;  // the versions that start without flashing (ids)
  bool onVersions = false;           // the list (MENU_LIST): the arrows are on the versions, not on the emulators
  void loadImages(std::vector<Emulator> const & list);
  void message(Str s);
  void opening();  // the bar of the menu alone, while the card is read
  // Screen saver: the name of the loader moving over the background until a key (the key does nothing else)
  void screensaver(bool (*wake)());  // until a key, or wake()
  // full: whole screen; otherwise only what changed (cards, version box), without clearing
  void menu(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel, std::string const & loaded,
            int countdown, bool full = true);
  // One step of what scrolls: the computers on the selected card and the name of the version, if it does
  // not fit; called often
  void scroll();
  void error(Failure const & f);

  void step(Str s, std::string const & detail = "") override;
  const char * translate(Str s) override { return tr(s); }
  void progress(int percent) override;
  bool confirmCopy(std::string const & fromId) override;
  bool confirm(Str question) override;
  bool confirmReplace(std::vector<std::string> const & names) override;
  void notice(Str s) override;

  Filter filter = FILTER_ALL;
  bool videoSync = true;  // checkbox of the video screen
  bool verify = true;     // show fingerprint checks
  // the cards and the minimal view: card top and height, version box top and height, rows of the
  // logo, the system, the models and the count inside a card, and the two lines of the box
  struct CardsGeometry {
    int cardY, cardH, boxY, boxH, artDy, systemDy, modelsDy, countDy, line1, line2;
  };
  CardsGeometry cardsGeometry() const;
  int layout = 0;      // MenuLayout (themes.h): how the menu shows the emulators (menu=)
  std::string pinned;  // version shown whatever the filter says (default= in loader.ini)

private:
  void chooseRom(int slot);  // the explorer of the card
  bool yesNo();
  void icon(int x, int y, int kind, RGB888 color);
  int cardKey[3] = { -1, -1, -1 };                 // what each card slot shows, to redraw only changes
  int tableKey = -1;                               // the list: the emulator and filter its table of versions shows
  int rowKey[7] = { -1, -1, -1, -1, -1, -1, -1 };  // and what each of its rows shows
  std::string models;                              // scroller of the selected card: its text, x of the card
  int modelsX = -1;
  int64_t modelsStart = 0;  // ms when they started scrolling
  // The name of the selected version when it does not fit in its line: its text (empty: it fits), where,
  // its width in letters, its font and its colours. Also the selected row of the custom ROMs
  struct LongName {
    std::string text;
    int x, y, chars;
    bool small;
    RGB888 color, background;
  } name = {};
  int64_t nameStart = 0;  // ms when it was selected
  void scrollModels();
  void scrollName();
  void longName(LongName const & n);
  // The next key, with the long name of the screen moving until it comes
  fabgl::VirtualKey keyWhileScrolling(bool * down);
  // The name of a ROM in its row, in `chars` letters: the selected one scrolls if it does not fit, the
  // others lose their middle
  void romName(int x, int y, int chars, std::string const & file, RGB888 color, bool selected);
  int barDrawn = -1;                                     // progress bar (Screen::bar)
  int subtitle = -1;                                     // countdown shown in place of the subtitle (0: the subtitle)
  int filterX = -1, filterChars_ = 0, filterShown = -1;  // the filter cell of the grid
  bool arrowsShown = false;                              // the version box has arrows (more than one version)
  void keysGrid();
  ListColumn column() const {
    return layout != MENU_LIST ? COLUMN_NONE : onVersions ? COLUMN_VERSIONS : COLUMN_EMULATORS;
  }
  int columnShown = -1;  // the column the keys of the grid are for
  void filterCell();
  void scrollBar(int x, int y, int h, int shown, int at, int count);
  void menuList(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel, std::string const & loaded);
  bool cardsFrame = false;  // the cards: their subtitle and version box still to draw
  void menuCards(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel, std::string const & loaded);
  void positionBar(int at, int count);
  void menuCarousel(std::vector<Emulator> const & list, std::vector<int> const & ver, int sel,
                    std::string const & loaded);
  enum Held { ON_CARD, FLASHED, LOADED };  // where a version is: "flashed" and "loaded" in the menu
  Held held(Version const & v, std::string const & loaded) const;
  void versionRow(int x0, int y, int w, Version const & v, bool on, Held where, bool marks = true, bool lit = true);
  void versionLine(int x0, int y, int chars, Emulator const & e, Version const & v, int at, int count);
  void versionDetail(int x, int y, int chars, Emulator const & e, Version const & v, int at, int count,
                     std::string const & loaded);

  Image flags[LANG_COUNT];
  struct Art {              // the logo of an emulator
    std::string key, data;  // data: the one of the card (logos.h)
    Image image;
    bool read = false;
  };
  std::vector<Art> art;      // one per emulator
  std::vector<int> artRead;  // the ones in memory
  Image const & logo(int n);
};
