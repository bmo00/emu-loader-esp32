// The texts the firmware holds packed (tools/pack_texts.py) against the ones written in the tables.
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "i18n.h"
#include "net_i18n.h"
#include "test.h"

// the tables as they are written, which the firmware does not compile
namespace plain {
#define TEXTS_PLAIN
#include "../main/common/i18n.cpp"
#include "../main/net/net_i18n.cpp"
#undef TEXTS_PLAIN
}  // namespace plain

void testPackedTexts() {
  int bad = 0;
  size_t longest = 0;
  auto same = [&](const char * what, int n, Lang l, const char * packed, const char * written) {
    longest = std::max(longest, strlen(written));
    if (!strcmp(packed, written)) return;
    printf("  %s %d [%s]: \"%s\" is not \"%s\"\n", what, n, LANG_CODE[l], packed, written);
    ++bad;
  };
  for (int li = 0; li < LANG_COUNT; ++li) {
    Lang l = (Lang)li;
    for (int s = 0; s < S_COUNT; ++s) same("text", s, l, textOf((Str)s, l), plain::textOf((Str)s, l));
    for (int s = 0; s < N_COUNT; ++s) same("WiFi text", s, l, netTextOf((NStr)s, l), plain::netTextOf((NStr)s, l));
  }
  CHECK(bad == 0);
  CHECK(longest > 100);
  // a text is still there after others were asked for: as many as a screen puts together
  std::vector<const char *> kept;
  std::vector<std::string> copies;
  for (int s = 0; s < 6; ++s) {
    kept.push_back(textOf((Str)(S_COUNT - 1 - s), LANG_FR));
    copies.push_back(kept.back());
  }
  for (int s = 0; s < 6; ++s) CHECK(copies[s] == kept[s]);
  // and asking for many, more than the room for them, breaks none
  for (int round = 0; round < 3; ++round)
    for (int s = 0; s < S_COUNT; ++s) CHECK(!strcmp(textOf((Str)s, LANG_IT), plain::textOf((Str)s, LANG_IT)));
}
