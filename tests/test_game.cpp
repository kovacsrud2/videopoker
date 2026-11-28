// Egység- és folyamattesztek a video póker játéklogikájához és felületéhez.
// X szerver nélkül futtatható:  make test
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "game.h"
#include "image.h"
#include "ui.h"

using namespace vp;

static int gFailures = 0;
static int gChecks = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    ++gChecks;                                                               \
    if (!(cond)) {                                                           \
      ++gFailures;                                                           \
      std::printf("  HIBA: %s  (%s:%d)\n", #cond, __FILE__, __LINE__);        \
    }                                                                        \
  } while (0)

static Card C(int rank, int suit) { return Card{rank, suit}; }

// ---------------------------------------------------------------------------
// Kézkiértékelés
// ---------------------------------------------------------------------------
static void testEvaluation() {
  std::printf("[1] Kézkiértékelés\n");
  struct Case {
    std::array<Card, 5> hand;
    HandKind kind;
  };
  const std::vector<Case> cases = {
      // Royal flush
      {{{C(10, 3), C(11, 3), C(12, 3), C(13, 3), C(14, 3)}},
       HandKind::RoyalFlush},
      // Színsor
      {{{C(9, 2), C(10, 2), C(11, 2), C(12, 2), C(13, 2)}},
       HandKind::StraightFlush},
      // Színsor Ásszal lent (A-2-3-4-5)
      {{{C(14, 0), C(2, 0), C(3, 0), C(4, 0), C(5, 0)}},
       HandKind::StraightFlush},
      // Póker
      {{{C(7, 0), C(7, 1), C(7, 2), C(7, 3), C(2, 0)}}, HandKind::FourOfAKind},
      // Full house
      {{{C(11, 0), C(11, 1), C(11, 2), C(5, 1), C(5, 3)}}, HandKind::FullHouse},
      // Szín
      {{{C(2, 1), C(5, 1), C(8, 1), C(10, 1), C(13, 1)}}, HandKind::Flush},
      // Sor (kevert színek)
      {{{C(6, 0), C(7, 1), C(8, 2), C(9, 3), C(10, 0)}}, HandKind::Straight},
      // Sor Ásszal lent (A-2-3-4-5)
      {{{C(14, 0), C(2, 1), C(3, 2), C(4, 3), C(5, 0)}}, HandKind::Straight},
      // Drill
      {{{C(3, 0), C(3, 1), C(3, 2), C(9, 0), C(12, 3)}},
       HandKind::ThreeOfAKind},
      // Két pár
      {{{C(4, 0), C(4, 1), C(9, 2), C(9, 3), C(13, 0)}}, HandKind::TwoPair},
      // J pár -> nyerő
      {{{C(11, 0), C(11, 1), C(2, 2), C(7, 3), C(13, 0)}},
       HandKind::JacksOrBetter},
      // Ász pár
      {{{C(14, 0), C(14, 1), C(3, 2), C(8, 3), C(12, 0)}},
       HandKind::JacksOrBetter},
      // 10 pár -> NEM nyerő (Jacks or Better!)
      {{{C(10, 0), C(10, 1), C(2, 2), C(7, 3), C(13, 0)}}, HandKind::Nothing},
      // se semmi
      {{{C(2, 0), C(5, 1), C(8, 2), C(10, 3), C(14, 0)}}, HandKind::Nothing},
      // két pár alacsony lapokkal is nyerő
      {{{C(2, 0), C(2, 1), C(3, 2), C(3, 3), C(14, 1)}}, HandKind::TwoPair},
  };
  for (const Case& c : cases) {
    HandResult r = evaluateHand(c.hand);
    CHECK(r.kind == c.kind);
    if (r.kind != c.kind)
      std::printf("    (várt: %d, kapott: %d)\n", static_cast<int>(c.kind),
                  static_cast<int>(r.kind));
  }

  // kifizetések
  CHECK(payoutMultiplier(HandKind::RoyalFlush) == 250);
  CHECK(payoutMultiplier(HandKind::StraightFlush) == 50);
  CHECK(payoutMultiplier(HandKind::FourOfAKind) == 25);
  CHECK(payoutMultiplier(HandKind::FullHouse) == 9);
  CHECK(payoutMultiplier(HandKind::Flush) == 6);
  CHECK(payoutMultiplier(HandKind::Straight) == 4);
  CHECK(payoutMultiplier(HandKind::ThreeOfAKind) == 3);
  CHECK(payoutMultiplier(HandKind::TwoPair) == 2);
  CHECK(payoutMultiplier(HandKind::JacksOrBetter) == 1);
  CHECK(payoutMultiplier(HandKind::Nothing) == 0);
}

// ---------------------------------------------------------------------------
// Formázás, név, pakli
// ---------------------------------------------------------------------------
static void testHelpers() {
  std::printf("[2] Segédfüggvények, pakli, mentés\n");
  CHECK(formatFt(0) == "0 Ft");
  CHECK(formatFt(500) == "500 Ft");
  CHECK(formatFt(5000) == "5 000 Ft");
  CHECK(formatFt(250000) == "250 000 Ft");
  CHECK(formatFt(1234567) == "1 234 567 Ft");

  std::string out;
  CHECK(sanitizeName("  Balázs  ", out) && out == "Balázs");
  CHECK(!sanitizeName("   ", out));
  CHECK(!sanitizeName(std::string(30, 'x'), out));
  CHECK(!sanitizeName("a\tb", out));
  CHECK(sanitizeName("Kiss Pista", out) && out == "Kiss Pista");

  // pakli: 52 egyedi lap
  Deck d;
  std::vector<Card> all = Deck::fullDeck();
  CHECK(all.size() == 52);
  bool seen[4][15] = {{false}};
  for (const Card& c : all) {
    CHECK(c.rank >= 2 && c.rank <= 14);
    CHECK(c.suit >= 0 && c.suit <= 3);
    CHECK(!seen[c.suit][c.rank]);
    seen[c.suit][c.rank] = true;
  }
  // 52 húzás után is legyen lap (biztonsági újratöltés)
  for (int i = 0; i < 60; ++i) {
    Card c = d.draw();
    CHECK(c.rank >= 2 && c.rank <= 14 && c.suit >= 0 && c.suit <= 3);
  }
  CHECK(cardFileName(C(14, 3)) == "ace_of_spades.png");
  CHECK(cardFileName(C(11, 2)) == "jack_of_hearts.png");
  CHECK(cardFileName(C(10, 1)) == "10_of_diamonds.png");
  CHECK(cardFileName(C(2, 0)) == "2_of_clubs.png");
  CHECK(cardFileName(C(12, 0)) == "queen_of_clubs.png");
  CHECK(cardFileName(C(13, 1)) == "king_of_diamonds.png");
  CHECK(cardNameHu(C(14, 3)) == "Ász pikk");
  CHECK(cardNameHu(C(10, 2)) == "10 szív");

  // mentés / betöltés
  const char* path = "build/test_scores.txt";
  std::remove(path);
  {
    PlayerStore s;
    CHECK(!s.exists("Balázs"));
    s.setBalance("Balázs", 5000);
    s.setBalance("Pista", 0);
    CHECK(s.save(path));
  }
  {
    PlayerStore s;
    CHECK(s.load(path));
    CHECK(s.exists("Balázs"));
    CHECK(s.balance("Balázs") == 5000);
    CHECK(s.balance("Pista") == 0);
    CHECK(s.balance("Nincs") == -1);
    CHECK(s.all().size() == 2);
  }
  std::remove(path);

  // képdekódolás: 3 különböző PNG (alfa, színmélység)
  Image img;
  CHECK(img.loadPng("cards/ace_of_spades.png"));
  CHECK(img.width == 500 && img.height == 726);
  CHECK(img.hasAlpha);
  Image back;
  CHECK(back.loadPng("cards/card_back_red.png"));
  CHECK(back.width == 686 && back.height == 976);
  CHECK(!back.hasAlpha);
  Image heart;
  CHECK(heart.loadPng("cards/king_of_hearts.png"));
  // a szív királyban kell lennie piros (szív) pixelnek
  bool foundRed = false;
  for (int y = 0; y < heart.height && !foundRed; y += 7)
    for (int x = 0; x < heart.width; x += 7) {
      uint32_t p = heart.pixelAt(x, y);
      int r = static_cast<int>((p >> 16) & 0xff);
      int g = static_cast<int>((p >> 8) & 0xff);
      if (r > 180 && g < 90) {
        foundRed = true;
        break;
      }
    }
  CHECK(foundRed);
  CHECK(!Image().loadPng("cards/nincs_ilyen.png"));
}

// ---------------------------------------------------------------------------
// Játékmenet a tényleges UI-n keresztül (gombkattintásokkal)
// ---------------------------------------------------------------------------
static void testGameFlow(Assets& assets) {
  std::printf("[3] Játékmenet (UI kattintásokkal)\n");
  const char* savePath = "build/test_flow_scores.txt";
  std::remove(savePath);

  App app;
  app.init(&assets, savePath);
  app.resize(1280, 820);
  CHECK(app.debugPhase() == Phase::NameEntry);

  // üres név -> hiba
  app.debugClick(app.debugRects().nameStart);
  CHECK(app.debugPhase() == Phase::NameEntry);
  CHECK(!app.debugError().empty());

  // név beírása + Enter
  app.onKey('B', "B", false);
  app.onKey('a', "a", false);
  app.onKey('l', "l", false);
  app.onKey('i', "i", false);
  app.onKey(0xff0d, "", false);  // Enter
  CHECK(app.debugPhase() == Phase::Betting);
  CHECK(app.debugName() == "Bali");
  CHECK(app.debugBalance() == 5000);
  CHECK(app.debugBet() == 500);  // alap tét

  // tét beírása: kattints az összegre, gépelj 1200-at, Enter
  app.debugClick(app.debugRects().betValue);
  app.onKey('1', "1", false);
  app.onKey('2', "2", false);
  app.onKey('0', "0", false);
  app.onKey('0', "0", false);
  app.onKey(0xff0d, "", false);
  CHECK(app.debugBet() == 1200);

  // tét nem lehet nagyobb az egyenlegnél
  app.debugClick(app.debugRects().betValue);
  for (char c : std::string("999999")) app.onKey(static_cast<unsigned long>(c),
                                                  std::string(1, c), false);
  app.onKey(0xff0d, "", false);
  CHECK(app.debugBet() == 5000);
  CHECK(app.debugBet() <= app.debugBalance());

  // MAX gomb
  app.debugClick(app.debugRects().preset[3]);
  CHECK(app.debugBet() == 5000);
  // preset 500
  app.debugClick(app.debugRects().preset[1]);
  CHECK(app.debugBet() == 500);

  // osztás
  long long balBefore = app.debugBalance();
  app.debugClick(app.debugRects().deal);
  CHECK(app.debugPhase() == Phase::Holding);
  CHECK(app.debugBalance() == balBefore - 500);

  // öt különböző lap
  for (int i = 0; i < 5; ++i)
    for (int j = i + 1; j < 5; ++j) {
      const Card& a = app.debugHand()[static_cast<size_t>(i)];
      const Card& b = app.debugHand()[static_cast<size_t>(j)];
      CHECK(!(a.rank == b.rank && a.suit == b.suit));
    }

  // tartás: kattintsunk az első két lapra és a második TARTSD gombra
  app.debugClick(app.debugRects().card[0]);
  app.debugClick(app.debugRects().hold[1]);
  CHECK(app.debugHolds()[0]);
  CHECK(app.debugHolds()[1]);
  Card kept0 = app.debugHand()[0];
  Card kept1 = app.debugHand()[1];
  // újabb kattintás kikapcsolja
  app.debugClick(app.debugRects().hold[1]);
  CHECK(!app.debugHolds()[1]);
  app.debugClick(app.debugRects().hold[1]);
  CHECK(app.debugHolds()[1]);

  // csere
  app.debugClick(app.debugRects().deal);
  CHECK(app.debugPhase() == Phase::Showdown);
  CHECK(app.debugHand()[0].rank == kept0.rank &&
        app.debugHand()[0].suit == kept0.suit);
  CHECK(app.debugHand()[1].rank == kept1.rank &&
        app.debugHand()[1].suit == kept1.suit);

  // nyeremény = tét * szorzó
  CHECK(app.debugWin() ==
        static_cast<long long>(app.debugResult().multiplier) * 500);

  long long balanceAfterDeal = app.debugBalance();
  if (app.debugWin() > 0) {
    // duplázás: Piros vagy Fekete, majd Felír
    long long win = app.debugWin();
    app.debugClick(app.debugRects().red);
    if (app.debugWin() == win * 2) {
      // sikeres duplázás
      CHECK(app.debugPhase() == Phase::DoubleWon);
      // a duplázás ilyenkor lezárult: újabb Piros/Fekete nem hat
      long long winAfter = app.debugWin();
      app.debugClick(app.debugRects().black);
      CHECK(app.debugWin() == winAfter);
      app.debugClick(app.debugRects().collect);
      CHECK(app.debugPhase() == Phase::Betting);
      CHECK(app.debugBalance() == balanceAfterDeal + winAfter);
    } else {
      // elhibázott duplázás: a nyeremény elvész, a játék folytatódik
      CHECK(app.debugPhase() == Phase::DoubleLost);
      CHECK(app.debugWin() == 0);
      CHECK(app.debugBalance() == balanceAfterDeal);
      app.debugClick(app.debugRects().deal);
      CHECK(app.debugPhase() == Phase::Betting);
    }
  } else {
    // nincs nyeremény: a FELÍR nem ad hozzá semmit, Enterrel új kör indul
    CHECK(app.debugPhase() == Phase::Showdown);
    app.debugClick(app.debugRects().collect);
    CHECK(app.debugBalance() == balanceAfterDeal);
    CHECK(app.debugPhase() == Phase::Showdown);
    app.onKey(0xff0d, "", false);
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == balanceAfterDeal);
  }

  // mentés ellenőrzése: név + egyenleg a fájlban
  {
    PlayerStore s;
    CHECK(s.load(savePath));
    CHECK(s.exists("Bali"));
    CHECK(s.balance("Bali") == app.debugBalance());
  }

  // új játékos: név bekérése, a mentett egyenleg betöltése
  app.debugClick(app.debugRects().newName);
  CHECK(app.debugPhase() == Phase::NameEntry);
  app.onKey('B', "B", false);
  app.onKey('a', "a", false);
  app.onKey('l', "l", false);
  app.onKey('i', "i", false);
  app.onKey(0xff0d, "", false);
  CHECK(app.debugPhase() == Phase::Betting);
  {
    PlayerStore fresh;
    CHECK(fresh.load(savePath));
    CHECK(fresh.balance("Bali") == app.debugBalance());
    std::printf("    (folytatás egyenlege: %lld Ft)\n", app.debugBalance());
  }

  std::remove(savePath);
}

// ---------------------------------------------------------------------------
// Csőd és a név letiltása
// ---------------------------------------------------------------------------
static void testBankruptcy(Assets& assets) {
  std::printf("[4] Csőd és névletiltás\n");
  const char* savePath = "build/test_bankrupt_scores.txt";
  std::remove(savePath);
  {
    PlayerStore s;
    s.setBalance("Szerencsétlen", 200);
    s.save(savePath);
  }
  App app;
  app.init(&assets, savePath);
  app.resize(1280, 820);
  app.onKey('S', "S", false);
  for (char c : std::string("zerencsétlen")) app.onKey(static_cast<unsigned long>(c),
                                                        std::string(1, c), false);
  app.onKey(0xff0d, "", false);
  CHECK(app.debugPhase() == Phase::Betting);
  CHECK(app.debugBalance() == 200);

  // a 200 Ft-ot feltesszük (MAX), majd addig játszunk, míg el nem fogy
  // all-in is lehet: a kört még le kell játszani, a játék a kör végén ér véget
  int rounds = 0;
  while (app.debugPhase() != Phase::Bankrupt && rounds < 500) {
    ++rounds;
    if (app.debugPhase() == Phase::Betting) {
      app.debugClick(app.debugRects().preset[3]);  // MAX
      CHECK(app.debugBet() <= app.debugBalance());
      app.debugClick(app.debugRects().deal);
    } else if (app.debugPhase() == Phase::Holding) {
      app.debugClick(app.debugRects().deal);  // mindent eldobunk
    } else if (app.debugPhase() == Phase::Showdown) {
      long long win = app.debugWin();
      (void)win;
      app.debugClick(app.debugRects().collect);
      if (app.debugPhase() == Phase::Showdown) {
        // nem volt nyeremény: Enter -> új kör
        app.onKey(0xff0d, "", false);
      }
    } else if (app.debugPhase() == Phase::DoubleWon) {
      app.debugClick(app.debugRects().collect);
    } else if (app.debugPhase() == Phase::DoubleLost) {
      app.onKey(0xff0d, "", false);
    } else if (app.debugPhase() == Phase::Bankrupt) {
      break;
    }
  }
  CHECK(app.debugBalance() == 0);
  CHECK(app.debugPhase() == Phase::Bankrupt);

  // a név mentve 0-val
  {
    PlayerStore s;
    CHECK(s.load(savePath));
    CHECK(s.balance("Szerencsétlen") == 0);
  }

  // ugyanezzel a névvel nem lehet újra játszani
  App app2;
  app2.init(&assets, savePath);
  app2.resize(1280, 820);
  app2.onKey('S', "S", false);
  for (char c : std::string("zerencsétlen"))
    app2.onKey(static_cast<unsigned long>(c), std::string(1, c), false);
  app2.onKey(0xff0d, "", false);
  CHECK(app2.debugPhase() == Phase::NameEntry);
  CHECK(!app2.debugError().empty());

  // új névvel viszont igen, 5000 Ft-tal
  app2.onKey(0xffff, "", false);  // Delete nem töröl: a nevet kézzel állítjuk
  for (int i = 0; i < 14; ++i) app2.onKey(0xff08, "", false);
  for (char c : std::string("Új Játékos"))
    app2.onKey(static_cast<unsigned long>(c), std::string(1, c), false);
  app2.onKey(0xff0d, "", false);
  CHECK(app2.debugPhase() == Phase::Betting);
  CHECK(app2.debugBalance() == 5000);
  std::remove(savePath);
}

// ---------------------------------------------------------------------------
// Kisebb ablakméret (reszponzivitás) + renderelés nem függ az X-től
// ---------------------------------------------------------------------------
static void testRenderSizes(Assets& assets) {
  std::printf("[5] Renderelés különböző méretekben\n");
  App app;
  app.init(&assets, "build/test_render_scores.txt");
  app.demoSetBalance(5000);
  app.demoStart("Teszt");
  app.demoSetHand({C(14, 3), C(13, 3), C(12, 3), C(11, 3), C(10, 3)}, 500);

  const int sizes[][2] = {{1280, 820}, {1600, 1000}, {1000, 640}, {900, 600}};
  Canvas c;
  for (const auto& s : sizes) {
    c.resize(s[0], s[1]);
    app.resize(s[0], s[1]);
    app.render(c);
    // ne legyen üres a kép
    bool nonEmpty = false;
    for (uint32_t p : c.px)
      if (p != 0) {
        nonEmpty = true;
        break;
      }
    CHECK(nonEmpty);
    std::printf("    %dx%d rendben\n", s[0], s[1]);
  }
  std::remove("build/test_render_scores.txt");
}

// ---------------------------------------------------------------------------
// PNG-dekódoló: mind a 55 kártya
// ---------------------------------------------------------------------------
static void testAllCards() {
  std::printf("[6] Összes kártyakép dekódolása\n");
  int ok = 0;
  for (int suit = 0; suit < 4; ++suit) {
    for (int rank = 2; rank <= 14; ++rank) {
      Image img;
      if (img.loadPng("cards/" + cardFileName(Card{rank, suit}))) ++ok;
    }
  }
  CHECK(ok == 52);
  const char* backs[] = {"cards/card_back_red.png", "cards/card_back_blue.png",
                         "cards/card_back_black.png"};
  for (const char* b : backs) {
    Image img;
    CHECK(img.loadPng(b));
  }
}

int main() {
  Assets assets;
  assets.load("cards");
  if (!assets.loaded) {
    std::printf("HIBA: a kártyák nem tölthetők be (%s)\n", assets.error.c_str());
    return 2;
  }

  testEvaluation();
  testHelpers();
  testGameFlow(assets);
  testBankruptcy(assets);
  testRenderSizes(assets);
  testAllCards();

  std::printf("\n%d ellenőrzés, %d hiba\n", gChecks, gFailures);
  return gFailures == 0 ? 0 : 1;
}
