// Fejlesztői eszköz: a játék felületének renderelése PNG fájlba,
// X szerver nélkül. Csak felület-ellenőrzéshez.
//
//   g++ -std=c++17 -O2 tools/screenshot_main.cpp src/ui.cpp src/game.cpp \
//       src/canvas.cpp src/image.cpp -o build/screenshot -lz
//   ./build/screenshot cards build/shots
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "canvas.h"
#include "game.h"
#include "cards_loader.h"
#include "ui.h"

namespace {

extern "C" {
unsigned long crc32(unsigned long crc, const unsigned char* buf, unsigned int len);
}

void writeBE32(std::vector<unsigned char>& v, uint32_t x) {
  v.push_back(static_cast<unsigned char>(x >> 24));
  v.push_back(static_cast<unsigned char>(x >> 16));
  v.push_back(static_cast<unsigned char>(x >> 8));
  v.push_back(static_cast<unsigned char>(x));
}

uint32_t crcOf(const unsigned char* data, size_t len) {
  unsigned long c = crc32(0, nullptr, 0);
  c = crc32(c, data, static_cast<unsigned int>(len));
  return static_cast<uint32_t>(c);
}

void writeChunk(std::vector<unsigned char>& out, const char* type,
                const std::vector<unsigned char>& data) {
  writeBE32(out, static_cast<uint32_t>(data.size()));
  size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  writeBE32(out, crcOf(out.data() + start, out.size() - start));
}

bool writePng(const std::string& path, const vp::Canvas& c) {
  std::vector<unsigned char> raw;
  raw.reserve(static_cast<size_t>(c.height) * (static_cast<size_t>(c.width) * 3 + 1));
  for (int y = 0; y < c.height; ++y) {
    raw.push_back(0);
    for (int x = 0; x < c.width; ++x) {
      uint32_t p = c.px[static_cast<size_t>(y) * c.width + x];
      raw.push_back(static_cast<unsigned char>((p >> 16) & 0xff));
      raw.push_back(static_cast<unsigned char>((p >> 8) & 0xff));
      raw.push_back(static_cast<unsigned char>(p & 0xff));
    }
  }
  std::vector<unsigned char> z;
  z.push_back(0x78);
  z.push_back(0x01);
  size_t pos = 0;
  while (pos < raw.size()) {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    bool last = (pos + n == raw.size());
    z.push_back(last ? 1 : 0);
    z.push_back(static_cast<unsigned char>(n & 0xff));
    z.push_back(static_cast<unsigned char>((n >> 8) & 0xff));
    z.push_back(static_cast<unsigned char>(~n & 0xff));
    z.push_back(static_cast<unsigned char>((~n >> 8) & 0xff));
    z.insert(z.end(), raw.begin() + static_cast<long>(pos),
             raw.begin() + static_cast<long>(pos + n));
    pos += n;
  }
  unsigned long adlerA = 1, adlerB = 0;
  for (unsigned char b : raw) {
    adlerA = (adlerA + b) % 65521;
    adlerB = (adlerB + adlerA) % 65521;
  }
  writeBE32(z, static_cast<uint32_t>((adlerB << 16) | adlerA));

  std::vector<unsigned char> out;
  static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  out.insert(out.end(), sig, sig + 8);
  std::vector<unsigned char> ihdr;
  writeBE32(ihdr, static_cast<uint32_t>(c.width));
  writeBE32(ihdr, static_cast<uint32_t>(c.height));
  ihdr.push_back(8);
  ihdr.push_back(2);
  ihdr.push_back(0);
  ihdr.push_back(0);
  ihdr.push_back(0);
  writeChunk(out, "IHDR", ihdr);
  writeChunk(out, "IDAT", z);
  writeChunk(out, "IEND", {});
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  std::fwrite(out.data(), 1, out.size(), f);
  std::fclose(f);
  return true;
}

vp::Card C(int rank, int suit) { return vp::Card{rank, suit}; }

}  // namespace

int main(int argc, char** argv) {
  const std::string cardsDir = argc > 1 ? argv[1] : "cards";
  const std::string outDir = argc > 2 ? argv[2] : "build/shots";
  std::string cmd = "mkdir -p '" + outDir + "'";
  if (std::system(cmd.c_str()) != 0) return 1;

  vp::Assets assets;
  // Elso helyen a kartyakepek modulja (mint a jatekban), utana a mappa.
  vp::CardsModule module;
  bool fromModule = module.load("build") && assets.loadFromModule(module);
  if (!fromModule) assets.load(cardsDir);
  if (!assets.loaded) {
    std::fprintf(stderr, "assets error: %s\n", assets.error.c_str());
    return 1;
  }

  vp::Canvas canvas;
  canvas.resize(1280, 820);
  const std::string savePath = outDir + "/scores_test.txt";
  std::remove(savePath.c_str());

  // 0) módosított mentésfájl: figyelmeztetés a névbekérőn
  {
    // Valódi, pecsételt mentést írunk, majd egy bájtot kézzel átírunk benne.
    const std::string tampered = outDir + "/scores_tampered.txt";
    vp::PlayerStore seed;
    seed.setBalance("Valaki", 12345);
    seed.save(tampered);
    std::string raw;
    if (FILE* r = std::fopen(tampered.c_str(), "rb")) {
      char buf[4096]; size_t n;
      while ((n = std::fread(buf, 1, sizeof(buf), r)) > 0) raw.append(buf, n);
      std::fclose(r);
    }
    if (!raw.empty()) raw[6] = static_cast<char>(raw[6] ^ 0x5A);
    if (FILE* w = std::fopen(tampered.c_str(), "wb")) {
      std::fwrite(raw.data(), 1, raw.size(), w);
      std::fclose(w);
    }
    vp::App app;
    app.init(&assets, tampered);
    app.resize(1280, 820);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/08_modositott-mentes.png", canvas);
    std::remove(tampered.c_str());
  }

  // 1) névbekérő, gépelés közben
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.onKey('B', "B", false);
    app.onKey('a', "a", false);
    app.onKey('l', "a", false);
    app.onKey('z', "z", false);
    app.onKey(0xc1, "\xC3\x81", false);  // Á
    app.onKey('s', "s", false);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/01_nev.png", canvas);
  }

  // 2) tét választás üres asztallal
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(5000);
    app.demoStart("Balázs");
    app.demoSetBet(500);
    app.demoSetPhase(vp::Phase::Betting);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/02_tet.png", canvas);
  }

  // 3) első osztás, tartás közben (flush draw)
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(5000);
    app.demoStart("Balázs");
    app.demoSetBet(800);
    app.demoSetHand({C(14, 2), C(11, 2), C(9, 2), C(6, 2), C(3, 0)}, 800);
    app.demoSetPhase(vp::Phase::Holding);
    app.demoSetHolds({true, true, true, true, false});
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/03_osztas.png", canvas);
  }

  // 4) értékelés: full house nyereménnyel, duplázás elérhető
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(4200);
    app.demoStart("Balázs");
    app.demoSetHand({C(13, 2), C(13, 0), C(13, 3), C(9, 1), C(9, 2)}, 500);
    app.demoSetHolds({true, false, false, false, true});
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/04_nyeremeny.png", canvas);
  }

  // 5) sikeres duplázás után (Felír elérhető)
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(4200);
    app.demoStart("Balázs");
    app.demoSetHand({C(11, 0), C(11, 2), C(11, 1), C(11, 3), C(4, 2)}, 500);
    app.demoSetDouble(C(7, 2), 25000, true);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/05_duplazas.png", canvas);
  }

  // 5b) láncolt duplázás: 3 sikeres tipp után tovább lehet duplázni
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(4200);
    app.demoStart("Balázs");
    // Full house 500 Ft tet mellett 4 500 Ft; 3 sikeres duplázás -> 36 000 Ft
    app.demoSetHand({C(13, 2), C(13, 0), C(13, 3), C(9, 1), C(9, 2)}, 500);
    long long w = app.debugWin();
    app.demoSetDouble(C(9, 2), w * 2, true);
    app.demoSetDouble(C(9, 2), w * 4, true);
    app.demoSetDouble(C(9, 2), w * 8, true);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/05b_lancolt_duplazas.png", canvas);
  }

  // 6) vesztes duplázás
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(4200);
    app.demoStart("Balázs");
    app.demoSetHand({C(14, 3), C(13, 3), C(12, 3), C(11, 3), C(10, 3)}, 500);
    app.demoSetDouble(C(7, 0), 0, false);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/06_vesztett.png", canvas);
  }

  // 6b) nyeremény nélküli kiértékelés - a KÖVETKEZŐ gomb aktív
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(4500);
    app.demoStart("Balázs");
    app.demoSetHand({C(2, 0), C(5, 1), C(8, 2), C(10, 3), C(13, 0)}, 500);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/06b_nincs_nyeremeny.png", canvas);
  }

  // 7) csőd
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.demoSetBalance(0);
    app.demoStart("Balázs");
    app.demoSetPhase(vp::Phase::Bankrupt);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/07_csod.png", canvas);
  }

  // 8) kisebb ablakméret (reszponzivitás)
  {
    vp::App app;
    app.init(&assets, savePath);
    app.resize(1000, 640);
    canvas.resize(1000, 640);
    app.demoSetBalance(5000);
    app.demoStart("Balázs");
    app.demoSetHand({C(14, 3), C(13, 3), C(12, 3), C(11, 3), C(10, 3)}, 500);
    app.tick(0.3);
    app.render(canvas);
    writePng(outDir + "/08_kicsi.png", canvas);
  }

  std::printf("Kész: %s\n", outDir.c_str());
  return 0;
}
