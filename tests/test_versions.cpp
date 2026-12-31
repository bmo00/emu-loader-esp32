// The versions published: the answers of GitHub, what is offered and the downloads.
#include <algorithm>
#include <string.h>
#include <string>
#include <vector>

#include "catalog.h"
#include "files.h"
#include "fingerprint.h"
#include "layout.h"
#include "manifest.h"
#include "offers.h"
#include "ratelimit.h"
#include "releases.h"
#include "resume.h"
#include "test.h"
#include "versions.h"

void testReleases() {
  // the parts of a GitHub answer that matter, with others around that use the same keys
  std::string json = R"([
    {"url":"https://api.github.com/x","tag_name":"v1.5.0-rc1","name":"ignored \"quoted\" \u00e9",
     "author":{"name":"someone","size":3},"draft":false,"prerelease":true,"published_at":"2026-03-01T11:30:05Z",
     "assets":[{"url":"u","name":"ESPectrum.1.5.0.bin","uploader":{"name":"bot"},"size":1878064,
                "digest":"sha256:2a42cf5d","browser_download_url":"https://github.com/o/r/releases/download/v1.5.0-rc1/ESPectrum.1.5.0.bin"},
               {"name":"firmware.upg","size":12,"digest":null,"browser_download_url":"https://x/f.upg"}],
     "body":"notes with [brackets] and {braces}, \n escaped"},
    {"tag_name":"0.84.1","prerelease":false,"draft":true,"assets":[]}
  ])";
  for (size_t piece : { (size_t)1, (size_t)7, json.size() }) {
    ReleaseParser p;
    for (size_t i = 0; i < json.size(); i += piece) p.feed(json.data() + i, std::min(piece, json.size() - i));
    CHECK(p.ok() && p.releases.size() == 2);
    if (p.releases.size() != 2) continue;
    Release const & r = p.releases[0];
    CHECK(r.tag == "v1.5.0-rc1" && r.prerelease && !r.draft && r.assets.size() == 2 && r.published == "2026-03-01");
    if (r.assets.size() == 2) {
      CHECK(r.assets[0].name == "ESPectrum.1.5.0.bin" && r.assets[0].size == 1878064 &&
            r.assets[0].sha256 == "2a42cf5d");
      CHECK(r.assets[1].name == "firmware.upg" && r.assets[1].sha256.empty());
    }
    CHECK(p.releases[1].tag == "0.84.1" && p.releases[1].draft && p.releases[1].assets.empty());
  }

  // a release with files for everything: only those that serve stay, and never more than MOST_ASSETS
  std::string many = "[";
  for (int r = 0; r < 40; ++r) {
    many += std::string(r ? "," : "") + "{\"tag_name\":\"v" + std::to_string(99 - r) + "\",\"assets\":[";
    for (int a = 0; a < 300; ++a)
      many += std::string(a ? "," : "") + "{\"uploader\":{\"name\":\"ESPectrum\"},\"size\":7,\"name\":\"" +
              (a % 100 == 0 ? "ESPectrum." : "tool-linux-") + std::to_string(a) + ".bin\"}";
    many += "]}";
  }
  many += "]";
  ReleaseParser some([](std::string const & name) { return offersAsset(TARGET_ESPECTRUM, name); });
  some.feed(many.data(), many.size());
  CHECK(some.ok() && some.releases.size() == ReleaseParser::MOST_RELEASES && some.releases[0].tag == "v99");
  size_t kept = 0;
  for (auto const & r : some.releases) kept += r.assets.size();
  CHECK(kept == ReleaseParser::MOST_ASSETS && some.releases[0].assets.size() == 3);
  if (some.releases[0].assets.size() == 3)
    CHECK(some.releases[0].assets[1].name == "ESPectrum.100.bin" && some.releases[0].assets[1].size == 7);
  CHECK(some.releases.back().assets.empty());
  // containers without end inside others
  ReleaseParser deep;
  std::string levels(100000, '[');
  deep.feed(levels.data(), levels.size());
  CHECK(!deep.ok());
  ReleaseParser inside;
  levels = "[{\"tag_name\":\"v1\",\"x\":" + std::string(28, '[') + std::string(28, ']') + ",\"draft\":true}]";
  inside.feed(levels.data(), levels.size());
  CHECK(inside.ok() && inside.releases.size() == 1 && inside.releases[0].draft);

  ReleaseParser bad;
  bad.feed("{\"message\":\"Not Found\"}", 25);  // an error answer is an object
  CHECK(!bad.ok());
}

void testRateLimit() {
  const uint32_t NOW = 1800000000;
  auto answer = [&](std::initializer_list<const char *> headers, int status) {
    RateLimit l;
    for (auto h = headers.begin(); h != headers.end(); h += 2) l.header(h[0], h[1]);
    uint32_t until = l.until(status, NOW);
    return until ? (int)(until - NOW) : 0;
  };
  // what GitHub answers without quota, and with the last question of it
  CHECK(answer({ "X-RateLimit-Remaining", "0", "X-RateLimit-Reset", "1800002520" }, 403) == 2520);
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1800000100" }, 200) == 100);
  CHECK(answer({ "x-ratelimit-remaining", "12", "x-ratelimit-reset", "1800002520" }, 200) == 0);
  // another 403, and too many questions in a moment
  CHECK(answer({ "x-ratelimit-remaining", "12", "x-ratelimit-reset", "1800002520" }, 403) == 0 && answer({}, 403) == 0);
  CHECK(answer({ "x-ratelimit-remaining", "12", "Retry-After", "90" }, 403) == 90 && answer({}, 429) == 60);
  CHECK(answer({ "Retry-After", "90" }, 200) == 0);
  // a reset that has passed, or a clock that is wrong: never more than an hour
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1799999000" }, 403) == 60);
  CHECK(answer({ "x-ratelimit-remaining", "0", "x-ratelimit-reset", "1900000000" }, 403) == 3600);
  CHECK(RateLimit::minutes(NOW + 61, NOW) == 2 && RateLimit::minutes(NOW + 60, NOW) == 1);
  CHECK(RateLimit::minutes(NOW, NOW) == 0 && RateLimit::minutes(0, NOW) == 0);

  // the sources of an emulator told as one
  auto together = [](std::initializer_list<StepState> all, bool found) {
    bool has[4] = {};
    for (StepState s : all) has[s] = true;
    return stepsTogether(has, found);
  };
  CHECK(together({ STEP_DONE, STEP_DONE }, false) == STEP_DONE && together({ STEP_WAITING }, false) == STEP_WAITING);
  CHECK(together({ STEP_FAILED, STEP_WAITING }, false) == STEP_WORKING);
  CHECK(together({ STEP_DONE, STEP_WAITING }, true) == STEP_WORKING);
  CHECK(together({ STEP_FAILED, STEP_WORKING }, true) == STEP_WORKING);
  CHECK(together({ STEP_FAILED, STEP_DONE }, true) == STEP_DONE);
  CHECK(together({ STEP_FAILED, STEP_DONE }, false) == STEP_FAILED);
}

void testResume() {
  uint32_t first = 0, total = 0;
  CHECK(parseContentRange("bytes 1000-1079071/1079072", first, total) && first == 1000 && total == 1079072);
  for (const char * bad : { "", "bytes */233", "bytes 5-4/10", "bytes 5-10/10", "bytes 5-9/*", "items 1-2/3" })
    CHECK(!parseContentRange(bad, first, total));
  // the end of an answer: with its length, in pieces, and one that nobody says where it ends
  CHECK(cutAt(100, 100, true).empty() && cutAt(100, 0, true).empty());
  CHECK(cutAt(90, 100, false) == "cut at 90 of 100" && cutAt(90, 100, true) == "cut at 90 of 100");
  CHECK(cutAt(90, 0, false) == "cut at 90" && worthRetry(cutAt(90, 0, false), 200));
  CHECK(!worthRetry("size 90, not 100", 200));
  CHECK(worthRetry("cut at 8214 of 1441216", 200) && worthRetry("connect 0x7002 (hop 1)", 0) &&
        worthRetry("read", 206));
  CHECK(worthRetry("HTTP -1", -1) && worthRetry("HTTP 503", 503) && worthRetry("not resumed at 5, HTTP 200", 200));
  CHECK(!worthRetry("HTTP 404", 404) && !worthRetry("stopped", 200) && !worthRetry("redirected nowhere", 302));
  // nothing comes: longer waits each time, and it gives up
  Retries none;
  for (int ms : { 1000, 2000, 4000, 8000, 15000, 15000 }) CHECK(none.wait(0, 0) == ms);
  CHECK(none.wait(0, 0) == -1 && none.count == Retries::MOST);
  // something comes each time: it goes on, until it takes too long
  Retries slow;
  for (uint32_t i = 1; i <= 20; ++i) CHECK(slow.wait(i * Retries::PROGRESS, i * 1000) == 1000);
  CHECK(slow.wait(21 * Retries::PROGRESS, Retries::LONGEST) == -1 && slow.count == 20);
  // a server that never gives the rest: the same bytes once more are not progress
  Retries again;
  int tries = 0;
  while (tries < 100 && again.wait(tries % 2 ? 0 : 500000, 0) >= 0) ++tries;
  CHECK(tries == Retries::MOST);
}

void testOffers() {
  CHECK(compareVersions("1.2", "1.2.0") == 0 && compareVersions("1.2.0-beta1", "1.2") < 0 &&
        !releaseBefore("1.2", "1.2.0"));
  CHECK(compareVersions("1.1.2-arcade", "1.1.2") == 0 && compareVersions("1.1.2-arcade-rc1", "1.1.2") < 0);
  CHECK(compareVersions("v1.4.15", "1.4.11") > 0 && compareVersions("1.2.0-beta1", "1.2.0") < 0);
  // prereleases of a release candidate (Patreon, 2023), builds named by date, and versions such as 1.0.4
  CHECK(compareVersions("1.0rc2.pr1", "1.0rc2") < 0 && compareVersions("1.0rc2.pr3", "1.0rc2.pr1.hotfix1") > 0 &&
        compareVersions("1.0rc2.pr3.hotfix1", "1.0rc2.pr3") > 0 && compareVersions("1.0rc2", "1.0rc3.pr1") < 0 &&
        compareVersions("1.0rc3.pr4", "1.0rc3") < 0);
  CHECK(compareVersions("1.0pr1.231027", "1.0pr1") > 0 && compareVersions("1.0pr1.231212.2", "1.0pr1.231212") > 0 &&
        compareVersions("1.0.0.240112", "1.0") > 0 && compareVersions("1.0.0.240112", "1.0.4") < 0 &&
        compareVersions("1.0.7", "1.1") < 0 && compareVersions("1.4.pr6.11", "1.4.pr6") > 0 &&
        compareVersions("1.4.pr6.12", "1.4.pr6.11") > 0);
  CHECK(compareVersions("1.2.0-beta2", "1.2.0-beta1") > 0 && compareVersions("v1.1.0", "1.1.0") == 0);
  CHECK(versionOfAsset("ESPectrum.1.4.15.bin", "espectrum") == "1.4.15" &&
        versionOfAsset("CPCESP-1.0.zip", "cpcesp") == "1.0");
  CHECK(versionOfAsset("other.bin", "cpcesp") == "other" &&
        versionOfAsset("ESPectrum1.0rc1.hotfix1.bin", "espectrum") == "1.0rc1.hotfix1");

  auto release = [](const char * tag, bool pre, std::vector<std::string> names) {
    Release r;
    r.tag = tag;
    r.prerelease = pre;
    for (auto const & n : names) {
      ReleaseAsset a;
      a.name = n;
      a.size = 1;
      r.assets.push_back(a);
    }
    return r;
  };
  Installed have;
  have.loader = "1.4.0";
  have.files[TARGET_ESPECTRUM].insert("espectrum.1.4.11.bin");
  // one file per version, loader-<version>.bin; the files of the versions with two apps (before
  // 1.4.0: loader-update-, network-) and the full image are for another partition table or for USB
  std::vector<Release> mine = {
    release("v1.5.0-beta1", true, { "loader-1.5.0-beta1.bin", "loader-full-1.5.0-beta1.bin", "sd.zip" }),
    release("v1.4.0", false, { "loader-full-1.4.0.bin", "loader-1.4.0.bin" }),
    release("v1.3.1", false, { "loader-full-1.3.1.bin", "loader-update-1.3.1.bin", "network-1.3.1.bin" })
  };
  std::vector<Offer> o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, false, have);
  if (!o.empty()) {
    std::string packed;
    Offer back;
    packOffer(o[0], packed);
    CHECK(unpackOffer(packed, back) && offerUrl(back) == offerUrl(o[0]) && back.sha256 == o[0].sha256);
    CHECK(back.size == o[0].size && back.state == o[0].state && back.file == o[0].file);
    packed.resize(packed.size() - 1);
    CHECK(!unpackOffer(packed, back));
  }
  CHECK(o.size() == 1 && o[0].target == TARGET_LOADER && o[0].version == "1.4.0" && o[0].state == OFFER_INSTALLED);
  o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, true, have);
  CHECK(o.size() == 2 && o[0].version == "1.5.0-beta1" && o[0].state == OFFER_NEW && o[0].prerelease &&
        o[1].state == OFFER_INSTALLED);
  have.loader = "1.5.0";
  o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, true, have);
  CHECK(o.size() == 2 && o[0].state == OFFER_OLDER && o[1].state == OFFER_OLDER);
  std::vector<Release> zx = { release("v1.4.15", false, { "ESPectrum.1.4.15.bin", "firmware.upg", "firmware.bin" }),
                              release("v1.4.11", false, { "ESPectrum.1.4.11.bin", "firmware.upg" }) };
  zx[1].draft = true;
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, zx, false, have);
  CHECK(o.size() == 1 && o[0].version == "1.4.15" && o[0].state == OFFER_NEW && o[0].asset == "ESPectrum.1.4.15.bin");
  CHECK(o.size() == 1 &&
        offerUrl(o[0]) == "https://github.com/EremusOne/ESPectrum/releases/download/v1.4.15/ESPectrum.1.4.15.bin");
  zx[1].draft = false;
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, zx, false, have);
  CHECK(o.size() == 2 && o[1].state == OFFER_ON_CARD);

  // what is new: only what is more modern than the most modern version of the card
  std::vector<Release> many = { release("v1.5", false, { "ESPectrum.1.5.bin" }),
                                release("v1.5rc6", false, { "ESPectrum.1.5.rc6.bin" }),
                                release("v1.4.15", false, { "ESPectrum.1.4.15.bin" }),
                                release("v1.4.11", false, { "ESPectrum.1.4.11.bin" }),
                                release("v1.0", false, { "ESPectrum.1.0.bin" }) };
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, many, false, have);
  CHECK(o.size() == 5 && o[3].state == OFFER_ON_CARD);
  keepNewer(o, "1.4.15");  // a file of the card that is not offered under that name
  CHECK(o[0].state == OFFER_NEW && o[1].state == OFFER_NEW && o[2].state == OFFER_OLDER);
  CHECK(o[3].state == OFFER_ON_CARD && o[4].state == OFFER_OLDER);
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, many, false, have);
  keepNewer(o, "1.5");
  CHECK(o[0].state == OFFER_OLDER && o[1].state == OFFER_OLDER && o[4].state == OFFER_OLDER);
  // none on the card: the most modern one alone
  Installed none;
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, many, false, none);
  keepNewer(o, "");
  CHECK(o[0].state == OFFER_NEW && o[1].state == OFFER_OLDER && o[3].state == OFFER_OLDER && o[4].state == OFFER_OLDER);
  // offered by GitHub and by the web installer: new once, the one of the installer
  o = offersOf("EremusOne/ESPectrum", TARGET_ESPECTRUM, many, false, none);
  Offer web = o[0];
  web.url = "https://example.com/ESPectrum-1.5.bin";
  o.push_back(web);
  o.push_back(o[1]);
  newOnce(o);
  CHECK(o[0].state == OFFER_SAME && o[5].state == OFFER_NEW && o[1].state == OFFER_NEW && o[6].state == OFFER_SAME);
  // the loader is told against the one running, not here
  o = offersOf("bmo00/emu-loader-esp32", TARGET_LOADER, mine, true, have);
  keepNewer(o, "9.9");
  CHECK(o.size() == 2 && o[0].state == OFFER_OLDER && o[1].state == OFFER_OLDER);
  CHECK(versionOnCard(TARGET_ESPECTRUM, "ESPectrum.1.4.15.bin") == "1.4.15");
  CHECK(versionOnCard(TARGET_ESPECTRUM, "espectrum-1.5.rc6.bin") == "1.5.rc6");
  CHECK(versionOnCard(TARGET_ESPECTRUM, "ESPectrum.bin").empty() &&
        versionOnCard(TARGET_ESPECTRUM, "mine.bin").empty());
  CHECK(versionOnCard(TARGET_ESPECTRUM, "ESPectrum.1.5.zip").empty() &&
        versionOnCard(TARGET_LOADER, "loader-1.bin").empty());

  // a web installer: the manifest of its Install button (ESP Web Tools)
  WebManifest m;
  const std::string MANIFEST = "https://example.com/firmware/espectrum/manifest.json";
  CHECK(parseManifest("{\n  \"name\": \"ESPectrum\",\n  \"version\": \"1.5\",\n  \"new_install_improv_wait_time\": 0,\n"
                      "  \"builds\": [ { \"chipFamily\": \"ESP32\",\n"
                      "    \"parts\": [ { \"path\": \"ESPectrum-1.5.bin?via=flasher\", \"offset\": 0 } ] } ]\n}",
                      m) &&
        m.name == "ESPectrum" && m.version == "1.5" && m.path == "ESPectrum-1.5.bin?via=flasher" && m.offset == 0);
  CHECK(manifestFileUrl(MANIFEST, m.path) == "https://example.com/firmware/espectrum/ESPectrum-1.5.bin");
  CHECK(manifestFileUrl(MANIFEST, "/bin/a.bin") == "https://example.com/bin/a.bin" &&
        manifestFileUrl(MANIFEST, "https://cdn.example.org/a.bin#x") == "https://cdn.example.org/a.bin" &&
        manifestFileUrl("https://example.com", "a.bin") == "https://example.com/a.bin");
  // several parts: the app; another chip only: nothing; not JSON or no version: nothing
  CHECK(parseManifest("{\"version\":\"v2\",\"builds\":[{\"chipFamily\":\"ESP32-S3\",\"parts\":[{\"path\":\"s3.bin\","
                      "\"offset\":0}]},{\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"boot.bin\",\"offset\":4096},"
                      "{\"path\":\"app.bin\",\"offset\":65536}]}]}",
                      m) &&
        m.path == "app.bin" && m.offset == 0x10000);
  CHECK(!parseManifest("{\"version\":\"1\",\"builds\":[{\"chipFamily\":\"ESP32-C3\",\"parts\":[{\"path\":\"c3.bin\","
                       "\"offset\":0}]}]}",
                       m) &&
        !parseManifest("<html>404</html>", m) && !parseManifest("{\"builds\":[]}", m) &&
        !parseManifest("{\"version\":\"1\",\"builds\":[", m));
  CHECK(parseManifest("{\"version\":\"v1.5\",\"builds\":[{\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"x.bin\","
                      "\"offset\":0}]}]}",
                      m));
  {
    // whatever else it has is not kept, and what is used has an end
    std::string much = "{\"version\":\"1.6\",\"other\":[0";
    for (int i = 0; i < 3000; ++i) much += ",0";
    const std::string build = "],\"builds\":[{\"x\":{\"path\":1},\"chipFamily\":\"ESP32\",\"parts\":[{\"path\":\"";
    const std::string end = "\",\"offset\":0}]}]}";
    WebManifest w;
    CHECK(parseManifest(much + build + "y.bin" + end, w) && w.version == "1.6" && w.path == "y.bin");
    CHECK(!parseManifest(much + build + std::string(2000, 'y') + end, w));
  }
  o = offersOfManifest(MANIFEST, TARGET_ESPECTRUM, m, have);
  CHECK(o.size() == 1 && o[0].version == "1.5" && o[0].file == "ESPectrum.1.5.bin" && o[0].asset == "x.bin" &&
        o[0].state == OFFER_NEW && offerUrl(o[0]) == "https://example.com/firmware/espectrum/x.bin");
  have.files[TARGET_ESPECTRUM].insert("espectrum.1.5.bin");
  CHECK(offersOfManifest(MANIFEST, TARGET_ESPECTRUM, m, have)[0].state == OFFER_ON_CARD);
  CHECK(offersOfManifest(MANIFEST, TARGET_LOADER, m, have).empty());
  // a version with a space takes the name of the file names: the copy on the card is found
  m.version = "0.1 alpha";
  have.files[TARGET_MSPX].insert("mspx.0.1.alpha.bin");
  o = offersOfManifest(MANIFEST, TARGET_MSPX, m, have);
  CHECK(o.size() == 1 && o[0].version == "0.1.alpha" && o[0].file == "MSPX.0.1.alpha.bin" &&
        o[0].state == OFFER_ON_CARD);
}
