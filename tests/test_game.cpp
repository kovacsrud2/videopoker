// Egység- és folyamattesztek a video póker játéklogikájához és felületéhez.
// X szerver nélkül futtatható:  make test
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app_host.h"
#include "game.h"
#include "image.h"
#include "cards_loader.h"
#include "secure_store.h"
#include "platform.h"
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
// ---------------------------------------------------------------------------
// Kártyaképek betöltése a tesztekhez: első helyen a modul (mint a játékban),
// a cards/ mappa csak tartalék. Így a tesztek a mappa nélkül is futnak.
// ---------------------------------------------------------------------------
static const char* testModulePath() {
#ifdef _WIN32
  return "build\\videopoker_cards.dll";
#else
  return "build/libvideopoker_cards.so";
#endif
}

static CardsModule& testModule() {
  static CardsModule module;
  static bool tried = false;
  if (!tried) {
    tried = true;
    if (fileExists(testModulePath())) module.load("build");
  }
  return module;
}

static bool loadTestAssets(Assets& assets) {
  // 1) a tesztprogramba ágyazott csomag (mint a játékban)
  static EmbeddedCards embedded;
  static bool embeddedTried = false;
  if (!embeddedTried) {
    embeddedTried = true;
    embedded.loadFromSelf();
  }
  if (embedded.found && assets.loadFromEmbedded(embedded)) return true;
  // 2) külön DLL/.so
  CardsModule& module = testModule();
  if (module.isLoaded() && assets.loadFromModule(module)) return true;
  // 3) cards/ mappa
  assets.load("cards");
  return assets.loaded;
}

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

  // képdekódolás: 3 különböző PNG (alfa, színmélység) - a modulból
  Assets imgs;
  CHECK(loadTestAssets(imgs));
  const Image& img = *imgs.face(Card{14, 3});
  CHECK(img.width == 500 && img.height == 726);
  CHECK(img.hasAlpha);
  const Image& back = imgs.back;
  CHECK(back.width == 686 && back.height == 976);
  CHECK(!back.hasAlpha);
  const Image& heart = *imgs.face(Card{13, 2});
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
      // sikeres duplázás -> a sorozat folytatható (Showdown marad)
      CHECK(app.debugPhase() == Phase::Showdown);
      long long winAfter = app.debugWin();
      app.debugClick(app.debugRects().collect);
      CHECK(app.debugPhase() == Phase::Betting);
      CHECK(app.debugBalance() == balanceAfterDeal + winAfter);
    } else {
      // elhibázott duplázás: a nyeremény elvész, a játék folytatódik
      CHECK(app.debugPhase() == Phase::DoubleLost);
      CHECK(app.debugWin() == 0);
      CHECK(app.debugBalance() == balanceAfterDeal);
      // a duplázás után Enterrel (vagy a FELÍR-rel) lehet továbblépni
      CHECK(app.debugPhase() == Phase::DoubleLost);
      app.debugClick(app.debugRects().collect);
      CHECK(app.debugPhase() == Phase::Betting);
      CHECK(app.debugBalance() == balanceAfterDeal);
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
// A kiértékelés utáni továbblépés a lenti gombbal (regressziós teszt)
// ---------------------------------------------------------------------------
static void testNextRoundButtons(Assets& assets) {
  std::printf("[3b] Következő kör indítása gombbal a kiértékelés után\n");
  const char* savePath = "build/test_nextround_scores.txt";
  std::remove(savePath);
  App app;
  app.init(&assets, savePath);
  app.resize(1280, 820);
  app.onKey('T', "T", false);
  app.onKey('e', "e", false);
  app.onKey('s', "s", false);
  app.onKey('z', "z", false);
  app.onKey('t', "t", false);
  app.onKey(0xff0d, "", false);
  CHECK(app.debugPhase() == Phase::Betting);

  // 1) Nyeremény NÉLKÜLI kiértékelés -> a KÖVETKEZŐ gomb indítja a következő kört
  {
    app.demoSetBalance(5000);
    app.demoSetHand({C(2, 0), C(5, 1), C(8, 2), C(10, 3), C(13, 0)}, 500);
    CHECK(app.debugResult().kind == HandKind::Nothing);
    CHECK(app.debugPhase() == Phase::Showdown);
    CHECK(app.debugWin() == 0);
    // a lenti gomb ekkor aktív kell legyen, és kattintásra új kört indít
    app.debugClick(app.debugRects().deal);
    CHECK(app.debugPhase() == Phase::Betting);
  }

  // 2) Nyerő kéz -> KÖVETKEZŐ helyett előbb Felír; Felír után Betting
  {
    app.demoSetBalance(4000);
    app.demoSetHand({C(11, 0), C(11, 2), C(11, 1), C(11, 3), C(4, 2)}, 500);
    CHECK(app.debugWin() > 0);
    CHECK(app.debugPhase() == Phase::Showdown);
    long long bal = app.debugBalance();
    app.debugClick(app.debugRects().collect);
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == bal + 500 * 25);
  }

  // 2b) Láncolt duplázás: sikeres tipp után ÚJRA lehet duplázni, amíg a játékos
  //     el nem veszti, vagy fel nem írja
  {
    app.demoSetBalance(4000);
    app.demoSetHand({C(12, 0), C(12, 2), C(12, 1), C(12, 3), C(4, 2)}, 100);
    CHECK(app.debugPhase() == Phase::Showdown);
    long long win = app.debugWin();  // póker: 100 * 25
    CHECK(win == 2500);

    // 1. duplázás: tippeljünk pirosra, és nézzük a tényleges eredményt
    app.debugClick(app.debugRects().red);
    if (app.debugWin() == win * 2) {
      // sikerült: a duplázás FOLYTATHATÓ (Showdown marad, nem DoubleWon)
      CHECK(app.debugPhase() == Phase::Showdown);
      CHECK(app.debugWin() == win * 2);

      // 2. tipp is működik (újabb paklihúzás)
      long long before = app.debugWin();
      app.debugClick(app.debugRects().black);
      if (app.debugWin() == before * 2) {
        CHECK(app.debugPhase() == Phase::Showdown);
        CHECK(before * 2 == win * 4);
        // 3. tipp: akár talál, akár nem, konzisztens állapotba kell kerülni
        long long third = app.debugWin();
        app.debugClick(app.debugRects().red);
        if (app.debugWin() == third * 2) {
          CHECK(app.debugPhase() == Phase::Showdown);
          CHECK(app.debugWin() == win * 8);
        } else {
          CHECK(app.debugWin() == 0);
          CHECK(app.debugPhase() == Phase::DoubleLost);
        }
      } else {
        CHECK(app.debugWin() == 0);
        CHECK(app.debugPhase() == Phase::DoubleLost);
      }
    } else {
      // elsőre elhibázta: a nyeremény elvész, a sorozat véget ér
      CHECK(app.debugWin() == 0);
      CHECK(app.debugPhase() == Phase::DoubleLost);
    }
    if (app.debugPhase() == Phase::DoubleLost) {
      app.debugClick(app.debugRects().deal);   // ÚJ OSZTÁS
      CHECK(app.debugPhase() == Phase::Betting);
    } else {
      // láncolt állapotból a FELÍR lezárja a sorozatot
      long long bal = app.debugBalance();
      long long w = app.debugWin();
      app.debugClick(app.debugRects().collect);
      CHECK(app.debugPhase() == Phase::Betting);
      CHECK(app.debugBalance() == bal + w);
    }
  }

  // 2c) Determinisztikus láncolás: kézzel beállított állapotokkal
  {
    app.demoSetBalance(1000);
    app.demoSetHand({C(11, 0), C(11, 2), C(2, 1), C(7, 3), C(9, 0)}, 200);
    CHECK(app.debugWin() == 200);         // J pár
    long long w = app.debugWin();
    // szimulált sikeres duplázások (a demo állapot beállító a Showdownban marad)
    for (int i = 0; i < 4; ++i) {
      app.demoSetDouble(C(7, 2), w * 2, true);
      w *= 2;
    }
    CHECK(app.debugWin() == 200 * 16);    // 4 sikeres duplázás
    long long bal = app.debugBalance();
    app.debugClick(app.debugRects().collect);
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == bal + 200 * 16);
  }

  // 2d) Nyeremény + KÖVETKEZŐ gomb: a nyeremény nem veszik el, felíródik
  {
    app.demoSetBalance(2000);
    app.demoSetHand({C(13, 1), C(13, 3), C(2, 0), C(4, 1), C(6, 2)}, 300);
    long long win = app.debugWin();      // K pár = 300
    CHECK(win == 300);
    CHECK(app.debugPhase() == Phase::Showdown);
    long long bal = app.debugBalance();
    app.debugClick(app.debugRects().deal);   // KÖVETKEZŐ
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == bal + win);
    CHECK(app.debugWin() == 0);

    // ugyanez Enterrel
    app.demoSetHand({C(12, 1), C(12, 3), C(3, 0), C(5, 1), C(7, 2)}, 300);
    CHECK(app.debugWin() == 300);
    bal = app.debugBalance();
    app.onKey(0xff0d, "", false);
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == bal + 300);
  }

  // 3) Sikertelen duplázás -> ÚJ OSZTÁS gomb
  {
    app.demoSetBalance(3000);
    app.demoSetHand({C(14, 3), C(13, 3), C(12, 3), C(11, 3), C(10, 3)}, 500);
    CHECK(app.debugWin() == 500 * 250);
    app.demoSetDouble(C(7, 2), 0, false);  // piros lap, de vesztes lett a tipp
    CHECK(app.debugPhase() == Phase::DoubleLost);
    app.debugClick(app.debugRects().deal);
    CHECK(app.debugPhase() == Phase::Betting);
  }

  // 4) Teljes kör gombokkal: osztás -> csere -> (értékelés) -> következő
  {
    app.debugClick(app.debugRects().deal);  // osztás
    CHECK(app.debugPhase() == Phase::Holding);
    app.debugClick(app.debugRects().deal);  // csere
    CHECK(app.debugPhase() == Phase::Showdown);
    bool hadWin = app.debugWin() > 0;
    if (hadWin) {
      app.debugClick(app.debugRects().collect);
    } else {
      app.debugClick(app.debugRects().deal);  // KÖVETKEZŐ
    }
    CHECK(app.debugPhase() == Phase::Betting);
  }

  std::remove(savePath);
}

// ---------------------------------------------------------------------------
// Félbeszakított játék folytatása (kilépés -> újraindítás)
// ---------------------------------------------------------------------------
static void testSessionResume(Assets& assets) {
  std::printf("[3c] Játék folytatása kilépés után\n");
  const std::string savePath = "build/test_session_scores.txt";
  const std::string sessPath = "build/test_session_scores.session";
  std::remove(savePath.c_str());
  std::remove(sessPath.c_str());

  std::string name;
  std::array<Card, 5> hand{};
  std::array<bool, 5> holds{};
  long long balance = 0, bet = 0;

  // --- 1. munkamenet: játék közben (tartás) kilépünk
  {
    App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    app.onKey('F', "F", false);
    app.onKey('o', "o", false);
    app.onKey('l', "o", false);
    app.onKey('y', "y", false);
    app.onKey('t', "t", false);
    app.onKey(0xff0d, "", false);
    app.demoSetBet(700);
    CHECK(app.debugPhase() == Phase::Betting);
    app.debugClick(app.debugRects().deal);          // osztás
    CHECK(app.debugPhase() == Phase::Holding);
    app.debugClick(app.debugRects().hold[0]);       // tartás: 1. lap
    app.debugClick(app.debugRects().hold[3]);       // tartás: 4. lap
    CHECK(app.debugHolds()[0] && app.debugHolds()[3]);

    name = app.debugName();
    hand = app.debugHand();
    holds = app.debugHolds();
    balance = app.debugBalance();
    bet = app.debugBet();
    CHECK(app.debugBalance() == 5000 - 700);
    app.saveSession();                              // ezt hívja kilépéskor a főprogram
    CHECK(app.sessionPath() == sessPath);
  }

  // --- 2. munkamenet: indítás -> ugyanott folytatjuk
  {
    App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    CHECK(app.loadSession());
    CHECK(app.debugName() == name);
    CHECK(app.debugPhase() == Phase::Holding);
    CHECK(app.debugBalance() == balance);
    CHECK(app.debugBet() == bet);
    CHECK(app.debugHand()[0].rank == hand[0].rank &&
          app.debugHand()[0].suit == hand[0].suit);
    CHECK(app.debugHand()[4].rank == hand[4].rank &&
          app.debugHand()[4].suit == hand[4].suit);
    CHECK(app.debugHolds()[0] && app.debugHolds()[3]);

    // a csere után nem jöhet ismétlődő lap (a pakli állapota is mentődött)
    {
      // diagnosztika: a betöltött pakli állapota konzisztens-e
      int dup = 0;
      for (int i = 0; i < 5; ++i)
        for (int j = i + 1; j < 5; ++j) {
          const Card& a = app.debugHand()[static_cast<size_t>(i)];
          const Card& b = app.debugHand()[static_cast<size_t>(j)];
          if (a.rank == b.rank && a.suit == b.suit) ++dup;
        }
      CHECK(dup == 0);
    }
    app.debugClick(app.debugRects().deal);          // csere
    CHECK(app.debugPhase() == Phase::Showdown);
    for (int i = 0; i < 5; ++i)
      for (int j = i + 1; j < 5; ++j) {
        const Card& a = app.debugHand()[static_cast<size_t>(i)];
        const Card& b = app.debugHand()[static_cast<size_t>(j)];
        CHECK(!(a.rank == b.rank && a.suit == b.suit));
      }
    // a kitartott lapok nem változtak
    CHECK(app.debugHand()[0].rank == hand[0].rank &&
          app.debugHand()[0].suit == hand[0].suit);
    CHECK(app.debugHand()[3].rank == hand[3].rank &&
          app.debugHand()[3].suit == hand[3].suit);

    // --- 3. munkamenet: duplázás közben (nyereménnyel) lépünk ki
    if (app.debugWin() == 0) {
      // ha nincs nyeremény, kézzel állítunk be nyerő állapotot
      app.demoSetBalance(3000);
      app.demoSetHand({C(12, 0), C(12, 2), C(12, 1), C(12, 3), C(4, 2)}, 200);
    }
    CHECK(app.debugWin() > 0);
    app.saveSession();
  }

  {
    App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    CHECK(app.loadSession());
    CHECK(app.debugPhase() == Phase::Showdown);
    CHECK(app.debugWin() > 0);
    long long win = app.debugWin();
    long long bal = app.debugBalance();
    // a nyeremény felírása után az egyenleg helyes
    app.debugClick(app.debugRects().collect);
    CHECK(app.debugPhase() == Phase::Betting);
    CHECK(app.debugBalance() == bal + win);
  }

  // --- 4. a mentés nem tölthető vissza csőd után / új játékosnál
  {
    App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    CHECK(app.loadSession());
    app.debugClick(app.debugRects().newName);   // új játékos: a session törlődik
    CHECK(app.debugPhase() == Phase::NameEntry);
    App app2;
    app2.init(&assets, savePath);
    app2.resize(1280, 820);
    CHECK(!app2.loadSession());
    CHECK(app2.debugPhase() == Phase::NameEntry);
  }

  // --- 5. sérült / hiányos mentés: nem töltődik be, nem omlik össze
  {
    FILE* f = std::fopen(sessPath.c_str(), "wb");
    CHECK(f != nullptr);
    const char* junk = "videopoker-session 1\nname\tX\nphase\t99\n";
    if (f) {
      std::fwrite(junk, 1, std::strlen(junk), f);
      std::fclose(f);
    }
    App app;
    app.init(&assets, savePath);
    app.resize(1280, 820);
    CHECK(!app.loadSession());
    CHECK(app.debugPhase() == Phase::NameEntry);
    std::remove(sessPath.c_str());
  }

  std::remove(savePath.c_str());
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
  Assets imgs;
  CHECK(loadTestAssets(imgs));
  int ok = 0;
  for (int suit = 0; suit < 4; ++suit)
    for (int rank = 2; rank <= 14; ++rank)
      if (imgs.face(Card{rank, suit}) && imgs.face(Card{rank, suit})->width > 0)
        ++ok;
  CHECK(ok == 52);
  CHECK(imgs.back.width > 0);
}

// ---------------------------------------------------------------------------
// A platformfüggetlen gazdagép-réteg: init, méretezés, frame, billentyű-utak
// (ezt használja a Linux/X11 és a Windows/GDI változat is)
// ---------------------------------------------------------------------------
static void testAppHost() {
  std::printf("[7] Közös gazdagép-réteg (AppHost)\n");
  vp::AppHost host;
  CHECK(host.init());
  if (!host.lastError().empty())
    std::printf("    hiba: %s\n", host.lastError().c_str());
  // a kártyák az exe-be ágyazva vannak (vagy DLL-ből / cards/ mappából jönnek)
  CHECK(!host.assetsSource().empty());
  CHECK(!host.assets().fromDll || !host.cardsDir().empty() ||
        host.assetsSource() == "beépített erőforrás");
  CHECK(host.assets().loaded);
  CHECK(!host.savePath().empty());
  CHECK(host.width() == 1280 && host.height() == 820);

  host.setSize(1000, 640);
  CHECK(host.width() == 1000 && host.height() == 640);
  host.renderFrame();
  CHECK(host.canvas().px.size() == static_cast<size_t>(1000) * 640);

  // név beírása Char-eseményekkel (így megy Windowson és X11-en is)
  auto typeText = [&](const std::string& utf8) {
    size_t i = 0;
    while (i < utf8.size()) {
      unsigned char c = static_cast<unsigned char>(utf8[i]);
      vp::KeyEvent ev;
      ev.key = vp::Key::Char;
      ev.text = utf8.substr(i, 1);
      ev.ch = c;
      if (c >= 0xC0) {
        // többbájtos UTF-8: együtt adjuk át, a kódpontot kiszámolva
        size_t len = (c >> 4) == 0xE ? 3 : 2;
        ev.text = utf8.substr(i, len);
        ev.ch = c < 0xE0 ? static_cast<char32_t>(((c & 0x1F) << 6) |
                                                (static_cast<unsigned char>(utf8[i + 1]) & 0x3F))
                         : static_cast<char32_t>(((c & 0x0F) << 12) |
                                                 ((static_cast<unsigned char>(utf8[i + 1]) & 0x3F) << 6) |
                                                 (static_cast<unsigned char>(utf8[i + 2]) & 0x3F));
        i += len;
      } else {
        i += 1;
      }
      host.onKey(ev);
    }
  };
  auto press = [&](vp::Key k) {
    vp::KeyEvent ev;
    ev.key = k;
    host.onKey(ev);
  };

  typeText("J\xC3\xA1nos");  // "János"
  press(vp::Key::Enter);
  CHECK(host.app().debugPhase() == vp::Phase::Betting);
  CHECK(host.app().debugName() == "J\xC3\xA1nos");
  CHECK(host.app().debugBalance() == 5000);

  // tét beírása a billentyűzettel + Enter
  host.app().debugClick(host.app().debugRects().betValue);
  typeText("250");
  press(vp::Key::Enter);
  CHECK(host.app().debugBet() == 250);

  // osztás, tartás szóközzel, csere Enterrel
  press(vp::Key::Enter);  // osztás
  CHECK(host.app().debugPhase() == vp::Phase::Holding);
  press(vp::Key::Space);
  CHECK(host.app().debugHolds()[0]);
  press(vp::Key::Enter);  // csere
  CHECK(host.app().debugPhase() == vp::Phase::Showdown);

  // Escape a névbekérőnél törli a beírt nevet
  host.app().debugClick(host.app().debugRects().collect);  // felírás / tovább
  host.app().debugClick(host.app().debugRects().newName);
  CHECK(host.app().debugPhase() == vp::Phase::NameEntry);
  typeText("Teszt");
  press(vp::Key::Escape);
  press(vp::Key::Enter);
  // Escape után üres a mező, ezért hibaüzenet kell, hogy legyen
  CHECK(host.app().debugPhase() == vp::Phase::NameEntry);
  CHECK(!host.app().debugError().empty());
  std::remove(host.savePath().c_str());
}

// ---------------------------------------------------------------------------
// Kártyaképek a modulból (videopoker_cards.dll / .so)
// ---------------------------------------------------------------------------
static void testCardsModule() {
  std::printf("[8] Kártyaképek a modulból (DLL)\n");
#ifdef _WIN32
  const std::string modulePath = "build/videopoker_cards.dll";
#else
  const std::string modulePath = "build/libvideopoker_cards.so";
#endif
  if (!fileExists(modulePath)) {
    std::printf("  (a modul nem épült meg, a teszt kimarad)\n");
    return;
  }

  CardsModule module;
  CHECK(module.load("build"));
  CHECK(module.isLoaded());
  CHECK(module.count() == 55);
  CHECK(module.find("ace_of_spades.png") >= 0);
  CHECK(module.find("card_back_red.png") >= 0);
  CHECK(module.find("nincs_ilyen.png") < 0);
  {
    // érvénytelen indexek: nem omlik össze, hamisat ad
    std::string name;
    const unsigned char* data = nullptr;
    unsigned int size = 0;
    CHECK(!module.entry(-1, name, data, size));
    CHECK(!module.entry(module.count(), name, data, size));
    CHECK(module.entry(0, name, data, size));
    CHECK(!name.empty());
    CHECK(size > 0);
  }
  {
    // a PNG bájtjai érvényesek (mind a 55)
    int good = 0;
    for (int i = 0; i < module.count(); ++i) {
      std::string name;
      const unsigned char* data = nullptr;
      unsigned int size = 0;
      if (!module.entry(i, name, data, size)) continue;
      if (!data || size < 8) continue;
      static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
      if (std::memcmp(data, sig, 8) == 0) ++good;
    }
    CHECK(good == 55);
  }

  // minden kártyakép dekódolható a modulból
  Assets fromDll;
  CHECK(fromDll.loadFromModule(module));
  CHECK(fromDll.loaded);
  CHECK(fromDll.fromDll);
  CHECK(fromDll.face(Card{14, 3}) != nullptr);
  CHECK(fromDll.face(Card{14, 3})->width > 0);
  CHECK(fromDll.back.width > 0);

  // ugyanaz a kép a mappából és a DLL-ből (ha a fejlesztői cards/ mappa megvan)
  Assets fromDir;
  fromDir.load("cards");
  if (!fromDir.loaded) {
    std::printf("  (nincs cards/ mappa - a mappa-osszevetes kimarad)\n");
  }
  bool same = true;
  for (int suit = 0; suit < 4 && same && fromDir.loaded; ++suit)
    for (int rank = 2; rank <= 14 && same; ++rank) {
      const Image* a = fromDll.face(Card{rank, suit});
      const Image* b = fromDir.face(Card{rank, suit});
      if (!a || !b || a->width != b->width || a->height != b->height)
        same = false;
      else if (a->bgrx != b->bgrx)
        same = false;
    }
  CHECK(same);

  // nem létező DLL: hibaüzenet, nem összeomlás
  // (a load() az exe mellett/munkakönyvtárban is keres, ezért izolált névvel)
  CardsModule missing;
  CHECK(!missing.load("build/nincs_ilyen_mappa",
                      "nincs_ilyen_modul_12345.dll"));
  CHECK(!missing.isLoaded());
  CHECK(!missing.error().empty());

  // a DLL nélkül is működik a játék (a cards/ mappáról), ha az megvan
  Assets fallback;
  fallback.load("cards");
  if (fileExists("cards/ace_of_spades.png")) {
    CHECK(fallback.loaded);
    CHECK(!fallback.fromDll);
  } else {
    std::printf("  (nincs cards/ mappa - a tartalek utvonal tesztje kimarad)\n");
  }
}

// ---------------------------------------------------------------------------
// Az exe-be ágyazott kártyaképek (ez az alapértelmezett út)
// ---------------------------------------------------------------------------
static void testEmbeddedCards() {
  std::printf("[9] Beágyazott kártyaképek (egyetlen exe)\n");
  EmbeddedCards cards;
  CHECK(cards.loadFromSelf());
  CHECK(cards.found);
  CHECK(cards.count() == 55);

  // minden szükséges kép benne van, és érvényes PNG
  int good = 0;
  for (int suit = 0; suit < 4; ++suit)
    for (int rank = 2; rank <= 14; ++rank) {
      const unsigned char* data = nullptr;
      unsigned int size = 0;
      if (!cards.find(cardFileName(Card{rank, suit}), data, size)) continue;
      static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
      if (size > 8 && std::memcmp(data, sig, 8) == 0) ++good;
    }
  CHECK(good == 52);

  // a hátlapok is
  {
    const unsigned char* d = nullptr;
    unsigned int sz = 0;
    CHECK(cards.find("card_back_red.png", d, sz) && sz > 8);
    CHECK(cards.find("card_back_blue.png", d, sz) && sz > 8);
    CHECK(cards.find("card_back_black.png", d, sz) && sz > 8);
  }

  // nem létező név: nem omlik össze
  {
    const unsigned char* d = nullptr;
    unsigned int sz = 0;
    CHECK(!cards.find("nincs_ilyen_kep.png", d, sz));
    CHECK(!cards.find("", d, sz));
  }

  // nevek sorrendben, nincs ismétlődés
  {
    std::vector<std::string> names;
    std::string name;
    for (int i = 0; i < cards.count(); ++i) {
      CHECK(cards.entryName(i, name));
      names.push_back(name);
    }
    CHECK(names.size() == 55);
    bool dup = false;
    for (size_t i = 0; i < names.size() && !dup; ++i)
      for (size_t j = i + 1; j < names.size(); ++j)
        if (names[i] == names[j]) { dup = true; break; }
    CHECK(!dup);
    CHECK(!cards.entryName(-1, name));
    CHECK(!cards.entryName(cards.count(), name));
  }

  // a beágyazott képek dekódolhatók és azonosak a mappából töltöttekkel
  Assets embedded;
  CHECK(embedded.loadFromEmbedded(cards));
  CHECK(embedded.loaded);
  CHECK(!embedded.fromDll);
  CHECK(embedded.face(Card{14, 3}) != nullptr);
  CHECK(embedded.face(Card{14, 3})->width == 500);
  CHECK(embedded.back.width > 0);

  Assets fromDir;
  fromDir.load("cards");
  if (fromDir.loaded) {
    bool same = true;
    for (int suit = 0; suit < 4 && same; ++suit)
      for (int rank = 2; rank <= 14 && same; ++rank) {
        const Image* a = embedded.face(Card{rank, suit});
        const Image* b = fromDir.face(Card{rank, suit});
        if (!a || !b || a->bgrx != b->bgrx) same = false;
      }
    CHECK(same);
  }
}

// ---------------------------------------------------------------------------
// Titkosított, integritás-védett mentésfájlok
// ---------------------------------------------------------------------------
static void testSecureStore() {
  std::printf("[10] Titkosított mentés (olvashatatlan, manipuláció-védett)\n");

  // SHA-256 ismert vektorok
  {
    struct { const char* in; const char* hex; } vec[] = {
        {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
    };
    for (const auto& v : vec) {
      unsigned char d[32];
      sha256(reinterpret_cast<const unsigned char*>(v.in),
             std::string(v.in).size(), d);
      std::string hex;
      for (int i = 0; i < 32; ++i) {
        static const char* h = "0123456789abcdef";
        hex += h[d[i] >> 4];
        hex += h[d[i] & 15];
      }
      CHECK(hex == v.hex);
    }
  }

  // pecsételés / visszafejtés
  const std::string plain = "Anna\t5000\nBela\t1200\n";
  std::string sealed = secureSeal(plain);
  CHECK(looksSealed(sealed));
  std::string opened;
  CHECK(secureOpen(sealed, opened));
  CHECK(opened == plain);
  CHECK(sealed.find("Anna") == std::string::npos);
  CHECK(sealed.find("5000") == std::string::npos);
  // két mentés nem azonos (véletlen iv)
  CHECK(secureSeal(plain) != sealed);

  // minden egyes bájt módosítása -> elutasítás
  {
    int caught = 0;
    for (size_t i = 0; i < sealed.size(); ++i) {
      std::string t = sealed;
      t[i] = static_cast<char>(t[i] ^ 0x02);
      std::string o;
      if (!secureOpen(t, o)) ++caught;
    }
    CHECK(caught == static_cast<int>(sealed.size()));
  }

  // egyenlegek: írás/olvasás a titkosított fájlon át
  const std::string path = "build/test_secure_scores.bin";
  std::remove(path.c_str());
  {
    PlayerStore store;
    store.setBalance("Anna", 4200);
    store.setBalance("Béla", 17500);
    CHECK(store.save(path));
  }
  {
    PlayerStore store;
    CHECK(store.load(path));
    CHECK(store.status() == PlayerStore::LoadStatus::Ok);
    CHECK(store.balance("Anna") == 4200);
    CHECK(store.balance("Béla") == 17500);
  }

  // a fájl nem olvasható szövegként
  {
    FILE* f = std::fopen(path.c_str(), "rb");
    CHECK(f != nullptr);
    std::string raw;
    char buf[512];
    size_t n;
    while (f && (n = std::fread(buf, 1, sizeof(buf), f)) > 0) raw.append(buf, n);
    if (f) std::fclose(f);
    CHECK(raw.find("Anna") == std::string::npos);
    CHECK(raw.find("4200") == std::string::npos);
    CHECK(looksSealed(raw));
  }

  // kézi módosítás (1 bájt) -> a program nem fogadja el
  {
    FILE* f = std::fopen(path.c_str(), "r+b");
    CHECK(f != nullptr);
    if (f) {
      std::fseek(f, 0, SEEK_END);
      long sz = std::ftell(f);
      std::fseek(f, sz - 1, SEEK_SET);
      std::fputc('X', f);
      std::fclose(f);
    }
    PlayerStore store;
    CHECK(!store.load(path));
    CHECK(store.status() == PlayerStore::LoadStatus::Tampered);
    CHECK(store.balance("Anna") == -1);       // nem használja a hamis adatot
  }

  // sima szöveges (hamis) fájl -> elutasítva
  {
    FILE* f = std::fopen(path.c_str(), "wb");
    CHECK(f != nullptr);
    const char* fake = "Anna\t99999999\n";
    if (f) {
      std::fwrite(fake, 1, std::strlen(fake), f);
      std::fclose(f);
    }
    PlayerStore store;
    CHECK(!store.load(path));
    CHECK(store.status() == PlayerStore::LoadStatus::Tampered);
    CHECK(store.balance("Anna") == -1);
  }
  std::remove(path.c_str());

  // régi (szöveges) mentés átvétele, majd titkosítottá válik
  {
    const std::string legacyPath = "build/test_legacy_scores.txt";
    std::remove(legacyPath.c_str());
    FILE* f = std::fopen(legacyPath.c_str(), "wb");
    CHECK(f != nullptr);
    const char* legacy = "Régi Játékos\t4800\nMasik\t1200\n";
    if (f) {
      std::fwrite(legacy, 1, std::strlen(legacy), f);
      std::fclose(f);
    }
    // A régi mentés csak akkor vehető át, ha a program indításakor már megvolt
    // (a cutoff a teszt indítási ideje). Így egy később létrehozott hamis
    // szöveges fájl nem csempészhető be.
    // A program indítása a fájl létrehozása ELŐTT volt (a játék futás közben,
    // a mentéskor írja a fájlt) - ezt szimuláljuk egy órával korábbi idővel.
    const long long startedAt = fileModifiedTime(exePath()) + 3600;
    PlayerStore store;
    CHECK(store.load(legacyPath, startedAt));
    CHECK(store.status() == PlayerStore::LoadStatus::Ok);
    CHECK(store.legacyFormat());
    CHECK(store.balance("Régi Játékos") == 4800);
    CHECK(store.balance("Masik") == 1200);
    // átírás titkosítottra: utána már nem szöveges
    CHECK(store.save(legacyPath));
    FILE* g = std::fopen(legacyPath.c_str(), "rb");
    std::string raw;
    if (g) {
      char buf[512];
      size_t n;
      while ((n = std::fread(buf, 1, sizeof(buf), g)) > 0) raw.append(buf, n);
      std::fclose(g);
    }
    CHECK(looksSealed(raw));
    CHECK(raw.find("Régi") == std::string::npos);
    PlayerStore again;
    CHECK(again.load(legacyPath, startedAt));
    CHECK(!again.legacyFormat());
    CHECK(again.balance("Régi Játékos") == 4800);

    // Ha a szöveges fájl a program indítása UTÁN jött létre (kézi hamisítás),
    // nem vesszük át: ilyenkor a referencia-idő a korábbi indítás.
    FILE* h = std::fopen((legacyPath + ".new").c_str(), "wb");
    if (h) {
      std::fwrite(legacy, 1, std::strlen(legacy), h);
      std::fclose(h);
    }
    PlayerStore later;
    CHECK(!later.load(legacyPath + ".new", startedAt - 3600));
    CHECK(later.status() == PlayerStore::LoadStatus::Tampered);
    CHECK(later.balance("Régi Játékos") == -1);
    std::remove((legacyPath + ".new").c_str());
    std::remove(legacyPath.c_str());
  }

  // a félbeszakított játék (session) is titkosított és védett
  {
    const std::string sess = "build/test_secure_session.bin";
    std::remove(sess.c_str());
    const std::string content = "videopoker-session 1\nname\tAnna\n";
    {
      FILE* f = std::fopen(sess.c_str(), "wb");
      CHECK(f != nullptr);
      const std::string sealedSession = secureSeal(content);
      if (f) {
        std::fwrite(sealedSession.data(), 1, sealedSession.size(), f);
        std::fclose(f);
      }
      CHECK(sealedSession.find("Anna") == std::string::npos);
    }
    // olvasás: ugyanaz, mint a játékban
    {
      FILE* f = std::fopen(sess.c_str(), "rb");
      std::string raw;
      if (f) {
        char buf[512];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) raw.append(buf, n);
        std::fclose(f);
      }
      std::string plain;
      CHECK(secureOpen(raw, plain));
      CHECK(plain == content);
    }
    // egy bájt megváltoztatása: nem nyitható meg -> a játék nem folytatja
    {
      FILE* f = std::fopen(sess.c_str(), "r+b");
      if (f) {
        std::fseek(f, 20, SEEK_SET);
        int c = std::fgetc(f);
        std::fseek(f, 20, SEEK_SET);
        std::fputc(c ^ 0x40, f);
        std::fclose(f);
      }
      FILE* rf = std::fopen(sess.c_str(), "rb");
      std::string raw;
      if (rf) {
        char buf[512];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), rf)) > 0) raw.append(buf, n);
        std::fclose(rf);
      }
      std::string plain;
      CHECK(!secureOpen(raw, plain));
    }
    std::remove(sess.c_str());
  }

  // hiányzó fájl: nem hiba, csak „még nincs mentés”
  {
    PlayerStore store;
    CHECK(!store.load("build/nincs_ilyen_mentes.bin"));
    CHECK(store.status() == PlayerStore::LoadStatus::Missing);
  }
}

int main() {
  // A kártyák forrása ugyanaz, mint a játékban: első helyen a tesztprogramba
  // ágyazott csomag, aztán a külön DLL (.so), végül a cards/ mappa.
  Assets assets;
  if (!loadTestAssets(assets)) {
    std::printf("HIBA: a kártyák nem tölthetők be (%s)\n", assets.error.c_str());
    return 2;
  }

  testEvaluation();
  testHelpers();
  testGameFlow(assets);
  testNextRoundButtons(assets);
  testSessionResume(assets);
  testBankruptcy(assets);
  testRenderSizes(assets);
  testAllCards();
  testAppHost();
  testCardsModule();
  testEmbeddedCards();
  testSecureStore();

  std::printf("\n%d ellenőrzés, %d hiba\n", gChecks, gFailures);
  return gFailures == 0 ? 0 : 1;
}
