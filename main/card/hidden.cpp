#include "hidden.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

std::vector<std::string> hiddenIds() {
  std::vector<std::string> ids;
  FILE * f = fopen(HIDDEN_FILE, "rb");
  if (!f) return ids;
  char line[256];
  while (fgets(line, sizeof(line), f)) {
    size_t n = strcspn(line, "\r\n");
    if (n) ids.push_back(std::string(line, n));
  }
  fclose(f);
  return ids;
}

bool setHidden(std::string const & id, bool hidden) {
  if (id.empty() || id.size() > 250 || id.find_first_of("\r\n") != std::string::npos) return false;
  std::vector<std::string> ids = hiddenIds();
  auto it = std::find(ids.begin(), ids.end(), id);
  if (hidden == (it != ids.end())) return true;
  if (hidden)
    ids.push_back(id);
  else
    ids.erase(it);
  if (ids.empty()) return remove(HIDDEN_FILE) == 0;
  mkdir(LOADER_DIR, 0777);
  FILE * f = fopen(HIDDEN_FILE, "wb");
  if (!f) return false;
  bool ok = true;
  for (auto const & i : ids) ok = fprintf(f, "%s\n", i.c_str()) > 0 && ok;
  return fclose(f) == 0 && ok;
}

int markHidden(std::vector<Emulator> const & list) {
  std::vector<std::string> ids = hiddenIds();
  int count = 0;
  for (auto const & e : list)
    for (auto const & v : e.versions) {
      v.hidden = std::find(ids.begin(), ids.end(), v.id) != ids.end();
      count += v.hidden;
    }
  return count;
}
