// Releases of a GitHub repository, read from the JSON of GET /repos/<owner>/<repo>/releases as it
// arrives, a piece at a time: the answer can be bigger than the memory left (release notes).
// Only the fields the loader uses are kept. Plain C++, tested on the PC (tests/).
#pragma once
#include <functional>
#include <stdint.h>
#include <string>
#include <vector>

struct ReleaseAsset {
  std::string name;
  uint32_t size = 0;
  std::string sha256;  // hex, from "digest": "sha256:..."; empty for older releases
};

struct Release {
  std::string tag;
  std::string published;  // date, "2026-03-01"
  bool prerelease = false, draft = false;
  std::vector<ReleaseAsset> assets;
};

// Whether the loader can use a file of a release, by its name
typedef std::function<bool(std::string const & name)> AssetFilter;

class ReleaseParser {
public:
  // A release can have hundreds of files (one for each system and architecture): only those that `keep` takes stay
  // in memory, and no more than MOST_ASSETS in all, the ones of the newest releases
  static constexpr int MOST_RELEASES = 30, MOST_ASSETS = 60;
  explicit ReleaseParser(AssetFilter keep = nullptr) : keep(std::move(keep)) {}
  void feed(const char * data, size_t length);
  bool ok() const { return !failed && depth == 0 && started; }  // a whole array was read
  std::vector<Release> releases;

private:
  void value(std::string const & text, bool isString);  // a scalar at the current place
  void open(char c);
  void close();
  // Where the parser is: the containers open, and one bit for each that says if it is an array. An answer of GitHub
  // has 5 levels; one with more than MOST_DEPTH is not an answer of GitHub
  static constexpr int MOST_DEPTH = 32;
  bool inArray() const { return depth && (arrays >> (depth - 1) & 1); }
  uint32_t arrays = 0;
  int depth = 0;
  bool inAssets = false;  // inside "assets" of a release
  bool skipping = false;  // a release past MOST_RELEASES
  int assets = 0;         // kept so far
  AssetFilter keep;
  bool started = false, failed = false;
  // Token being read
  enum { IDLE, STRING, ESCAPE, UNICODE, SCALAR } state = IDLE;
  std::string token;
  int unicodeLeft = 0;
  unsigned unicode = 0;
  std::string key;         // last key read in the current object
  bool expectKey = false;  // in an object, before the ':'
};
