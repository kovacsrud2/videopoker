// A játék grafikus felülete és állapotgépe (X11-től független).
#ifndef VIDEOPOKER_UI_H
#define VIDEOPOKER_UI_H

#include <array>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "canvas.h"
#include "game.h"

namespace vp {

enum class Phase {
  NameEntry,   // név bekérése
  Betting,     // tét választás / osztás
  Holding,     // első osztás után: lapok tartása
  Showdown,    // második osztás után: kiértékelés, duplázás / felírás
  DoubleWon,   // sikeres duplázás
  DoubleLost,  // elhibázott duplázás
  Bankrupt     // elfogyott a pénz
};

// Kártyaképek a cards/ mappából
struct CardsModule;
struct EmbeddedCards;

struct Assets {
  Image faces[4][15];  // [suit][rank]
  Image back;
  bool loaded = false;
  bool fromDll = false;          // a képek a videopoker_cards.dll-ből jöttek
  std::string source;            // a betöltés helye (DLL vagy mappa)
  std::string error;             // hibaüzenet, ha a képek nem tölthetők be
  void load(const std::string& dir);
  // Betöltés a végrehajtható fájlba ágyazott csomagból (elsődleges út).
  bool loadFromEmbedded(const EmbeddedCards& cards);
  // Betöltés a kártyaképeket tartalmazó DLL-ből (tartalék út).
  bool loadFromModule(CardsModule& module);
  const Image* face(const Card& c) const;
};

// Gomb azonosítók
enum class Btn {
  None,
  Card0, Card1, Card2, Card3, Card4,
  Hold0, Hold1, Hold2, Hold3, Hold4,
  Minus, Plus,
  Preset100, Preset500, Preset1000, PresetMax,
  BetValue,
  Deal,
  Red, Black, Collect,
  NewName,
  Quit
};

struct ButtonRect {
  Btn id = Btn::None;
  Rect r;
  bool enabled = true;
  bool visible = true;
};

class App {
 public:
  App();

  void init(Assets* assets, const std::string& savePath);

  // --- félbeszakított játék folytatása ---
  // Az aktuális játékállapot mentése a mentési mappába (<savePath>.session).
  void saveSession();
  // Betöltés indításkor: ha van érvényes félbeszakított játék, visszaállítja
  // (a játékos ugyanott folytatja, ahol abbahagyta). true, ha volt mit betölteni.
  bool loadSession();
  // A félbeszakított játék törlése (pl. csőd vagy új játékos esetén).
  void clearSession();
  std::string sessionPath() const;
  // Igaz, ha a félbeszakított játék fájlját nem lehetett megnyitni (módosított).
  bool sessionTampered() const { return sessionTampered_; }
  // Igaz, ha az egyenlegek fájlját nem lehetett megnyitni (módosított).
  bool storeTampered() const { return storeTampered_; }
  void resize(int w, int h);
  void render(Canvas& c);

  void onMouseMove(int x, int y);
  void onMouseDown(int x, int y);
  void onMouseUp(int x, int y);
  // keysym: X11 KeySym, text: UTF-8 szöveg (0+ byte)
  void onKey(unsigned long keysym, const std::string& text, bool ctrl);
  void tick(double dt);  // animációhoz (villogás)

  bool quitRequested() const { return quit_; }
  bool assetsMissing() const { return assetsMissing_; }
  const std::string& assetError() const { return assetError_; }

  // ---- demó / teszt segédek ----
  void demoStart(const std::string& name);
  void demoSetBalance(long long b) { balance_ = b; if (bet_ > b) bet_ = b; }
  void demoSetBet(long long b) { bet_ = b; }
  void demoSetPhase(Phase p) { phase_ = p; }
  // Eldobja a lapokat, és a megadott kézzel lép játékba (teszt/demó).
  void demoSetHand(const std::array<Card, 5>& h, long long bet);
  // Duplázás állapot beállítása (látszó lap, nyeremény)
  void demoSetDouble(const Card& c, long long win, bool won);
  void demoSetHolds(const std::array<bool, 5>& holds) { hold_ = holds; }

  // ---- teszt segédek (gombok tényleges kattintásához) ----
  struct DebugRects {
    Rect card[5];
    Rect hold[5];
    Rect minus, plus, betValue, preset[4], deal;
    Rect red, black, collect, newName, nameField, nameStart;
  };
  DebugRects debugRects() const;
  void debugClick(const Rect& r) {
    onMouseDown(r.cx(), r.cy());
    onMouseUp(r.cx(), r.cy());
  }
  long long debugBalance() const { return balance_; }
  long long debugBet() const { return bet_; }
  long long debugWin() const { return winAmount_; }
  Phase debugPhase() const { return phase_; }
  const std::array<bool, 5>& debugHolds() const { return hold_; }
  const std::array<Card, 5>& debugHand() const { return hand_; }
  const std::string& debugName() const { return playerName_; }
  const std::string& debugError() const { return errorText_; }
  const HandResult& debugResult() const { return result_; }

 private:
  // játékállapot
  Phase phase_ = Phase::NameEntry;
  PlayerStore store_;
  std::string savePath_;
  std::string playerName_;
  long long balance_ = 0;
  long long bet_ = 500;
  static constexpr long long kMinBet = 100;
  bool collecting_ = false;

  std::array<Card, 5> hand_{};
  std::array<bool, 5> hold_{};
  Deck deck_;
  Deck doubleDeck_;   // a duplázáshoz külön, minden tippnél újrakevert pakli
  std::mt19937 rng_;

  HandResult result_;
  long long winAmount_ = 0;
  bool betDeducted_ = false;

  Card doubleCard_{};
  bool doubleRevealed_ = false;
  bool doubled_ = false;

  std::string inputText_;
  std::string errorText_;
  std::string banner_;
  bool editingBet_ = false;
  std::string betEdit_;

  bool sessionTampered_ = false;
  bool storeTampered_ = false;   // az egyenlegek fájlját módosították
  // A program indításának ideje: a régi szöveges mentés csak ekkor már létező
  // fájlként vehető át (később létrehozott hamis fájl nem).
  long long startedAt_ = 0;
  bool quit_ = false;
  bool assetsMissing_ = false;
  std::string assetError_;

  double timeSec_ = 0.0;
  double flashPulse_ = 0.0;

  int width_ = 1280, height_ = 820;
  int mouseX_ = -1, mouseY_ = -1;
  Btn pressed_ = Btn::None;
  Btn hover_ = Btn::None;

  Assets* assets_ = nullptr;
  Canvas background_;        // gyorsítótárazott statikus háttér
  bool backgroundValid_ = false;
  Canvas scratch_;
  Image cardScaled_[4][15];
  Image backScaled_;
  int cardScaledW_ = 0, cardScaledH_ = 0;
  int backScaledW_ = 0, backScaledH_ = 0;
  int cardBackW_ = 0, cardBackH_ = 0;
  int lastSidebarHighlight_ = -1;
  Image cardBackScaled_;
  Image doubleScaled_;
  bool doubleScaledValid_ = false;
  int doubleScaledSuit_ = -1, doubleScaledRank_ = -1, doubleScaledW_ = 0;

  // elrendezés (device koordináták)
  struct L {
    double s = 1.0;
    int ox = 0, oy = 0;
    Rect card[5];
    Rect hold[5];
    Rect banner;
    Rect felt;
    Rect doublePanel;
    Rect doubleCard;
    Rect redBtn, blackBtn, collectBtn;
    Rect redLabel, blackLabel;
    Rect bottomBar;
    Rect minus, plus, betValue, preset[4];
    Rect dealBtn;
    Rect sidebar;
    Rect headerTitle;
    Rect balanceChip;
    Rect namePanel;
    Rect nameField;
    Rect newNameBtn;
  } L_;

  std::vector<ButtonRect> buttons_;

  void computeLayout();
  void layoutButtons();   // gombok (találathoz) - nem függ a rendereléstől
  // A lenti OSZT/CSERE/ÚJ OSZTÁS gomb felirata és aktív állapota.
  const char* dealLabel() const;
  bool dealEnabled() const;
  void rebuildScaledCards();
  Rect rectAt(int x0, int y0, int w, int h) const;
  int px(int design) const;
  const BitmapFont& font(int designPx) const;

  void startRound();
  void redeal();
  void evaluateShowdown();
  void didDouble(bool won);
  void collectWinnings();
  void nextRoundAfterLoss();
  void goBetting(const std::string& msg);
  void saveBalance();
  void checkBankrupt();
  void submitName();
  void confirmBetTyping();
  void changeBet(long long delta);
  void setPresetBet(long long value);
  void toggleHold(int index);
  void primaryAction();

  void drawBackground(Canvas& c);
  void buildBackground();   // statikus háttér előre kirajzolva (gyorsítás)
  void drawHeader(Canvas& c);
  void drawCards(Canvas& c);
  void drawHoldButtons(Canvas& c);
  void drawBanner(Canvas& c);
  void drawDoublePanel(Canvas& c);
  void drawBottomBar(Canvas& c);
  void drawSidebar(Canvas& c);
  void drawButton(Canvas& c, const Rect& r, const std::string& label, Color base,
                  bool enabled, bool glow, bool small);
  void drawNameOverlay(Canvas& c);
  void drawBankruptOverlay(Canvas& c);
  void drawSuitPip(Canvas& c, int cx, int cy, int size, int suit, Color col);
  Rect newNameRect() const;
  bool doubled_OrLost() const;
};

}  // namespace vp

#endif  // VIDEOPOKER_UI_H
