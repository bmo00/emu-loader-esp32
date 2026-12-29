// The files of the card in the WiFi mode, the zips and how the card is read.
#include <algorithm>
#include <memory>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "binfile.h"
#include "cardfile.h"
#include "catalog.h"
#include "fatfree.h"
#include "fatsweep.h"
#include "files.h"
#include "flashsync.h"
#include "layout.h"
#include "sha256.h"
#include "store.h"
#include "test.h"
#include "zipedit.h"

// The card read without stdio (cardfile.h)
void testCardFile() {
  std::string path = SD_ROOT "/cardfile.bin", data(10000, 0);
  for (size_t i = 0; i < data.size(); ++i) data[i] = (char)(i * 31 + i / 256);
  write(path, data);
  CardFile f(path);
  std::string got(4096, 0);
  CHECK(f.isOpen() && f.size() == 10000);
  CHECK(f.read(0, &got[0], 4096) && data.compare(0, 4096, got) == 0);
  CHECK(f.read(4096, &got[0], 4096) && data.compare(4096, 4096, got) == 0);  // on from there
  CHECK(!f.read(8192, &got[0], 4096) && f.readSome(8192, &got[0], 4096) == 1808);
  CHECK(f.readSome(10000, &got[0], 4096) == 0);
  CHECK(f.read(100, &got[0], 50) && data.compare(100, 50, got, 0, 50) == 0);  // back
  CHECK(f.size() == 10000 && f.read(150, &got[0], 50) && data.compare(150, 50, got, 0, 50) == 0);
  CHECK(!f.open(SD_ROOT "/nothing.bin") && !f.isOpen() && f.size() == -1 && f.readSome(0, &got[0], 1) == -1);
  // written over the longer file that was there
  CardWriter w(path);
  CHECK(w.isOpen() && w.write(data.data(), 4096) && w.write(data.data() + 4096, 904));
  CHECK(w.close() && w.close() && read(path) == data.substr(0, 5000));
  CHECK(!w.write(data.data(), 1) && !w.close());
  CardWriter none(SD_ROOT "/nothing/file.bin");
  CHECK(!none.isOpen() && !none.write(data.data(), 1) && !none.close());
  remove(path.c_str());
}

static bool zipEntries(std::string const & zip, std::vector<ZipEntry> & entries) {
  entries.clear();
  ZipDir dir;
  if (!dir.open(zip)) return false;
  for (ZipEntry e; dir.next(e);) entries.push_back(e);
  return dir.whole();
}

void testZip() {
  std::string dir = ZIPS, data = read(dir + "/image.bin"), other = read(dir + "/other.bin");
  std::vector<ZipEntry> entries;
  CHECK(!zipEntries(dir + "/broken.zip", entries) && !zipEntries(dir + "/missing.zip", entries));
  CHECK(zipEntries(dir + "/deflated.zip", entries) && entries.size() == 3);
  CHECK(entries[1].name == "1.0/MSPX.0.30.alpha.bin" && entries[1].method == 8 && zipSupported(entries[1]));
  CHECK(zipEntries(dir + "/encrypted.zip", entries) && entries.size() == 1 && !zipSupported(entries[0]));

  // the same bytes as the original, read in order, skipping ahead and going back
  for (const char * zip : { "stored.zip", "deflated.zip" }) {
    BinFile f;
    std::string entry = std::string(zip) == "stored.zip" ? "image.bin" : "1.0/MSPX.0.30.alpha.bin";
    CHECK(f.open(dir + "/" + zip, entry) && f.size() == data.size());
    std::string got(data.size(), '\0');
    bool ok = true;
    for (uint32_t o = 0; o < data.size(); o += 4096) {
      uint32_t n = std::min<uint32_t>(4096, data.size() - o);
      ok = ok && f.read(o, &got[o], n);
    }
    CHECK(ok && got == data);
    char a[100], b[100];
    CHECK(f.read(250000, a, 100) && !memcmp(a, data.data() + 250000, 100));
    CHECK(f.read(0x8000, b, 100) && !memcmp(b, data.data() + 0x8000, 100));  // back
    CHECK(f.read(299990, a, 10) && !memcmp(a, data.data() + 299990, 10));    // the end
    CHECK(!f.read(299995, a, 10) && !f.read(400000, a, 1));                  // past it
  }
  BinFile g;
  CHECK(g.open(dir + "/deflated.zip", "MSPX.0.31.alpha.bin") && g.size() == other.size());
  std::string got(other.size(), '\0');
  CHECK(g.read(0, &got[0], other.size()) && got == other);
  CHECK(!g.open(dir + "/deflated.zip", "nothing.bin") && !g.open(dir + "/encrypted.zip", "image.bin"));
  BinFile plain;
  CHECK(plain.open(dir + "/image.bin") && plain.size() == data.size() && plain.read(1000, &got[0], 50) &&
        !memcmp(got.data(), data.data() + 1000, 50));

  // flash written straight from a compressed entry
  FakeFlash flash(512 * 1024);
  SyncStats st;
  BinFile src;
  CHECK(src.open(dir + "/deflated.zip", "1.0/MSPX.0.30.alpha.bin"));
  CHECK(flashSync(
            flash.io(), data.size(), [&](uint32_t o, uint8_t * d, uint32_t n) { return src.read(o, d, n); }, [](int) {},
            st) == SYNC_OK);
  CHECK(flash.data.compare(0, data.size(), data) == 0);

  // in the catalogue each .bin of a zip is a version, named after the .bin
  std::string mspx = SD_ROOT "/.loader/firmwares/mspx/";
  write(mspx + "pack.zip", read(dir + "/deflated.zip"));
  write(mspx + "locked.zip", read(dir + "/encrypted.zip"));
  std::vector<Emulator> list = scanCatalog();
  Emulator const & m = list[2];
  int found = 0;
  for (auto const & v : m.versions) {
    if (v.version == "0.31.alpha") {
      ++found;
      CHECK(v.entry == "MSPX.0.31.alpha.bin" && v.id == "mspx/MSPX.0.31.alpha");
    }
    if (v.version == "0.30.alpha") {
      ++found;
      CHECK(v.entry == "1.0/MSPX.0.30.alpha.bin" && isCompatible(v));
    }
    if (v.id == "mspx/image") {
      ++found;
      CHECK(v.compat == COMPAT_UNREADABLE && !isCompatible(v) && layoutBlocked(v));
    }  // encrypted: listed, not usable
  }
  CHECK(found == 3 && m.versions[0].version == "0.31.alpha");
  remove((mspx + "pack.zip").c_str());
  remove((mspx + "locked.zip").c_str());
}

// The explorer of the card on the page
void testSdExplorer() {
  const std::string S = SD_ROOT;
  for (const char * ours : { "192.168.1.40", "192.168.4.1:80", "[fe80::1]:80", "esp32loader", "ESP32Loader.local",
                             "esp32loader.local.:80", "loader.home.arpa", "x.fritz.box", "a.lan" })
    CHECK(localHost(ours));
  for (const char * other : { "", ":80", "example.com", "1.2.3.4.example.com:80", "esp32loader.local.example.com",
                              "evil.box", "notlocal.xlan", "local.com" })
    CHECK(!localHost(other));
  CHECK(sdPath("", false) == S && sdPath("", true).empty());  // the root is read, never written as such
  CHECK(sdPath("games/Spectrum/x.tap", true) == S + "/games/Spectrum/x.tap");
  CHECK(sdPath(".p/x.tzx", true) == S + "/.p/x.tzx");  // hidden folders of the emulators are fine
  CHECK(sdPath(".loader/firmwares/espectrum/a.bin", false) == S + "/.loader/firmwares/espectrum/a.bin");
  CHECK(sdPath(".loader/x", true).empty() && sdPath(".LOADER", true).empty());  // the files of the loader: read only
  // FAT drops the dots a name ends with: these would be /.loader itself
  CHECK(sdPath(".loader.", true).empty() && sdPath(".loader./x", true).empty() && sdPath("a/b.", true).empty());
  CHECK(sdPath("../x", false).empty() && sdPath("a/../b", false).empty() && sdPath("a//b", false).empty());
  CHECK(sdPath("a/b:c", true).empty() && sdPath("a/x" UPLOAD_SUFFIX, true).empty() && sdPath("a/b ", true).empty());
  CHECK(sdPath("1/2/3/4/5/6/7/8/9/10", true) == S + "/1/2/3/4/5/6/7/8/9/10" &&
        sdPath("1/2/3/4/5/6/7/8/9/10/11", true).empty());
  // folders made, listed folders first, removed with what they hold
  std::string game = sdPath("Games/Spectrum/Manic Miner.tap", true);
  CHECK(sdMakeParents(game));
  write(game, "x");
  write(S + "/Games/Spectrum/a.tzx", "yy");
  write(S + "/Games/Spectrum/half" UPLOAD_SUFFIX, "z");
  mkdir((S + "/Games/Spectrum/Zeta").c_str(), 0777);
  std::vector<SdEntry> in;
  CHECK(sdList(S + "/Games/Spectrum", in) && in.size() == 3);
  CHECK(in[0].dir && in[0].name == "Zeta" && in[1].name == "a.tzx" && in[1].size == 2 &&
        in[2].name == "Manic Miner.tap");
  std::vector<SdEntry> none;
  CHECK(!sdList(S + "/nowhere", none));
  CHECK(sdRemove(S + "/Games"));
  struct stat st;
  CHECK(stat((S + "/Games").c_str(), &st) != 0);
  CHECK(!sdRemove(S + "/Games"));
}

void testFiles() {
  const std::string F = SD_ROOT "/.loader/firmwares";
  CHECK(firmwarePath("espectrum/a.bin", true) == F + "/espectrum/a.bin");
  CHECK(firmwarePath("mspx/a/b/c/x.ZIP", true) == F + "/mspx/a/b/c/x.ZIP");
  CHECK(firmwarePath("mspx/a/b/c/d/x.bin", true).empty());  // 4 folders
  CHECK(firmwarePath("other/x.bin", true).empty());
  CHECK(firmwarePath("espectrum/../x.bin", true).empty());
  CHECK(firmwarePath("espectrum/.x.bin", true).empty());
  CHECK(firmwarePath("espectrum//x.bin", true).empty());
  CHECK(firmwarePath("espectrum/x.txt", true).empty());
  CHECK(firmwarePath("espectrum/x.txt", false) == F + "/espectrum/x.txt");
  CHECK(firmwarePath("espectrum/a:b.bin", true).empty());
  CHECK(firmwarePath("espectrum/x.bin" UPLOAD_SUFFIX, false).empty());
  CHECK(firmwarePath("espectrum", false).empty());
  // as long as the card takes with the suffix of an upload
  CHECK(!firmwarePath("mspx/" + std::string(MAX_NAME - 4, 'x') + ".bin", true).empty());
  CHECK(firmwarePath("mspx/" + std::string(MAX_NAME - 3, 'x') + ".bin", true).empty());
  CHECK(MAX_NAME + strlen(UPLOAD_SUFFIX) == 255);

  const std::string S = SD_ROOT;
  // a file replaced; a power cut at each step, and the next start
  {
    std::string to = S + "/x.txt", part = to + UPLOAD_SUFFIX, old = to + REPLACED_SUFFIX,
                note = LOADER_DIR "/replace.pending";
    auto state = [&](const char * now, const char * aside, const char * arrived, bool pending) {
      for (auto const & f : { to, old, part, note }) remove(f.c_str());
      if (now) write(to, now);
      if (aside) write(old, aside);
      if (arrived) write(part, arrived);
      if (pending) write(note, part + "\n" + to + "\n");
      replaceRecover();
      std::string left = exists(to) ? read(to) : "none";
      CHECK(!exists(old) && !exists(note));
      return left;
    };
    CHECK(state("old", nullptr, "new", true) == "old");
    CHECK(state(nullptr, "old", "new", true) == "new" && !exists(part));
    CHECK(state("new", "old", nullptr, true) == "new");
    CHECK(state(nullptr, "old", nullptr, true) == "old");  // the new one could not be put in its place
    CHECK(state("new", nullptr, nullptr, true) == "new" && state("new", nullptr, nullptr, false) == "new");
    write(note, part);  // cut while it was written
    replaceRecover();
    CHECK(read(to) == "new" && !exists(note));
    write(part, "newer");
    CHECK(replaceFile(part, to) && read(to) == "newer" && !exists(part) && !exists(old) && !exists(note));
    CHECK(!replaceFile(part, to) && read(to) == "newer" && !exists(old) && !exists(note));
    remove(to.c_str());
    write(part, "first");
    CHECK(replaceFile(part, to) && read(to) == "first" && !exists(part));
    CHECK(sdPath("x.txt" REPLACED_SUFFIX, false).empty());
    // never a folder: it would be hidden with all that is in it
    std::string folder = S + "/replaced";
    mkdir(folder.c_str(), 0777);
    write(folder + "/kept", "x");
    write(part, "file");
    CHECK(!replaceFile(part, folder) && read(folder + "/kept") == "x" && !exists(part));
    CHECK(!exists(folder + REPLACED_SUFFIX) && !exists(note));
    remove((folder + "/kept").c_str());
    rmdir(folder.c_str());
    remove(to.c_str());
  }
  // a folder with thousands of files, some of them in the way
  {
    std::string big = S + "/big", deep = big;
    mkdir(big.c_str(), 0777);
    for (int i = 0; i < 2000; ++i) write(big + "/" + std::to_string(i) + (i % 7 ? "" : UPLOAD_SUFFIX), "x");
    for (int i = 0; i < 8; ++i) mkdir((deep += "/d").c_str(), 0777);
    write(deep + "/end", "x");
    long held = heapHeld();
    heapStart();
    bool gone = sdRemove(big);
    CHECK(gone && !exists(big) && heapTaken(held) < 48 * 1024);
    deep = big;  // too deep: what is there stays, and the rest goes
    mkdir(big.c_str(), 0777);
    for (int i = 0; i < 40; ++i) write(big + "/" + std::to_string(i), "x");
    for (int i = 0; i < 14; ++i) mkdir((deep += "/d").c_str(), 0777);
    CHECK(!sdRemove(big) && exists(deep) && !exists(big + "/0") && !exists(big + "/39"));
    CHECK(sdRemove(big + "/d/d/d") && sdRemove(big) && !exists(big));
  }
  // a folder into itself, with the names FAT takes for the same
  mkdir((S + "/Mis Juegos").c_str(), 0777);
  mkdir((S + "/Mis Juegos/A").c_str(), 0777);
  CHECK(sdInside(S + "/Mis Juegos/A/b", S + "/Mis Juegos") && sdInside(S + "/MIS juegos/x", S + "/Mis Juegos"));
  CHECK(sdInside(S + "/Mis Juegos", S + "/Mis Juegos") && sdInside(S + "/mis juegos/a/x/y", S + "/Mis Juegos/A"));
  CHECK(!sdInside(S + "/Mis Juegos 2/x", S + "/Mis Juegos") && !sdInside(S + "/Mis Juegos", S + "/Mis Juegos/A"));
  CHECK(!sdInside(S + "/A/Mis Juegos", S + "/Mis Juegos") && !sdInside(S + "/new", S + "/Mis Juegos"));
  sdRemove(S + "/Mis Juegos");

  std::string p = firmwarePath("cpcesp/new/deep/x.bin", true);
  CHECK(makeParents(p));
  write(p, std::string("\xE9\x04\x02\x20", 4) + std::string(300, 'x'));
  CHECK(checkContent(p, "x.bin") == CONTENT_OK);
  write(p + UPLOAD_SUFFIX, "partial");
  bool cut = true;
  std::vector<FileInfo> l = listFirmwares("cpcesp", cut);
  CHECK(!cut);
  bool seen = false, partial = false;
  for (auto const & i : l) {
    seen |= i.path == "cpcesp/new/deep/x.bin" && i.size == 304;
    partial |= i.path.find(UPLOAD_SUFFIX) != std::string::npos;
  }
  CHECK(seen && !partial);
  removePartial("cpcesp");
  CHECK(!exists(p + UPLOAD_SUFFIX));
  // in the rest of the card, only where something was being sent
  const std::string games = SD_ROOT "/sent", other = SD_ROOT "/other";
  mkdir(games.c_str(), 0777);
  mkdir(other.c_str(), 0777);
  for (const char * name : { "/a.tap" UPLOAD_SUFFIX, "/b.tap" UPLOAD_SUFFIX, "/c.tap" }) {
    write(games + name, "x");
    write(other + name, "x");
    noteUpload(games + name);
  }
  CHECK(read(LOADER_DIR "/uploads.pending") == games + "\n");
  removeNotedUploads();
  CHECK(!exists(games + "/a.tap" UPLOAD_SUFFIX) && !exists(games + "/b.tap" UPLOAD_SUFFIX) && exists(games + "/c.tap"));
  CHECK(exists(other + "/a.tap" UPLOAD_SUFFIX) && !exists(LOADER_DIR "/uploads.pending"));
  noteUpload(games + "/d.tap" UPLOAD_SUFFIX);  // again after a start
  CHECK(exists(LOADER_DIR "/uploads.pending"));
  removeNotedUploads();
  CHECK(sdRemove(games) && sdRemove(other));
  CHECK(remove(p.c_str()) == 0);
  removeEmptyParents(p);
  CHECK(!exists(F + "/cpcesp/new") && exists(F + "/cpcesp"));

  std::string bad = F + "/mspx/bad.bin";
  write(bad, "hello");
  CHECK(checkContent(bad, "bad.bin") == CONTENT_NOT_FIRMWARE);
  std::string merged(0x9000, '\xFF');
  merged[0x1000] = '\xE9';
  merged[0x8000] = '\xAA';
  merged[0x8001] = '\x50';
  write(bad, merged);
  CHECK(checkContent(bad, "bad.bin") == CONTENT_OK);
  remove(bad.c_str());
  CHECK(checkContent(ZIPS "/deflated.zip", "deflated.zip") == CONTENT_OK);
  CHECK(checkContent(ZIPS "/broken.zip", "broken.zip") == CONTENT_NOT_FIRMWARE);
  CHECK(checkContent(ZIPS "/encrypted.zip", "e.zip") == CONTENT_NO_BIN_IN_ZIP);

  // a small app image: header, two segments, padding with the checksum, digest
  std::string app(24, 0);
  app[0] = (char)0xE9;
  app[1] = 2;
  app[23] = 1;
  std::string desc(256, 0);
  desc[0] = 0x32;
  desc[1] = 0x54;
  desc[2] = (char)0xCD;
  desc[3] = (char)0xAB;
  memcpy(&desc[16], "1.2.3", 5);
  memcpy(&desc[48], "loader-network", 14);
  auto segment = [](std::string const & data) {
    uint32_t h[2] = { 0x3f400020, (uint32_t)data.size() };
    return std::string((char *)h, 8) + data;
  };
  app += segment(desc) + segment(std::string(1000, 'x'));
  app += std::string((app.size() / 16 + 1) * 16 - app.size(), 0);
  auto checksum = [](std::string const & a) {
    uint8_t sum = 0xEF;
    for (size_t at = 24, i = 0; i < 2; ++i) {
      uint32_t n;
      memcpy(&n, &a[at + 4], 4);
      for (at += 8; n; --n) sum ^= (uint8_t)a[at++];
    }
    return (char)sum;
  };
  app.back() = checksum(app);
  Sha256 sh;
  uint8_t dg[32];
  sh.update(app.data(), app.size());
  sh.final(dg);
  std::string image = app + std::string((char *)dg, 32);
  std::string ap = SD_ROOT "/app.bin";
  write(ap, image + std::string(500, (char)0xFF));  // padded, as when read back from flash
  AppInfo ai;
  CHECK(checkApp(ap, ai) && ai.project == "loader-network" && ai.version == "1.2.3" && ai.length == image.size());
  // the same check for what is downloaded without a SHA-256: the app alone, or the whole flash
  CHECK(wholeImage(ap));
  std::string flash(0x10000, (char)0xFF);
  flash[0x1000] = (char)0xE9;
  const uint8_t TABLE[64] = { 0xAA, 0x50, 1, 2, 0, 0x90, 0, 0, 0, 0x60, 0, 0, 'n', 'v', 's', 0,
                              0,    0,    0, 0, 0, 0,    0, 0, 0, 0,    0, 0, 0,   0,   0,   0,
                              0xAA, 0x50, 0, 0, 0, 0,    1, 0, 0, 0,    1, 0, 'a', 'p', 'p', 0 };
  memcpy(&flash[0x8000], TABLE, sizeof(TABLE));
  write(ap, flash + image);
  CHECK(checkContent(ap, "x.bin") == CONTENT_OK && wholeImage(ap) && !checkApp(ap, ai));
  write(ap, flash + image + std::string(5000, (char)0xFF));
  CHECK(wholeImage(ap));
  std::string second = flash;  // the first place empty, the app in the next one
  second.replace(0x8040, 32, second, 0x8020, 32);
  second[0x8040 + 6] = 2;
  write(ap, second + std::string(0x10000, (char)0xFF) + image);
  CHECK(wholeImage(ap));
  write(ap, second + std::string(0x10000, (char)0xFF));
  CHECK(!wholeImage(ap));
  for (size_t length : { image.size() - 1, (size_t)700, (size_t)0 }) {  // cut
    write(ap, flash + image.substr(0, length));
    CHECK(checkContent(ap, "x.bin") == CONTENT_OK && !wholeImage(ap));
    write(ap, image.substr(0, length));
    CHECK(!wholeImage(ap));
  }
  write(ap, flash.substr(0, 0x8000));
  CHECK(!wholeImage(ap));
  // an image without its SHA-256: the checksum
  std::string plain = app;
  plain[23] = 0;
  write(ap, plain);
  CHECK(wholeImage(ap) && !checkApp(ap, ai));
  plain[700] ^= 4;
  write(ap, plain);
  CHECK(!wholeImage(ap));
  image[300] ^= 1;
  write(ap, image);
  CHECK(!checkApp(ap, ai) && !wholeImage(ap));
  write(ap, image.substr(0, 600));
  CHECK(!checkApp(ap, ai));
  remove(ap.c_str());

  // one entry of a zip renamed or deleted; the others copied as they are
  {
    std::string src = ZIPS "/deflated.zip", a = SD_ROOT "/a.zip", b = SD_ROOT "/b.zip";
    std::string data = read(ZIPS "/image.bin"), other = read(ZIPS "/other.bin");
    int last = -1;
    CHECK(zipRewrite(src, "MSPX.0.31.alpha.bin", "beta/MSPX.0.32.bin", a, [&](int pc) { last = pc; }) && last == 100);
    std::vector<ZipEntry> z;
    CHECK(zipEntries(a, z) && z.size() == 3 && z[2].name == "beta/MSPX.0.32.bin" && z[0].name == "notes.txt");
    BinFile f;
    std::string got(other.size(), 0);
    CHECK(f.open(a, "beta/MSPX.0.32.bin") && f.size() == other.size() && f.read(0, &got[0], got.size()) &&
          got == other);
    f.close();
    CHECK(zipRewrite(a, "notes.txt", "", b, nullptr));
    CHECK(zipEntries(b, z) && z.size() == 2 && z[0].name == "1.0/MSPX.0.30.alpha.bin");
    got.assign(data.size(), 0);
    CHECK(f.open(b, "1.0/MSPX.0.30.alpha.bin") && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    CHECK(!zipRewrite(b, "missing.bin", "", a, nullptr));
    CHECK(!zipRewrite(b, "1.0/MSPX.0.30.alpha.bin", "beta/MSPX.0.32.bin", a, nullptr));  // name taken
    CHECK(!zipRewrite(ZIPS "/broken.zip", "x", "", a, nullptr));
    CHECK(zipEntries(ZIPS "/comment.zip", z) && z.size() == 1 && z[0].name == "a/MSPX.0.40.alpha.bin");
    CHECK(zipRewrite(ZIPS "/comment.zip", "a/MSPX.0.40.alpha.bin", "b.bin", a, nullptr) && zipEntries(a, z) &&
          z.size() == 1 && z[0].name == "b.bin" &&
          read(a).substr(read(a).size() - 3000) ==
              read(ZIPS "/comment.zip").substr(read(ZIPS "/comment.zip").size() - 3000));
    CHECK(zipRewrite(ZIPS "/stored.zip", "image.bin", "", a, nullptr) && zipEntries(a, z) && z.empty());
    // nothing that grows with the zip is held: a directory of 500 KB with extra fields, comments and a long name
    {
      std::string big = read(ZIPS "/big.zip");
      long held = heapHeld();
      heapStart();
      bool ok = zipRewrite(ZIPS "/big.zip", "400.bin", "new/name.bin", a, nullptr) &&
                zipRewrite(a, "new/name.bin", "400.bin", b, nullptr) && zipRewrite(b, "000.bin", "", a, nullptr);
      long took = heapTaken(held);
      CHECK(ok && took < 24 * 1024);
      CHECK(read(b).size() == big.size() && read(a).size() == big.size() - (30 + 46 + 7 * 2 + 500 * 3 + 7));
      CHECK(zipEntries(a, z) && z.size() == 498 && z[0].name == "001.bin");  // the long name is passed over
      char text[9];
      CHECK(f.open(a, "499.bin") && f.size() == 9 && f.read(0, text, 9) && !memcmp(text, "image 499", 9));
      f.close();
      CHECK(read(a).find(std::string(3000, 'n')) != std::string::npos &&
            read(a).substr(read(a).size() - 60000) == std::string(60000, 'z'));
      // damaged half way: no new file, and the old one as it was
      std::string bad = big;
      bad[big.find("PK\x03\x04", big.size() / 6)] = 'x';
      write(b, bad);
      CHECK(!zipRewrite(b, "400.bin", "x.bin", a, nullptr) && !exists(a) && read(b) == bad);
    }
    // names of old zips (codepage 437): read as UTF-8, found by that name, renamed in UTF-8
    std::string name = "Año/Nº1 ESPectrum.1.4.bin";
    CHECK(zipEntries(ZIPS "/utf8.zip", z) && z.size() == 1 && z[0].name == name);
    CHECK(zipEntries(ZIPS "/cp437.zip", z) && z.size() == 1 && z[0].name == name);
    CHECK(f.open(ZIPS "/cp437.zip", name) && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    CHECK(zipRewrite(ZIPS "/cp437.zip", name, "España.bin", a, nullptr) && zipEntries(a, z) && z.size() == 1 &&
          z[0].name == "España.bin" && (z[0].flags & 0x800));
    CHECK(f.open(a, "España.bin") && f.read(0, &got[0], got.size()) && got == data);
    f.close();
    remove(a.c_str());
    remove(b.c_str());
    CHECK(zipEntryName("a/b.bin") && !zipEntryName("../b.bin") && !zipEntryName("/b.bin") &&
          !zipEntryName("a//b.bin") && !zipEntryName("a\\b.bin") && !zipEntryName(""));
  }
  CHECK(decimal(0) == "0" && decimal(7948206080LL) == "7948206080" && decimal(-1735000000) == "-1735000000");
  CHECK(urlDecode("a%20b+c%2Fd%zz") == "a b c/d%zz");
  CHECK(jsonString("a\"b\\c\n") == "\"a\\\"b\\\\c\\u000a\"");
}

// A version on the card known by the fingerprint the cache has of its file, whatever its name
// The free clusters of a table of 1000 (8 sectors: two pieces of 4)
void testFatFree() {
  std::vector<uint32_t> fat(1024, 0x0FFFFFFF);
  int reads = 0;
  auto find = [&](uint32_t first, uint32_t run) {
    uint8_t buffer[4 * 512];
    reads = 0;
    return fatFindFree<4>(first, 1000, run, buffer, [&](uint32_t sector, uint8_t * to) {
      ++reads;
      for (uint32_t i = 0; i < 512; ++i) {  // past the end of the table there is something else
        uint32_t at = sector * 128 + i, e = at < fat.size() ? fat[at] : 0;
        memcpy(to + i * 4, &e, 4);
      }
      return true;
    });
  };
  CHECK(find(2, 4) == 0);
  fat[300] = 0;
  CHECK(find(2, 4) == 300);    // only one: better than nothing
  CHECK(find(301, 4) == 300);  // before where it starts
  for (int c = 700; c < 720; ++c) fat[c] = 0;
  CHECK(find(2, 4) == 700);
  CHECK(find(705, 4) == 705 && reads == 1);
  CHECK(find(718, 4) == 700);  // two left there, and the whole run from the beginning
  CHECK(find(718, 2) == 718);
  fat[700] = 0xF0000000;  // the 4 high bits are not of the entry
  CHECK(find(690, 20) == 700);
  for (int c = 0; c < 2; ++c) fat[c] = 0;  // these two are not clusters
  for (int c = 998; c < 1024; ++c) fat[c] = 0;
  CHECK(find(998, 4) == 700);  // a run does not go over the end
  CHECK(find(5000, 4) == 700 && find(0, 4) == 700);
  CHECK(fatFindFree<4>(2, 1000, 4, (uint8_t *)&fat[0], [](uint32_t, uint8_t *) { return false; }) == 0);
}

// The sectors of a folder being emptied that the card is not asked for (fatsweep.h)
void testFatSweep() {
  std::unique_ptr<DeletedSectors> d(new DeletedSectors);
  uint8_t is[512], got[512], empty[512];
  memset(is, 7, sizeof(is));
  memset(empty, DeletedSectors::ENTRY, sizeof(empty));
  for (uint32_t s : { 100, 101, 102, 200 }) d->add(s, 0);
  CHECK(d->size() == 2 && d->has(100) && d->has(102) && d->has(200) && !d->has(99) && !d->has(103) && !d->has(201));
  CHECK(d->read(101, got) && memcmp(got, empty, 512) == 0 && !d->read(103, got));
  // a folder inside: its own go when it is done, also the ones next to those of the other
  int before = d->size();
  d->add(201, before);
  CHECK(d->size() == 3 && d->has(201));
  d->cut(before);
  CHECK(d->has(200) && !d->has(201));
  // written since, whole or in part of what is known
  d->written(101, 1);
  CHECK(!d->has(100) && !d->has(101) && d->has(200));
  d->written(150, 51);
  CHECK(!d->has(200));
  d->cut(0);
  // more groups than there is room for: the rest is read from the card
  for (int i = 0; i < DeletedSectors::RUNS + 5; ++i) d->add(1000 + i * 2, 0);
  CHECK(d->size() == DeletedSectors::RUNS && d->has(1000) && !d->has(1000 + DeletedSectors::RUNS * 2));
  // the last sector of the table of clusters, as it was read or written
  d->wasRead(40, is);
  CHECK(!d->read(40, got));  // it is not known where the table is
  d->tableAt(32, 64);
  d->wasRead(64, is);
  CHECK(!d->read(64, got));
  d->wasRead(40, is);
  CHECK(d->read(40, got) && memcmp(got, is, 512) == 0 && !d->read(41, got));
  d->written(33, 8);
  CHECK(!d->read(40, got));
  CHECK(DeletedSectors::only(empty) && !DeletedSectors::only(is));
  empty[511 - 31] = 0;
  CHECK(!DeletedSectors::only(empty));
}
