#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

#include "cards_loader.h"
#include "secure_store.h"
#include "platform.h"

namespace vp {

namespace {

// ---- dizájn koordinátarendszer ----
constexpr double kDesignW = 1280.0;
constexpr double kDesignH = 820.0;

// ---- színek ----
const Color kBgTop = rgb(18, 26, 56);
const Color kBgBottom = rgb(9, 12, 30);
const Color kFelt = rgb(15, 92, 74);
const Color kFeltLight = rgb(24, 124, 99);
const Color kFeltDark = rgb(9, 62, 50);
const Color kGold = rgb(247, 199, 84);
const Color kGoldDark = rgb(198, 146, 38);
const Color kRed = rgb(226, 62, 70);
const Color kRedDark = rgb(160, 32, 42);
const Color kBlackBtn = rgb(38, 42, 58);
const Color kBlackBtnDark = rgb(16, 18, 28);
const Color kGreen = rgb(46, 186, 116);
const Color kGreenDark = rgb(24, 128, 76);
const Color kBlue = rgb(62, 132, 244);
const Color kBlueDark = rgb(30, 80, 176);
const Color kWhite = rgb(255, 255, 255);
const Color kInk = rgb(20, 24, 36);
const Color kMuted = rgb(168, 182, 214);
const Color kPanel = rgb(26, 34, 66);
const Color kPanelLight = rgb(38, 49, 90);
const Color kHoldOff = rgb(30, 40, 72);

long long parseLong(const std::string& s, bool& ok) {
  ok = false;
  if (s.empty()) return 0;
  long long v = 0;
  for (char ch : s) {
    if (ch < '0' || ch > '9') return 0;
    v = v * 10 + (ch - '0');
    if (v > 100000000LL) return 0;
  }
  ok = true;
  return v;
}

}  // namespace

// ---------------------------------------------------------------------------
// Assets
// ---------------------------------------------------------------------------

bool Assets::loadFromEmbedded(const EmbeddedCards& cards) {
  loaded = true;
  fromDll = false;
  source = "beépített erőforrás";   // az exe-be ágyazott képek

  auto loadByName = [&](const std::string& name, Image& dst) -> bool {
    const unsigned char* data = nullptr;
    unsigned int size = 0;
    if (!cards.find(name, data, size) || !data || size == 0) {
      loaded = false;
      error = "A programba ágyazott kártyaképek közül hiányzik: " + name;
      return false;
    }
    std::vector<unsigned char> bytes(data, data + size);
    if (!dst.decodePng(bytes)) {
      loaded = false;
      error = "Hibás beágyazott kép: " + name;
      return false;
    }
    return true;
  };

  for (int suit = 0; suit < 4; ++suit) {
    for (int rank = 2; rank <= 14; ++rank) {
      Card c{rank, suit};
      if (!loadByName(cardFileName(c), faces[suit][rank])) return false;
    }
  }
  if (!loadByName("card_back_red.png", back)) {
    if (!loadByName("card_back_blue.png", back) &&
        !loadByName("card_back_black.png", back))
      return false;
  }
  loaded = true;
  error.clear();
  return true;
}

bool Assets::loadFromModule(CardsModule& module) {
  loaded = true;
  fromDll = false;
  source = module.path();

  // segéd: egy kép betöltése név alapján a DLL-ből
  auto loadByName = [&](const std::string& name, Image& dst) -> bool {
    int idx = module.find(name);
    if (idx < 0) {
      loaded = false;
      error = "A kártyaképek DLL-jéből hiányzik: " + name;
      return false;
    }
    std::string entryName;
    const unsigned char* data = nullptr;
    unsigned int size = 0;
    if (!module.entry(idx, entryName, data, size) || !data || size == 0) {
      loaded = false;
      error = "Nem olvasható a DLL-ből: " + name;
      return false;
    }
    std::vector<unsigned char> bytes(data, data + size);
    if (!dst.decodePng(bytes)) {
      loaded = false;
      error = "Hibás kép a DLL-ben: " + name;
      return false;
    }
    return true;
  };

  for (int suit = 0; suit < 4; ++suit) {
    for (int rank = 2; rank <= 14; ++rank) {
      Card c{rank, suit};
      if (!loadByName(cardFileName(c), faces[suit][rank])) return false;
    }
  }
  if (!loadByName("card_back_red.png", back)) {
    if (!loadByName("card_back_blue.png", back) &&
        !loadByName("card_back_black.png", back))
      return false;
  }
  fromDll = true;
  loaded = true;
  error.clear();
  return true;
}

void Assets::load(const std::string& dir) {
  loaded = true;
  for (int suit = 0; suit < 4; ++suit) {
    for (int rank = 2; rank <= 14; ++rank) {
      Card c{rank, suit};
      std::string path = dir + "/" + cardFileName(c);
      if (!faces[suit][rank].loadPng(path)) {
        loaded = false;
        error = "Nem tölthető be: " + path;
        return;
      }
    }
  }
  // színes hátlap alapból; ha nincs, bármelyik jó
  if (!back.loadPng(dir + "/card_back_red.png")) {
    if (!back.loadPng(dir + "/card_back_blue.png") &&
        !back.loadPng(dir + "/card_back_black.png")) {
      loaded = false;
      return;
    }
  }
}

const Image* Assets::face(const Card& c) const {
  if (c.rank < 2 || c.rank > 14 || c.suit < 0 || c.suit > 3) return nullptr;
  return &faces[c.suit][c.rank];
}

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------

App::App() {
  std::random_device rd;
  rng_.seed(rd());
  deck_.shuffle(rng_);
}

void App::init(Assets* assets, const std::string& savePath) {
  assets_ = assets;
  savePath_ = savePath;
  startedAt_ = fileModifiedTime(exePath());   // a program fájljának ideje
  store_.load(savePath_, startedAt_);
  storeTampered_ = (store_.status() == PlayerStore::LoadStatus::Tampered);
  if (store_.legacyFormat()) {
    // régi szöveges mentés: átvettük, és azonnal titkosítottan visszaírjuk
    store_.save(savePath_);
  }
  phase_ = Phase::NameEntry;
  inputText_.clear();
  if (storeTampered_) {
    // A mentésfájlt kézzel módosították: nem használjuk fel, és figyelmeztetünk.
    banner_ = "A mentett egyenlegek fájlját módosították - az adatok nem "
              "használhatók. Az egyenlegek nulláról indulnak.";
  }
  if (assets_ && !assets_->loaded) {
    assetsMissing_ = true;
    assetError_ = assets_->error;
  }
  computeLayout();
  rebuildScaledCards();
}

int App::px(int design) const {
  return static_cast<int>(std::lround(design * L_.s));
}

const BitmapFont& App::font(int designPx) const {
  double actual = designPx * L_.s;
  if (actual < 18) return kFont16;
  if (actual < 22) return kFont20;
  if (actual < 26) return kFont24;
  if (actual < 32) return kFont28;
  if (actual < 42) return kFont36;
  return kFont48;
}

Rect App::rectAt(int x0, int y0, int w, int h) const {
  return Rect{L_.ox + px(x0), L_.oy + px(y0), px(w), px(h)};
}

void App::computeLayout() {
  L_.s = std::min(width_ / kDesignW, height_ / kDesignH);
  if (L_.s <= 0) L_.s = 0.0001;
  L_.ox = static_cast<int>((width_ - kDesignW * L_.s) / 2);
  L_.oy = static_cast<int>((height_ - kDesignH * L_.s) / 2);

  // Bal oldali játéktér: 36..968, jobb oldali sáv: 966..1258
  const int kCardW = 156, kCardH = 226, kCardGap = 15;
  const int kCardsTotal = 5 * kCardW + 4 * kCardGap;  // 840
  const int kCardsX = 36 + (932 - kCardsTotal) / 2;   // 82
  const int kCardsY = 112;

  for (int i = 0; i < 5; ++i) {
    const int y = kCardsY + i * (kCardW + kCardGap);
    (void)y;
    L_.card[i] = rectAt(kCardsX + i * (kCardW + kCardGap), kCardsY, kCardW, kCardH);
    L_.hold[i] = rectAt(kCardsX + i * (kCardW + kCardGap), kCardsY + kCardH + 14,
                        kCardW, 42);
  }

  L_.felt = rectAt(16, 78, 1248, 716);
  L_.banner = rectAt(kCardsX, kCardsY + kCardH + 66, kCardsTotal, 42);

  // duplázó sáv
  const int dY = kCardsY + kCardH + 116;  // 454
  L_.doublePanel = rectAt(kCardsX, dY, kCardsTotal, 178);
  L_.doubleCard = rectAt(kCardsX + 14, dY + 12, 96, 139);
  L_.redBtn = rectAt(kCardsX + 126, dY + 60, 166, 50);
  L_.blackBtn = rectAt(kCardsX + 126 + 178, dY + 60, 166, 50);
  L_.collectBtn = rectAt(kCardsX + 126, dY + 120, 344, 46);
  L_.redLabel = rectAt(kCardsX + 124, dY + 50, 170, 22);
  L_.blackLabel = rectAt(kCardsX + 124 + 172, dY + 50, 170, 22);

  // alsó tét-sáv
  L_.bottomBar = rectAt(28, 648, 932, 132);
  const int rowY = 708;
  L_.minus = rectAt(kCardsX, rowY, 50, 54);
  L_.betValue = rectAt(kCardsX + 58, rowY, 168, 54);
  L_.plus = rectAt(kCardsX + 234, rowY, 50, 54);
  L_.preset[0] = rectAt(kCardsX + 300, rowY, 84, 54);
  L_.preset[1] = rectAt(kCardsX + 392, rowY, 84, 54);
  L_.preset[2] = rectAt(kCardsX + 484, rowY, 92, 54);
  L_.preset[3] = rectAt(kCardsX + 584, rowY, 88, 54);
  L_.dealBtn = rectAt(kCardsX + 690, rowY, 150, 54);

  L_.sidebar = rectAt(966, 104, 292, 668);
  L_.headerTitle = Rect{L_.ox + px(36), L_.oy + px(16), px(560), px(60)};
  L_.balanceChip = rectAt(1022, 22, 236, 54);
  L_.namePanel = rectAt(350, 170, 580, 470);
  L_.nameField = rectAt(398, 372, 484, 64);
  L_.newNameBtn = rectAt(440, 700, 400, 0);
}

void App::resize(int w, int h) {
  width_ = std::max(480, w);
  height_ = std::max(360, h);
  backgroundValid_ = false;
  computeLayout();
  rebuildScaledCards();
}

void App::rebuildScaledCards() {
  if (!assets_ || !assets_->loaded) return;
  int cw = L_.card[0].w;
  int ch = L_.card[0].h;
  if (cw == cardScaledW_ && ch == cardScaledH_) return;
  cardScaledW_ = cw;
  cardScaledH_ = ch;
  for (int suit = 0; suit < 4; ++suit)
    for (int rank = 2; rank <= 14; ++rank)
      Image::resize(assets_->faces[suit][rank], cardScaled_[suit][rank], cw, ch);
  backScaledW_ = L_.doubleCard.w;
  backScaledH_ = L_.doubleCard.h;
  Image::resize(assets_->back, backScaled_, backScaledW_, backScaledH_);
  cardBackW_ = cw;
  cardBackH_ = ch;
  Image::resize(assets_->back, cardBackScaled_, cw, ch);
}

// ---------------------------------------------------------------------------
// Állapotkezelés
// ---------------------------------------------------------------------------

void App::saveBalance() {
  if (playerName_.empty()) return;
  store_.setBalance(playerName_, balance_);
  store_.save(savePath_);
}

void App::demoStart(const std::string& name) { playerName_ = name; }

void App::demoSetHand(const std::array<Card, 5>& h, long long bet) {
  hand_ = h;
  bet_ = bet;
  hold_.fill(false);
  doubleRevealed_ = false;
  doubled_ = false;
  evaluateShowdown();
}

App::DebugRects App::debugRects() const {
  DebugRects d{};
  for (int i = 0; i < 5; ++i) {
    d.card[i] = L_.card[i];
    d.hold[i] = L_.hold[i];
  }
  d.minus = L_.minus;
  d.plus = L_.plus;
  d.betValue = L_.betValue;
  for (int i = 0; i < 4; ++i) d.preset[i] = L_.preset[i];
  d.deal = L_.dealBtn;
  d.red = L_.redBtn;
  d.black = L_.blackBtn;
  d.collect = L_.collectBtn;
  d.newName = newNameRect();
  d.nameField = L_.nameField;
  d.nameStart = Rect{L_.nameField.x + px(112), L_.nameField.y + px(88),
                     L_.nameField.w - px(224), px(54)};
  return d;
}

void App::demoSetDouble(const Card& c, long long win, bool won) {
  doubleCard_ = c;
  doubleRevealed_ = true;
  winAmount_ = win;
  doubled_ = won;
  // Sikeres duplázás után a lánc folytatódik (Showdown), csak vesztésnél zárul.
  phase_ = won ? Phase::Showdown : Phase::DoubleLost;
  banner_ = won ? "Eltaláltad! A nyeremény duplázódott: " + formatFt(win) +
                      " - duplázz tovább, vagy írd fel!"
                : "Nem talált. A duplázás véget ért, a nyeremény elveszett.";
}

void App::submitName() {
  std::string name;
  if (!sanitizeName(inputText_, name)) {
    errorText_ = "Adj meg egy nevet (1-24 karakter)!";
    return;
  }
  if (store_.exists(name)) {
    long long bal = store_.balance(name);
    if (bal <= 0) {
      errorText_ = "Ezzel a névvel már nem lehet játszani: " + name +
                   " elvesztette minden pénzét.";
      return;
    }
    playerName_ = name;
    balance_ = bal;
    errorText_.clear();
    goBetting("Üdv újra, " + name + "! Sok szerencsét!");
    return;
  }
  playerName_ = name;
  balance_ = PlayerStore::kStartingBalance;
  store_.setBalance(name, balance_);
  store_.save(savePath_);
  errorText_.clear();
  goBetting("Üdv, " + name + "! 5000 Ft-tal indulsz. Válassz tétet!");
}

void App::goBetting(const std::string& msg) {
  phase_ = Phase::Betting;
  betDeducted_ = false;
  winAmount_ = 0;
  result_ = HandResult();
  doubleRevealed_ = false;
  doubled_ = false;
  hold_.fill(false);
  inputText_.clear();
  banner_ = msg;
  if (balance_ <= 0) {
    // elfogyott a pénz: a játéknak vége, a név többé nem játszhat
    bet_ = 0;
    checkBankrupt();
    return;
  }
  if (balance_ < kMinBet) {
    // már csak a maradékra tud játszani (all-in)
    bet_ = balance_;
  } else if (bet_ < kMinBet) {
    bet_ = kMinBet;
  } else if (bet_ > balance_) {
    bet_ = (balance_ / 100) * 100;
    if (bet_ < kMinBet) bet_ = balance_;
  }
  saveSession();   // a tét és az új kör is folytatható állapot
}

void App::checkBankrupt() {
  if (balance_ <= 0) {
    balance_ = 0;
    phase_ = Phase::Bankrupt;
    saveBalance();
    clearSession();
  }
}

void App::changeBet(long long delta) {
  if (phase_ != Phase::Betting) return;
  if (balance_ < kMinBet) {
    bet_ = 0;
    banner_ = "Nincs elég pénzed az osztáshoz.";
    return;
  }
  long long step = 100;
  if (bet_ < step) bet_ = step;
  long long next = bet_ + delta;
  if (next < step) next = step;
  if (next > balance_) next = balance_;
  // kerekítés 100-ra (lefelé), de ne menjen a minimum alá
  next = (next / step) * step;
  if (next < step) next = std::min(balance_, step);
  bet_ = next;
  banner_ = "Tét: " + formatFt(bet_);
  saveSession();
}

void App::setPresetBet(long long value) {
  if (phase_ != Phase::Betting) return;
  if (balance_ < kMinBet) {
    bet_ = 0;
    banner_ = "Nincs elég pénzed az osztáshoz.";
    return;
  }
  if (value < 0) value = balance_;
  if (value > balance_) value = balance_;
  if (value < kMinBet) value = balance_;
  bet_ = value;
  banner_ = "Tét: " + formatFt(bet_);
  saveSession();
}

void App::confirmBetTyping() {
  if (!editingBet_) return;
  bool ok = false;
  long long v = parseLong(betEdit_, ok);
  editingBet_ = false;
  betEdit_.clear();
  if (!ok || v <= 0) {
    banner_ = "Érvénytelen összeg - a tét nem változott.";
    return;
  }
  if (v > balance_) {
    bet_ = balance_;
    banner_ = "A tét nem lehet nagyobb az egyenlegnél! Tét: " + formatFt(bet_);
    saveSession();
    return;
  }
  bet_ = v;
  banner_ = "Tét: " + formatFt(bet_);
  saveSession();
}

void App::startRound() {
  if (phase_ != Phase::Betting) return;
  if (bet_ <= 0 || bet_ > balance_) {
    banner_ = "Előbb adj meg érvényes tétet!";
    return;
  }
  if (balance_ <= 0) {
    checkBankrupt();
    return;
  }
  confirmBetTyping();
  balance_ -= bet_;
  saveBalance();
  betDeducted_ = true;
  winAmount_ = 0;
  result_ = HandResult();
  doubleRevealed_ = false;
  doubled_ = false;
  hold_.fill(false);
  deck_.shuffle(rng_);
  for (int i = 0; i < 5; ++i) hand_[static_cast<size_t>(i)] = deck_.draw();
  phase_ = Phase::Holding;
  banner_ = "Tartsd meg a lapokat, majd nyomd meg az OSZT gombot!";
  saveSession();
}

void App::redeal() {
  if (phase_ != Phase::Holding) return;
  for (int i = 0; i < 5; ++i)
    if (!hold_[static_cast<size_t>(i)])
      hand_[static_cast<size_t>(i)] = deck_.draw();
  evaluateShowdown();
}

void App::evaluateShowdown() {
  result_ = evaluateHand(hand_);
  winAmount_ = static_cast<long long>(result_.multiplier) * bet_;
  phase_ = Phase::Showdown;
  doubleRevealed_ = false;
  doubled_ = false;
  if (result_.kind == HandKind::Nothing) {
    banner_ = "Nincs nyerő kombináció. Vesztettél " + formatFt(bet_) + "!";
  } else {
    banner_ = result_.nameHu + " - nyeremény: " + formatFt(winAmount_) +
              "  (duplázhatsz vagy felírhatod)";
  }
  saveSession();
}

void App::toggleHold(int index) {
  if (phase_ != Phase::Holding) return;
  if (index < 0 || index > 4) return;
  hold_[static_cast<size_t>(index)] = !hold_[static_cast<size_t>(index)];
  saveSession();   // a tartás is része a folytatható állapotnak
}

void App::nextRoundAfterLoss() {
  if (phase_ != Phase::DoubleLost) return;
  winAmount_ = 0;
  doubled_ = false;
  doubleRevealed_ = false;
  goBetting("Válassz új tétet, és ossz újra!");
}

void App::collectWinnings() {
  if (phase_ == Phase::DoubleLost) {
    nextRoundAfterLoss();
    return;
  }
  if (phase_ != Phase::Showdown && phase_ != Phase::DoubleWon) return;
  if (winAmount_ <= 0) return;
  if (collecting_) return;
  collecting_ = true;
  balance_ += winAmount_;
  saveBalance();
  std::string msg = "Felírva: " + formatFt(winAmount_) + ". Egyenleg: " +
                    formatFt(balance_);
  winAmount_ = 0;
  doubled_ = false;
  collecting_ = false;
  goBetting(msg);
}

void App::didDouble(bool won) {
  if (phase_ != Phase::Showdown && phase_ != Phase::DoubleWon) return;
  if (winAmount_ <= 0) return;
  doubleRevealed_ = true;
  if (won) {
    winAmount_ *= 2;
    doubled_ = true;
    // Sikeres duplázás után a duplázás folytatható (Showdown marad), amíg a
    // játékos el nem veszti, vagy fel nem írja a nyereményt.
    phase_ = Phase::Showdown;
    banner_ = "Eltaláltad! A nyeremény duplázódott: " + formatFt(winAmount_) +
              " - duplázz tovább, vagy írd fel!";
  } else {
    winAmount_ = 0;
    phase_ = Phase::DoubleLost;
    banner_ = "Nem talált. A duplázás véget ért, a nyeremény elveszett.";
  }
  saveSession();
}

void App::primaryAction() {
  switch (phase_) {
    case Phase::NameEntry:
      submitName();
      break;
    case Phase::Betting:
      confirmBetTyping();
      startRound();
      break;
    case Phase::Holding:
      redeal();
      break;
    case Phase::Showdown:
      if (winAmount_ > 0) {
        // a nyeremény nem veszhet el: felírjuk, majd új kör
        collectWinnings();
      } else {
        goBetting("Nincs nyeremény. Válassz új tétet és ossz!");
      }
      break;
    case Phase::DoubleWon:
      banner_ = "Duplázz tovább (Piros/Fekete), vagy nyomd meg a FELÍR gombot!";
      break;
    case Phase::DoubleLost:
      goBetting("Válassz új tétet, és ossz újra!");
      break;
    case Phase::Bankrupt:
      break;
  }
}

// ---------------------------------------------------------------------------
// Félbeszakított játék mentése / folytatása
// ---------------------------------------------------------------------------

namespace {

std::string sessionEscape(const std::string& in) {
  std::string out;
  for (char c : in) {
    if (c == '\\' || c == '\t' || c == '\n' || c == '\r') out.push_back(' ');
    else out.push_back(c);
  }
  return out;
}

std::string sessionUnescape(const std::string& in) { return in; }

std::vector<std::string> splitTabs(const std::string& line) {
  std::vector<std::string> parts;
  std::string cur;
  for (char c : line) {
    if (c == '\t') {
      parts.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  parts.push_back(cur);
  return parts;
}

long long toLL(const std::string& s, long long def = 0) {
  if (s.empty()) return def;
  bool neg = s[0] == '-';
  long long v = 0;
  for (size_t i = neg ? 1 : 0; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return def;
    v = v * 10 + (s[i] - '0');
    if (v > 1000000000000LL) return def;
  }
  return neg ? -v : v;
}

}  // namespace

std::string App::sessionPath() const {
  if (savePath_ == "videopoker_scores.txt") return "videopoker_session.txt";
  size_t dot = savePath_.find_last_of('.');
  if (dot == std::string::npos) return savePath_ + ".session";
  return savePath_.substr(0, dot) + ".session";
}

void App::saveSession() {
  // Csak játék közben van értelme menteni. Névbekérésnél / csődnél nincs mit.
  if (playerName_.empty()) {
    clearSession();
    return;
  }
  if (phase_ == Phase::NameEntry || phase_ == Phase::Bankrupt) {
    clearSession();
    return;
  }

  std::vector<int> deckState, doubleState;
  deck_.exportState(deckState);
  doubleDeck_.exportState(doubleState);

  std::string content = "videopoker-session 1\n";
  content += "name\t" + sessionEscape(playerName_) + "\n";
  content += "phase\t" + std::to_string(static_cast<int>(phase_)) + "\n";
  content += "balance\t" + std::to_string(balance_) + "\n";
  content += "bet\t" + std::to_string(bet_) + "\n";
  content += "win\t" + std::to_string(winAmount_) + "\n";
  content += "doubled\t" + std::to_string(doubled_ ? 1 : 0) + "\n";
  content += "revealed\t" + std::to_string(doubleRevealed_ ? 1 : 0) + "\n";
  content += "doublecard\t" + std::to_string(doubleCard_.rank) + "\t" +
             std::to_string(doubleCard_.suit) + "\n";
  content += "banner\t" + sessionEscape(banner_) + "\n";

  std::string handLine = "hand";
  std::string holdLine = "hold";
  for (int i = 0; i < 5; ++i) {
    handLine += "\t" + std::to_string(hand_[static_cast<size_t>(i)].rank) +
                "\t" + std::to_string(hand_[static_cast<size_t>(i)].suit);
    holdLine += "\t" + std::to_string(hold_[static_cast<size_t>(i)] ? 1 : 0);
  }
  content += handLine + "\n";
  content += holdLine + "\n";

  std::string deckLine = "deck";
  for (int v : deckState) deckLine += "\t" + std::to_string(v);
  content += deckLine + "\n";

  std::string dblLine = "deck2";
  for (int v : doubleState) dblLine += "\t" + std::to_string(v);
  content += dblLine + "\n";

  // A félbeszakított játék is titkosítva, pecséttel kerül a lemezre.
  const std::string sealed = secureSeal(content);
  FILE* f = openUtf8(sessionPath(), "wb");
  if (!f) return;
  std::fwrite(sealed.data(), 1, sealed.size(), f);
  std::fclose(f);
}

void App::clearSession() {
  std::remove(sessionPath().c_str());
}

bool App::loadSession() {
  FILE* f = openUtf8(sessionPath(), "rb");
  if (!f) return false;
  std::string sealed;
  char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) sealed.append(buf, n);
  std::fclose(f);

  // A mentés titkosított; ha nem nyitható meg (kézi módosítás/sérülés),
  // nem folytatjuk - különben bárki nyereményt írhatna bele.
  std::string content;
  if (!secureOpen(sealed, content)) {
    sessionTampered_ = true;
    return false;
  }
  if (content.rfind("videopoker-session 1", 0) != 0) return false;

  App candidate;
  candidate.assets_ = assets_;
  candidate.savePath_ = savePath_;
  candidate.store_ = store_;
  candidate.rng_ = rng_;

  bool haveDeck = false, haveDeck2 = false, haveHand = false;
  std::istringstream in(content);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> p = splitTabs(line);
    if (p.empty()) continue;
    const std::string& key = p[0];
    if (key == "name" && p.size() >= 2) {
      candidate.playerName_ = sessionUnescape(p[1]);
    } else if (key == "phase" && p.size() >= 2) {
      int ph = static_cast<int>(toLL(p[1], -1));
      if (ph < 0 || ph > static_cast<int>(Phase::Bankrupt)) return false;
      candidate.phase_ = static_cast<Phase>(ph);
    } else if (key == "balance" && p.size() >= 2) {
      candidate.balance_ = toLL(p[1], -1);
      if (candidate.balance_ < 0) return false;
    } else if (key == "bet" && p.size() >= 2) {
      candidate.bet_ = toLL(p[1], -1);
      if (candidate.bet_ < 0) return false;
    } else if (key == "win" && p.size() >= 2) {
      candidate.winAmount_ = toLL(p[1], -1);
      if (candidate.winAmount_ < 0) return false;
    } else if (key == "doubled" && p.size() >= 2) {
      candidate.doubled_ = toLL(p[1], 0) != 0;
    } else if (key == "revealed" && p.size() >= 2) {
      candidate.doubleRevealed_ = toLL(p[1], 0) != 0;
    } else if (key == "doublecard" && p.size() >= 3) {
      candidate.doubleCard_.rank = static_cast<int>(toLL(p[1], 2));
      candidate.doubleCard_.suit = static_cast<int>(toLL(p[2], 0));
      if (candidate.doubleCard_.rank < 2 || candidate.doubleCard_.rank > 14 ||
          candidate.doubleCard_.suit < 0 || candidate.doubleCard_.suit > 3)
        return false;
    } else if (key == "banner" && p.size() >= 2) {
      candidate.banner_ = sessionUnescape(p[1]);
    } else if (key == "hand" && p.size() >= 11) {
      for (int i = 0; i < 5; ++i) {
        int rank = static_cast<int>(toLL(p[1 + i * 2], 0));
        int suit = static_cast<int>(toLL(p[2 + i * 2], -1));
        if (rank < 2 || rank > 14 || suit < 0 || suit > 3) return false;
        candidate.hand_[static_cast<size_t>(i)] = Card{rank, suit};
      }
      haveHand = true;
    } else if (key == "hold" && p.size() >= 6) {
      for (int i = 0; i < 5; ++i)
        candidate.hold_[static_cast<size_t>(i)] = toLL(p[1 + i], 0) != 0;
    } else if (key == "deck" && p.size() >= 3) {
      std::vector<int> state;
      for (size_t i = 1; i < p.size(); ++i) state.push_back(static_cast<int>(toLL(p[i], -1)));
      if (!candidate.deck_.importState(state)) return false;
      haveDeck = true;
    } else if (key == "deck2" && p.size() >= 3) {
      std::vector<int> state;
      for (size_t i = 1; i < p.size(); ++i) state.push_back(static_cast<int>(toLL(p[i], -1)));
      if (!candidate.doubleDeck_.importState(state)) return false;
      haveDeck2 = true;
    }
  }

  if (candidate.playerName_.empty() || !haveHand || !haveDeck) return false;
  if (candidate.phase_ == Phase::NameEntry || candidate.phase_ == Phase::Bankrupt)
    return false;
  if (!haveDeck2) candidate.doubleDeck_.reset();
  if (candidate.store_.balance(candidate.playerName_) < 0) {
    // a név már nincs a mentésben: ne töltsük vissza
    return false;
  }

  // új állapot átvétele (a grafikus puffer/elrendezés marad)
  phase_ = candidate.phase_;
  playerName_ = candidate.playerName_;
  balance_ = candidate.balance_;
  bet_ = candidate.bet_;
  winAmount_ = candidate.winAmount_;
  doubled_ = candidate.doubled_;
  doubleRevealed_ = candidate.doubleRevealed_;
  doubleCard_ = candidate.doubleCard_;
  hand_ = candidate.hand_;
  hold_ = candidate.hold_;
  deck_ = candidate.deck_;
  doubleDeck_ = candidate.doubleDeck_;
  banner_ = candidate.banner_;
  result_ = evaluateHand(hand_);
  if (banner_.empty()) {
    banner_ = "Folytatás: " + playerName_ + " - ott tartasz, ahol abbahagytad.";
  }
  if (bet_ > balance_ && balance_ > 0) bet_ = balance_;
  betDeducted_ = false;
  inputText_.clear();
  errorText_.clear();
  editingBet_ = false;
  betEdit_.clear();
  doubleScaledValid_ = false;
  return true;
}

// ---------------------------------------------------------------------------
// Egér / billentyű
// ---------------------------------------------------------------------------

void App::onMouseMove(int x, int y) {
  mouseX_ = x;
  mouseY_ = y;
  layoutButtons();
  hover_ = Btn::None;
  for (const ButtonRect& b : buttons_) {
    if (b.visible && b.r.contains(x, y)) {
      hover_ = b.id;
      break;
    }
  }
}

void App::onMouseDown(int x, int y) {
  onMouseMove(x, y);
  pressed_ = hover_;
  if (pressed_ != Btn::None) return;

  // szabad területre kattintás: név mező fókusz, tét szerkesztés
  if (phase_ == Phase::NameEntry) return;
}

void App::onMouseUp(int x, int y) {
  onMouseMove(x, y);
  Btn clicked = hover_;
  Btn pressed = pressed_;
  pressed_ = Btn::None;
  if (clicked == Btn::None || clicked != pressed) return;

  switch (clicked) {
    case Btn::Card0:
    case Btn::Card1:
    case Btn::Card2:
    case Btn::Card3:
    case Btn::Card4:
      toggleHold(static_cast<int>(clicked) - static_cast<int>(Btn::Card0));
      break;
    case Btn::Hold0:
    case Btn::Hold1:
    case Btn::Hold2:
    case Btn::Hold3:
    case Btn::Hold4:
      toggleHold(static_cast<int>(clicked) - static_cast<int>(Btn::Hold0));
      break;
    case Btn::Minus:
      editingBet_ = false;
      changeBet(-100);
      break;
    case Btn::Plus:
      editingBet_ = false;
      changeBet(100);
      break;
    case Btn::Preset100:
      editingBet_ = false;
      setPresetBet(100);
      break;
    case Btn::Preset500:
      editingBet_ = false;
      setPresetBet(500);
      break;
    case Btn::Preset1000:
      editingBet_ = false;
      setPresetBet(1000);
      break;
    case Btn::PresetMax:
      editingBet_ = false;
      setPresetBet(-1);
      break;
    case Btn::BetValue:
      if (phase_ == Phase::Betting) {
        editingBet_ = !editingBet_;
        betEdit_.clear();
      }
      break;
    case Btn::Deal:
      if (phase_ == Phase::NameEntry) {
        submitName();
      } else if (phase_ == Phase::Betting) {
        confirmBetTyping();
        startRound();
      } else if (phase_ == Phase::Holding) {
        redeal();
      } else if (phase_ == Phase::Showdown) {
        // új kör; a ki nem vett nyeremény ilyenkor is az egyenleghez kerül
        primaryAction();
      } else if (phase_ == Phase::DoubleLost) {
        primaryAction();
      }
      // DoubleWon: előbb a FELÍR gombot kell megnyomni, ezért itt nincs hatás
      break;
    case Btn::Red:
    case Btn::Black: {
      // A duplázás láncolható: minden tipphez külön, frissen kevert pakli.
      if (phase_ != Phase::Showdown) break;
      if (winAmount_ <= 0) break;
      doubleDeck_.shuffle(rng_);
      doubleCard_ = doubleDeck_.draw();
      bool red = doubleCard_.isRed();
      bool guessedRed = (clicked == Btn::Red);
      didDouble(red == guessedRed);
      break;
    }
    case Btn::Collect:
      collectWinnings();
      break;
    case Btn::NewName:
      // a ki nem vett nyeremény ilyenkor az egyenleghez kerül, hogy ne vesszen el
      if (winAmount_ > 0 && (phase_ == Phase::Showdown || phase_ == Phase::DoubleWon)) {
        balance_ += winAmount_;
        winAmount_ = 0;
      }
      saveBalance();
      clearSession();
      phase_ = Phase::NameEntry;
      playerName_.clear();
      inputText_.clear();
      errorText_.clear();
      banner_.clear();
      winAmount_ = 0;
      doubleRevealed_ = false;
      break;
    case Btn::Quit:
      quit_ = true;
      break;
    case Btn::None:
      break;
  }
}

void App::onKey(unsigned long keysym, const std::string& text, bool ctrl) {
  (void)ctrl;
  if (keysym == 0xff1b) {  // Escape
    if (phase_ == Phase::NameEntry) {
      inputText_.clear();
    } else if (editingBet_) {
      editingBet_ = false;
      betEdit_.clear();
    }
    return;
  }
  if (keysym == 0xff0d || keysym == 0xff8d) {  // Enter
    if (phase_ == Phase::NameEntry) {
      submitName();
    } else if (editingBet_) {
      confirmBetTyping();
    } else {
      primaryAction();
    }
    return;
  }
  if (keysym == 0xff08) {  // Backspace
    if (phase_ == Phase::NameEntry) {
      if (!inputText_.empty()) {
        // UTF-8: utolsó karakter törlése
        size_t i = inputText_.size();
        while (i > 0 && (static_cast<unsigned char>(inputText_[i - 1]) & 0xC0) == 0x80)
          --i;
        if (i > 0) --i;
        inputText_.erase(i);
      }
    } else if (editingBet_) {
      if (!betEdit_.empty()) betEdit_.pop_back();
    }
    return;
  }
  if (keysym == ' ') {
    if (phase_ == Phase::Holding) {
      // space: első nem megtartott lap kijelölése
      for (int i = 0; i < 5; ++i)
        if (!hold_[static_cast<size_t>(i)]) {
          toggleHold(i);
          break;
        }
      return;
    }
    if (phase_ == Phase::Betting || phase_ == Phase::Showdown ||
        phase_ == Phase::DoubleWon || phase_ == Phase::DoubleLost) {
      primaryAction();
      return;
    }
  }
  if (keysym == 'd' || keysym == 'D') {
    if (phase_ == Phase::Betting || phase_ == Phase::Holding) {
      primaryAction();
      return;
    }
  }
  if (phase_ == Phase::Holding && keysym >= '1' && keysym <= '5') {
    toggleHold(static_cast<int>(keysym - '1'));
    return;
  }

  if (text.empty()) return;
  // csak nyomtatható szöveg
  for (unsigned char ch : text) {
    if (ch < 0x20) return;
  }
  if (phase_ == Phase::NameEntry) {
    if (inputText_.size() + text.size() > 24) return;
    // ne engedjünk tabot/sortörést
    if (text.find('\t') != std::string::npos) return;
    inputText_ += text;
    errorText_.clear();
  } else if (editingBet_) {
    for (char ch : text) {
      if (ch >= '0' && ch <= '9') {
        if (betEdit_.size() < 9) betEdit_.push_back(ch);
      }
    }
  }
}

void App::tick(double dt) {
  timeSec_ += dt;
  flashPulse_ = 0.5 + 0.5 * std::sin(timeSec_ * 5.0);
}

// ---------------------------------------------------------------------------
// Rajzolás
// ---------------------------------------------------------------------------

void App::drawSuitPip(Canvas& c, int cx, int cy, int size, int suit, Color col) {
  const double s = size;
  // A maszkot nagy felbontással rajzoljuk, majd 1 bites alapon töltjük ki.
  const int R = static_cast<int>(std::ceil(s * 0.9)) + 2;
  auto inside = [&](double px_, double py_) -> bool {
    // px_, py_ -1..1 tartományban
    switch (suit) {
      case 2: {  // szív: két kör + alsó háromszög
        double dx1 = px_ + 0.34, dy1 = py_ + 0.30;
        double dx2 = px_ - 0.34, dy2 = py_ + 0.30;
        if (dx1 * dx1 + dy1 * dy1 <= 0.34 * 0.34) return true;
        if (dx2 * dx2 + dy2 * dy2 <= 0.34 * 0.34) return true;
        if (py_ > -0.32 && py_ < 0.92) {
          double w = 0.68 * (0.92 - py_) / 1.24;
          if (std::abs(px_) <= w) return true;
        }
        return false;
      }
      case 1: {  // káró
        return std::abs(px_) + std::abs(py_) <= 0.82;
      }
      case 0: {  // treff: három kör + szár
        double pts[3][2] = {{0.0, -0.40}, {-0.40, 0.18}, {0.40, 0.18}};
        for (auto& pt : pts) {
          double dx = px_ - pt[0], dy = py_ - pt[1];
          if (dx * dx + dy * dy <= 0.31 * 0.31) return true;
        }
        if (std::abs(px_) <= 0.10 && py_ >= 0.10 && py_ <= 0.70) return true;
        return false;
      }
      default: {  // pikk: fordított szív + szár
        double dx1 = px_ + 0.34, dy1 = py_ - 0.30;
        double dx2 = px_ - 0.34, dy2 = py_ - 0.30;
        if (dx1 * dx1 + dy1 * dy1 <= 0.34 * 0.34) return true;
        if (dx2 * dx2 + dy2 * dy2 <= 0.34 * 0.34) return true;
        if (py_ < 0.32 && py_ > -0.92) {
          double w = 0.68 * (py_ + 0.92) / 1.24;
          if (std::abs(px_) <= w) return true;
        }
        if (std::abs(px_) <= 0.10 && py_ >= -0.70 && py_ <= -0.10) return true;
        return false;
      }
    }
  };
  for (int y = -R; y <= R; ++y) {
    for (int x = -R; x <= R; ++x) {
      if (!inside(static_cast<double>(x) / s * 2.0, static_cast<double>(y) / s * 2.0))
        continue;
      // egyszerű élsimítás: a szomszédok aránya
      int hits = 0;
      for (int sy = -1; sy <= 1; ++sy)
        for (int sx = -1; sx <= 1; ++sx)
          if (inside((x + sx * 0.4) / s * 2.0, (y + sy * 0.4) / s * 2.0)) ++hits;
      int a = hits * 255 / 9;
      if (a <= 0) continue;
      c.blendPut(cx + x, cy + y, col, a);
    }
  }
}

void App::buildBackground() {
  Canvas& c = background_;
  c.resize(width_, height_);
  c.clear(rgb(7, 10, 24));
  for (int y = 0; y < height_; ++y) {
    double t = static_cast<double>(y) / std::max(1, height_ - 1);
    c.fillRect(0, y, width_, 1, blendColor(rgb(20, 28, 62), rgb(7, 10, 24), t));
  }

  // --- asztal ---
  Rect felt = L_.felt;
  const int rad = px(28);
  c.fillRoundRectBlend(Rect{felt.x, felt.y + px(5), felt.w, felt.h}, rad,
                       rgb(0, 0, 0), 120);
  c.setClip(felt, rad);
  c.verticalGradient3(felt, rgb(40, 132, 106), rgb(18, 96, 78), rgb(10, 62, 52));
  // textúra: finom függőleges szálak
  for (int i = 0; i < 900; ++i) {
    int x = felt.x + (i * 977) % felt.w;
    int y = felt.y + (i * 613) % felt.h;
    c.fillRect(x, y, 1, 6, rgb(120, 200, 172));
  }
  c.clearClip();
  // sötétített textúra-szálak (átlátszóan)
  c.setClip(felt, rad);
  for (int i = 0; i < 900; ++i) {
    int x = felt.x + (i * 733) % felt.w;
    int y = felt.y + (i * 421) % felt.h;
    c.fillRectBlend(x, y, 1, 4, rgb(150, 235, 200), 9);
  }
  c.clearClip();

  // fény a közepén (előre kiszámolt háttérben, ezért ritkább mintavétel is elég)
  c.radialGlow(felt.cx(), felt.y + felt.h / 2, static_cast<int>(felt.w * 0.40),
               rgb(120, 235, 190), 20);

  // dupla arany csík a szélen
  c.setClip(felt, rad);
  c.strokeRoundRect(Rect{felt.x + px(6), felt.y + px(6), felt.w - px(12),
                         felt.h - px(12)},
                    rad - px(4), rgb(190, 160, 70), std::max(1, px(2)));
  c.strokeRoundRect(Rect{felt.x + px(10), felt.y + px(10), felt.w - px(20),
                         felt.h - px(20)},
                    rad - px(6), rgb(90, 150, 120), std::max(1, px(1)));
  c.clearClip();

  // alsó sötét sáv a tét-választónak
  Rect bottom = rectAt(28, 648, 930, 132);
  c.fillRoundRectBlend(bottom, px(18), rgb(0, 0, 0), 70);
  backgroundValid_ = true;
}

void App::drawBackground(Canvas& c) {
  if (!backgroundValid_ || background_.width != c.width ||
      background_.height != c.height)
    buildBackground();
  // a statikus háttér gyors átmásolása
  if (background_.px.size() == c.px.size())
    std::memcpy(c.px.data(), background_.px.data(),
                c.px.size() * sizeof(uint32_t));
  else
    c.clear(rgb(7, 10, 24));
  c.clearClip();
}

void App::drawHeader(Canvas& c) {
  // cím balra
  const BitmapFont& f = font(34);
  c.drawText(f, L_.headerTitle.x, L_.headerTitle.y, "VIDEO PÓKER", kGold);
  int tw = c.textWidth(f, "VIDEO PÓKER");
  const BitmapFont& fs = font(18);
  c.drawText(fs, L_.headerTitle.x + tw + px(16),
             L_.headerTitle.y + px(20), "Jacks or Better", kMuted);

  // egyenleg-kapszula
  Rect chip = L_.balanceChip;
  c.fillRoundRect(chip, px(16), rgb(18, 26, 48));
  c.fillRoundRectBlend(chip, px(16), kGold, 22);
  c.strokeRoundRect(chip, px(16), blendColor(kGold, kGoldDark, 0.45),
                    std::max(1, px(1)));
  const BitmapFont& fl = font(14);
  c.drawText(fl, chip.x + px(16), chip.y + px(8), "EGYENLEG", kMuted);
  const BitmapFont& fv = font(26);
  c.drawTextRight(fv, chip.x + chip.w - px(16), chip.y + px(22),
                  formatFt(balance_), kGold);

  // játékosnév
  if (!playerName_.empty()) {
    const BitmapFont& fn = font(19);
    std::string label = "Játékos: " + playerName_;
    c.drawTextRight(fn, L_.balanceChip.x - px(24),
                    L_.balanceChip.y + px(14), label, kWhite);
  }
}

void App::drawCards(Canvas& c) {
  for (int i = 0; i < 5; ++i) {
    Rect r = L_.card[i];
    bool held = hold_[static_cast<size_t>(i)];
    bool visible = (assets_ != nullptr);
    // árnyék
    c.fillRoundRectBlend(Rect{r.x + px(2), r.y + px(6), r.w, r.h}, px(10),
                         rgb(0, 0, 0), 120);
    if (!visible) continue;
    if (phase_ == Phase::Betting) {
      // osztás előtt fedett lapok
      if (cardBackW_ == r.w && cardBackScaled_.width == r.w)
        c.drawImage(cardBackScaled_, r.x, r.y);
      else
        c.fillRoundRect(r, px(10), rgb(120, 30, 40));
      continue;
    }
    const Card& card = hand_[static_cast<size_t>(i)];
    const Image* img = assets_->face(card);
    if (img) {
      const Image& scaled = cardScaled_[card.suit][card.rank];
      if (scaled.hasAlpha)
        c.drawImageAlpha(scaled, r.x, r.y);
      else
        c.drawImage(scaled, r.x, r.y);
    } else {
      c.fillRoundRect(r, px(10), kWhite);
      c.drawTextCentered(font(20), r, "?", kInk);
    }
    if (held) {
      double pulse = 0.55 + 0.45 * flashPulse_;
      c.fillRoundRectBlend(Rect{r.x - px(4), r.y - px(4), r.w + px(8), r.h + px(8)},
                           px(12), kGold, static_cast<int>(45 + 55 * pulse));
      c.strokeRoundRect(Rect{r.x, r.y, r.w, r.h}, px(10), kGold,
                        std::max(2, px(3)));
    }
  }
}

void App::drawHoldButtons(Canvas& c) {
  bool active = (phase_ == Phase::Holding);
  for (int i = 0; i < 5; ++i) {
    Rect r = L_.hold[i];
    bool held = hold_[static_cast<size_t>(i)];
    if (!active) {
      c.fillRoundRectBlend(r, px(11), rgb(12, 20, 30), 60);
      if (held) {
        c.fillRoundRect(r, px(11), dimColor(kGold, 0.75));
        c.drawTextCentered(font(17), r, "TARTVA", kInk);
      }
      continue;
    }
    if (held) {
      double pulse = 0.5 + 0.5 * flashPulse_;
      Color base = blendColor(kGold, rgb(255, 240, 190), pulse);
      c.fillRoundRectBlend(Rect{r.x, r.y + px(3), r.w, r.h}, px(11),
                           rgb(0, 0, 0), 90);
      c.fillRoundRect(r, px(11), base);
      c.drawTextCentered(font(18), r, "TARTVA", kInk);
    } else {
      c.fillRoundRectBlend(Rect{r.x, r.y + px(3), r.w, r.h}, px(11),
                           rgb(0, 0, 0), 80);
      c.fillRoundRect(r, px(11), rgb(26, 44, 62));
      c.strokeRoundRect(r, px(11), rgb(110, 150, 180), std::max(1, px(1)));
      c.drawTextCentered(font(17), r, "TARTSD", rgb(198, 216, 236));
    }
  }
}

void App::drawBanner(Canvas& c) {
  Rect r = L_.banner;
  Color accent = rgb(214, 228, 246);
  bool lost = phase_ == Phase::DoubleLost ||
              ((phase_ == Phase::Showdown) && result_.kind == HandKind::Nothing);
  bool won = (phase_ == Phase::Showdown || phase_ == Phase::DoubleWon) &&
             result_.kind != HandKind::Nothing;
  Color bg = rgb(0, 0, 0);
  if (won) {
    accent = kGold;
    bg = rgb(58, 46, 10);
  }
  if (lost) accent = rgb(255, 158, 158);
  c.fillRoundRectBlend(r, px(12), bg, 120);
  if (won) c.strokeRoundRect(r, px(12), blendColor(kGold, kGoldDark, 0.4), std::max(1, px(1)));
  const BitmapFont& f = font(20);
  c.drawTextCentered(f, r, banner_, accent);
}

void App::drawDoublePanel(Canvas& c) {
  Rect p = L_.doublePanel;
  // A duplázás láncolható: amíg van nyeremény, újra lehet tippelni; a sorozat a
  // rossz tippnél (a nyeremény elvész) vagy a FELÍR-nél zárul.
  bool canDouble = (phase_ == Phase::Showdown) && winAmount_ > 0;
  bool canCollect = winAmount_ > 0 &&
                    (phase_ == Phase::Showdown || phase_ == Phase::DoubleWon);
  const bool chain = doubled_ && canDouble;   // már volt sikeres duplázás
  bool reveal = doubleRevealed_ && doubled_OrLost() && winAmount_ > 0;

  c.fillRoundRectBlend(Rect{p.x, p.y + px(4), p.w, p.h}, px(16), rgb(0, 0, 0), 80);
  c.fillRoundRect(p, px(16), rgb(14, 34, 36));
  c.fillRoundRectBlend(p, px(16), rgb(36, 78, 76), 110);
  c.strokeRoundRect(p, px(16), rgb(70, 126, 116), std::max(1, px(1)));

  // bal: kártya
  Rect cr = L_.doubleCard;
  c.fillRoundRectBlend(Rect{cr.x + px(2), cr.y + px(5), cr.w, cr.h}, px(9),
                       rgb(0, 0, 0), 130);
  const Image* faceImg = (reveal && assets_) ? assets_->face(doubleCard_) : nullptr;
  if (faceImg) {
    if (!doubleScaledValid_ || doubleScaledW_ != cr.w ||
        doubleScaledSuit_ != doubleCard_.suit ||
        doubleScaledRank_ != doubleCard_.rank) {
      Image::resize(*faceImg, doubleScaled_, cr.w, cr.h);
      doubleScaledValid_ = true;
      doubleScaledW_ = cr.w;
      doubleScaledSuit_ = doubleCard_.suit;
      doubleScaledRank_ = doubleCard_.rank;
    }
    c.drawImage(doubleScaled_, cr.x, cr.y);
  } else {
    if (cardBackW_ == cr.w) {
      c.drawImage(cardBackScaled_, cr.x, cr.y);
    } else {
      c.fillRoundRect(cr, px(9), rgb(96, 24, 34));
      c.strokeRoundRect(cr, px(9), kGold, std::max(1, px(2)));
      c.drawTextCentered(font(34), cr, "?", kGold);
    }
  }

  // jobb: szövegek és gombok
  const int tx = L_.redLabel.x + px(16);
  const char* subtitle =
      canDouble ? (chain ? "sorozatban duplázhatsz tovább - vagy írd fel"
                         : "válassz színt, és duplázd a nyereményed")
                : (phase_ == Phase::DoubleLost
                       ? "nem talált - a nyeremény elveszett"
                       : (canCollect ? "írd fel a nyereményt" : "most nem elérhető"));
  c.drawText(font(17), tx, p.y + px(10), "DUPLÁZÁS", kGold);
  c.drawText(font(14), tx, p.y + px(34), subtitle, rgb(178, 204, 200));
  if (winAmount_ > 0)
    c.drawTextRight(font(16), p.x + p.w - px(18), p.y + px(14),
                    "Nyeremény: " + formatFt(winAmount_), kGold);

  if (!canDouble && !canCollect && phase_ != Phase::DoubleLost) {
    c.drawTextCentered(font(15),
                       Rect{L_.redBtn.x, L_.redBtn.y,
                            L_.blackBtn.x + L_.blackBtn.w - L_.redBtn.x, px(50)},
                       "Nyerj az öt lappal, és itt duplázhatsz",
                       rgb(158, 186, 182));
    return;
  }

  const bool lost = (phase_ == Phase::DoubleLost);
  if (lost) {
    c.fillRoundRect(L_.redBtn, px(12), rgb(28, 34, 40));
    c.fillRoundRect(L_.blackBtn, px(12), rgb(28, 34, 40));
    c.drawTextCentered(font(17), L_.redBtn, "PIROS", rgb(120, 130, 140));
    c.drawTextCentered(font(17), L_.blackBtn, "FEKETE", rgb(120, 130, 140));
  } else {
    drawButton(c, L_.redBtn, "PIROS", kRed, canDouble, canDouble, false);
    drawButton(c, L_.blackBtn, "FEKETE", kBlackBtn, canDouble, canDouble, false);
  }
  drawButton(c, L_.collectBtn, lost ? "TOVÁBB" : "FELÍR", kGreen, canCollect || lost,
             false, false);

  if (canDouble && chain) {
    c.drawTextCentered(font(13),
                       Rect{L_.collectBtn.x, L_.collectBtn.y + L_.collectBtn.h + px(2),
                            L_.collectBtn.w, px(18)},
                       "találatnál tovább duplázhatsz - a FELÍR lezárja a sorozatot",
                       rgb(196, 220, 214));
  } else if (canCollect && !canDouble) {
    c.drawTextCentered(font(13),
                       Rect{L_.collectBtn.x, L_.collectBtn.y + L_.collectBtn.h + px(2),
                            L_.collectBtn.w, px(18)},
                       "a nyeremény hozzáadása az egyenleghez",
                       rgb(170, 196, 192));
  } else if (lost) {
    c.drawTextCentered(font(13),
                       Rect{L_.collectBtn.x, L_.collectBtn.y + L_.collectBtn.h + px(2),
                            L_.collectBtn.w, px(18)},
                       "a nyeremény elveszett - jöhet a következő kör",
                       rgb(214, 170, 170));
  }
}

bool App::doubled_OrLost() const {
  return phase_ == Phase::DoubleWon || phase_ == Phase::DoubleLost ||
         phase_ == Phase::Showdown;
}

void App::drawButton(Canvas& c, const Rect& r, const std::string& label, Color base,
                     bool enabled, bool glow, bool small) {
  double pulse = 0.5 + 0.5 * std::sin(timeSec_ * 6.0);
  bool hovered = (hover_ != Btn::None) && r.contains(mouseX_, mouseY_) && enabled;
  Color top = enabled ? blendColor(base, kWhite, hovered ? 0.20 : 0.08) : dimColor(base, 0.35);
  Color bottom = enabled ? dimColor(base, 0.62) : dimColor(base, 0.24);
  if (glow && enabled) {
    // villogó arany gyűrű a gomb körül
    int ringA = static_cast<int>(70 + 120 * pulse);
    Rect ring{r.x - px(4), r.y - px(4), r.w + px(8), r.h + px(8)};
    c.fillRoundRectBlend(ring, px(small ? 13 : 18), kGold, ringA);
  }
  Rect shadow{r.x, r.y + px(4), r.w, r.h};
  c.fillRoundRectBlend(shadow, px(small ? 10 : 14), rgb(0, 0, 0), 110);
  c.fillRoundRect(r, px(small ? 10 : 14), top);
  Rect lower{r.x, r.y + r.h / 2, r.w, r.h - r.h / 2};
  c.fillRoundRectBlend(lower, px(small ? 10 : 14), bottom, 160);
  // felső fény
  c.fillRoundRectBlend(Rect{r.x + px(3), r.y + px(2), r.w - px(6), px(2)},
                       px(1), kWhite, enabled ? 80 : 25);
  c.strokeRoundRect(r, px(small ? 10 : 14),
                    enabled ? blendColor(kWhite, base, 0.35) : rgb(70, 78, 96),
                    std::max(1, px(1)));
  Color textCol = enabled ? kWhite : rgb(150, 156, 172);
  int size = small ? 19 : 25;
  // ha a felirat nem fér ki, kisebb betűméret
  while (size > 14 && c.textWidth(font(size), label) > r.w - px(16)) size -= 3;
  c.drawTextCentered(font(size), r, label, textCol, 0);
}

void App::drawBottomBar(Canvas& c) {
  bool betting = (phase_ == Phase::Betting);

  c.drawText(font(14), L_.minus.x, L_.bottomBar.y + px(17), "TÉT", kMuted);
  // súgó a sor jobb szélén (a bal oldali magyarázat helyett, hogy ne érjenek össze)
  std::string hint;
  switch (phase_) {
    case Phase::Betting: hint = "kattints az összegre a beírásához  •  Enter: osztás"; break;
    case Phase::Holding: hint = "1-5: tartás  •  Enter: csere"; break;
    case Phase::Showdown:
      hint = winAmount_ > 0
                 ? "Piros / Fekete = duplázás  •  Felír / KÖVETKEZŐ = egyenleghez"
                 : "a KÖVETKEZŐ gombbal (vagy Enterrel) jön az új kör";
      break;
    case Phase::DoubleWon: hint = "Felír = a nyeremény hozzáadása az egyenleghez"; break;
    case Phase::DoubleLost: hint = "az ÚJ OSZTÁS gombbal (vagy Enterrel) jön a következő kör"; break;
    default: break;
  }
  c.drawTextRight(font(15), L_.bottomBar.x + L_.bottomBar.w - px(18),
                  L_.bottomBar.y + px(16), hint, rgb(150, 168, 200));

  // - / + gombok
  auto stepBtn = [&](const Rect& r, const char* label) {
    c.fillRoundRectBlend(Rect{r.x, r.y + px(3), r.w, r.h}, px(11), rgb(0, 0, 0), 90);
    c.fillRoundRect(r, px(11), betting ? rgb(40, 58, 92) : rgb(28, 36, 54));
    c.drawTextCentered(font(26), r, label, betting ? kWhite : rgb(120, 130, 150));
  };
  stepBtn(L_.minus, "–");
  stepBtn(L_.plus, "+");

  // tét összege
  {
    Rect r = L_.betValue;
    bool edit = editingBet_ && betting;
    c.fillRoundRect(r, px(11), edit ? rgb(16, 24, 44) : rgb(12, 20, 38));
    c.strokeRoundRect(r, px(11), edit ? kGold : rgb(78, 104, 146),
                      std::max(1, px(2)));
    const BitmapFont& f = font(24);
    std::string shown;
    if (edit) {
      shown = (betEdit_.empty() ? std::string("0") : betEdit_) + " Ft";
    } else {
      shown = formatFt(bet_);
    }
    Color col = betting ? kGold : rgb(196, 206, 226);
    c.drawTextCentered(f, r, shown, col);
    if (edit && std::fmod(timeSec_, 1.0) < 0.55) {
      int tw = c.textWidth(f, shown);
      int cursorX = r.x + (r.w + tw) / 2 + px(3);
      c.fillRect(cursorX, r.y + px(12), std::max(1, px(2)), r.h - px(24), kGold);
    }
  }

  // presetek
  long long presets[4] = {100, 500, 1000, -1};
  const char* labels[4] = {"100", "500", "1 000", "MAX"};
  for (int i = 0; i < 4; ++i) {
    Rect r = L_.preset[i];
    bool on = betting && bet_ == (presets[i] == -1 ? balance_ : presets[i]);
    c.fillRoundRectBlend(Rect{r.x, r.y + px(3), r.w, r.h}, px(10), rgb(0, 0, 0), 90);
    c.fillRoundRect(r, px(10), on ? kGold : (betting ? rgb(32, 46, 74) : rgb(24, 30, 46)));
    c.drawTextCentered(font(18), r, labels[i],
                       on ? kInk : (betting ? kWhite : rgb(124, 134, 156)));
  }

  // OSZT / CSERE / KÖVETKEZŐ / ÚJ OSZTÁS gomb
  {
    bool enabled = dealEnabled();
    const char* label = dealLabel();
    drawButton(c, L_.dealBtn, label, kGoldDark, enabled,
               phase_ == Phase::Betting && bet_ > 0, false);
  }


}

void App::drawSidebar(Canvas& c) {
  Rect p = L_.sidebar;
  c.fillRoundRectBlend(Rect{p.x, p.y + px(4), p.w, p.h}, px(20), rgb(0, 0, 0), 110);
  c.fillRoundRect(p, px(20), rgb(15, 22, 42));
  c.strokeRoundRect(p, px(20), rgb(52, 68, 108), std::max(1, px(1)));

  int y = p.y + px(18);
  c.drawText(font(17), p.x + px(20), y, "KIFIZETÉSI TÁBLA", kGold);
  y += px(34);

  struct Row {
    const char* name;
    HandKind kind;
  };
  static const Row rows[] = {
      {"Royal Flush", HandKind::RoyalFlush},
      {"Színsor", HandKind::StraightFlush},
      {"Póker", HandKind::FourOfAKind},
      {"Full House", HandKind::FullHouse},
      {"Szín", HandKind::Flush},
      {"Sor", HandKind::Straight},
      {"Drill", HandKind::ThreeOfAKind},
      {"Két pár", HandKind::TwoPair},
      {"J pár vagy jobb", HandKind::JacksOrBetter},
  };

  long long shownBet = (phase_ == Phase::Betting) ? bet_ : std::max(100LL, bet_);
  if (shownBet <= 0) shownBet = 100;

  const BitmapFont& fr = font(16);
  for (const Row& row : rows) {
    bool active = (phase_ == Phase::Showdown || phase_ == Phase::DoubleWon) &&
                  winAmount_ > 0 && result_.kind == row.kind;
    if (active) {
      c.fillRoundRect(Rect{p.x + px(9), y - px(3), p.w - px(18), px(28)},
                      px(7), rgb(56, 46, 14));
    }
    c.drawText(fr, p.x + px(20), y, row.name,
               active ? kGold : rgb(206, 216, 238));
    c.drawTextRight(fr, p.x + p.w - px(20), y,
                    formatFt(shownBet * payoutMultiplier(row.kind)),
                    active ? kGold : rgb(148, 168, 208));
    y += px(29);
  }

  y += px(10);
  Rect info{p.x + px(14), y, p.w - px(28), px(96)};
  c.fillRoundRect(info, px(12), rgb(22, 30, 54));
  const BitmapFont& fi = font(15);
  int ty = info.y + px(10);
  c.drawText(fi, info.x + px(12), ty, "JACKS OR BETTER", rgb(146, 168, 208));
  ty += px(20);
  c.drawText(fi, info.x + px(12), ty, "Csak a J pár vagy annál", rgb(188, 200, 228));
  ty += px(17);
  c.drawText(fi, info.x + px(12), ty, "jobb kombináció nyer.", rgb(188, 200, 228));

  // játékos / tét
  int iy = y + px(104);
  const BitmapFont& fp = font(16);
  c.drawText(fp, p.x + px(20), iy, "JÁTÉKOS", rgb(136, 156, 192));
  c.drawTextRight(fp, p.x + p.w - px(20), iy, playerName_, kWhite);
  iy += px(24);
  c.drawText(fp, p.x + px(20), iy, "TÉT", rgb(136, 156, 192));
  c.drawTextRight(fp, p.x + p.w - px(20), iy, formatFt(bet_), kGold);
  iy += px(24);
  c.drawText(fp, p.x + px(20), iy, "NYEREMÉNY", rgb(136, 156, 192));
  c.drawTextRight(fp, p.x + p.w - px(20), iy, formatFt(winAmount_),
                  winAmount_ > 0 ? kGold : rgb(120, 132, 158));

  // új játékos gomb
  Rect nb = newNameRect();
  c.fillRoundRectBlend(Rect{nb.x, nb.y + px(3), nb.w, nb.h}, px(12), rgb(0, 0, 0), 90);
  c.fillRoundRect(nb, px(12), rgb(32, 48, 86));
  c.strokeRoundRect(nb, px(12), rgb(66, 88, 140), std::max(1, px(1)));
  c.drawTextCentered(font(17), nb, "ÚJ JÁTÉKOS", rgb(202, 216, 246));
}

Rect App::newNameRect() const {
  return Rect{L_.sidebar.x + px(14), L_.sidebar.y + L_.sidebar.h - px(56),
              L_.sidebar.w - px(28), px(42)};
}

void App::drawNameOverlay(Canvas& c) {
  c.fillRectBlend(0, 0, width_, height_, rgb(4, 6, 16), 205);
  Rect panel = L_.namePanel;
  c.fillRoundRectBlend(Rect{panel.x, panel.y + px(8), panel.w, panel.h}, px(26),
                       rgb(0, 0, 0), 150);
  c.fillRoundRect(panel, px(26), rgb(22, 30, 58));
  c.fillRoundRectBlend(panel, px(26), rgb(60, 82, 150), 26);
  c.strokeRoundRect(panel, px(26), blendColor(kGold, kWhite, 0.15),
                    std::max(1, px(2)));

  const int cx = panel.cx();
  c.drawTextCentered(font(44), Rect{panel.x, panel.y + px(34), panel.w, px(56)},
                     "VIDEO PÓKER", kGold);
  c.drawTextCentered(font(19), Rect{panel.x, panel.y + px(90), panel.w, px(26)},
                     "Jacks or Better  •  kezdő tőke 5 000 Ft", kMuted);

  // színek
  const int pipY = panel.y + px(146);
  const Color redCol = rgb(236, 84, 92);
  const int gap = px(72);
  drawSuitPip(c, cx - gap * 2, pipY, px(30), 0, rgb(226, 234, 250));
  drawSuitPip(c, cx - gap, pipY, px(30), 1, redCol);
  drawSuitPip(c, cx, pipY, px(30), 2, redCol);
  drawSuitPip(c, cx + gap, pipY, px(30), 2, redCol);
  drawSuitPip(c, cx + gap * 2, pipY, px(30), 0, rgb(226, 234, 250));

  c.drawTextCentered(font(18), Rect{panel.x, panel.y + px(170), panel.w, px(24)},
                     "Add meg a játékos nevét:", kWhite);

  Rect field = L_.nameField;
  c.fillRoundRect(field, px(13), rgb(12, 18, 36));
  c.strokeRoundRect(field, px(13), kGold, std::max(1, px(2)));
  const BitmapFont& ff = font(26);
  std::string shown = inputText_.empty() ? "Játékos neve" : inputText_;
  Color col = inputText_.empty() ? rgb(110, 124, 156) : kWhite;
  c.drawText(ff, field.x + px(18), field.y + (field.h - ff.lineHeight) / 2, shown, col);
  if (std::fmod(timeSec_, 1.0) < 0.55) {
    int tw = c.textWidth(ff, inputText_);
    c.fillRect(field.x + px(20) + tw, field.y + px(14), std::max(1, px(2)),
               field.h - px(28), kGold);
  }

  Rect startBtn{field.x + px(112), field.y + px(88), field.w - px(224), px(54)};
  drawButton(c, startBtn, "JÁTÉK INDÍTÁSA", kGoldDark, true, true, false);

  if (!errorText_.empty()) {
    c.drawTextCentered(font(16),
                       Rect{panel.x + px(20), startBtn.y + px(62), panel.w - px(40), px(24)},
                       errorText_, rgb(255, 150, 150));
  }
  // Ha a mentett egyenlegek fájlját módosították: látható figyelmeztetés, hogy
  // a játékos tudja, miért nem jönnek vissza a korábbi egyenlegek.
  if (storeTampered_) {
    c.drawTextCentered(font(15),
                       Rect{panel.x + px(16), panel.y + px(392), panel.w - px(32), px(22)},
                       "A mentésfájlt módosították - az adatok nem használhatók.",
                       rgb(255, 170, 120));
  }

  c.drawTextCentered(font(15),
                     Rect{panel.x, panel.y + panel.h - px(42), panel.w, px(20)},
                     "Írd be a nevet, majd Enter  •  Esc: törlés", rgb(120, 136, 168));
}

void App::drawBankruptOverlay(Canvas& c) {
  c.fillRectBlend(0, 0, width_, height_, rgb(4, 6, 16), 210);
  Rect panel = rectAt(310, 210, 660, 380);
  c.fillRoundRect(panel, px(28), rgb(34, 18, 26));
  c.strokeRoundRect(panel, px(28), rgb(200, 70, 80), std::max(1, px(2)));
  c.drawTextCentered(font(44), Rect{panel.x, panel.y + px(40), panel.w, px(56)},
                     "VÉGE A JÁTÉKNAK", rgb(255, 120, 120));
  c.drawTextCentered(font(22), Rect{panel.x, panel.y + px(120), panel.w, px(30)},
                     playerName_ + " minden pénzét elvesztette.", kWhite);
  c.drawTextCentered(font(18), Rect{panel.x, panel.y + px(160), panel.w, px(26)},
                     "Ezzel a névvel többé nem lehet játszani.", kMuted);
  c.drawTextCentered(font(18), Rect{panel.x, panel.y + px(196), panel.w, px(26)},
                     "Új névvel viszont újra kezdhetsz 5 000 Ft-tal!", kGold);
  Rect btn{panel.cx() - px(150), panel.y + px(268), px(300), px(58)};
  drawButton(c, btn, "ÚJ JÁTÉKOS", kBlueDark, true, true, false);
}

void App::layoutButtons() {
  buttons_.clear();
  if (phase_ == Phase::Holding) {
    for (int i = 0; i < 5; ++i) {
      buttons_.push_back({static_cast<Btn>(static_cast<int>(Btn::Card0) + i),
                          L_.card[i], true, true});
      buttons_.push_back({static_cast<Btn>(static_cast<int>(Btn::Hold0) + i),
                          L_.hold[i], true, true});
    }
  }
  if (phase_ == Phase::Betting || phase_ == Phase::Holding) {
    buttons_.push_back({Btn::Minus, L_.minus, phase_ == Phase::Betting, true});
    buttons_.push_back({Btn::Plus, L_.plus, phase_ == Phase::Betting, true});
    buttons_.push_back({Btn::BetValue, L_.betValue, phase_ == Phase::Betting, true});
    for (int i = 0; i < 4; ++i)
      buttons_.push_back({static_cast<Btn>(static_cast<int>(Btn::Preset100) + i),
                          L_.preset[i], phase_ == Phase::Betting, true});
  }
  // Az OSZT / CSERE / ÚJ OSZTÁS gomb a kiértékelés és a duplázás után is aktív,
  // hogy a következő kört gombbal is el lehessen indítani (nem csak Enterrel).
  if (phase_ == Phase::Betting || phase_ == Phase::Holding ||
      phase_ == Phase::Showdown || phase_ == Phase::DoubleWon ||
      phase_ == Phase::DoubleLost) {
    buttons_.push_back({Btn::Deal, L_.dealBtn, dealEnabled(), true});
  }
  if (phase_ == Phase::Showdown || phase_ == Phase::DoubleWon ||
      phase_ == Phase::DoubleLost) {
    bool canDouble = winAmount_ > 0 && phase_ == Phase::Showdown;
    buttons_.push_back({Btn::Red, L_.redBtn, canDouble, true});
    buttons_.push_back({Btn::Black, L_.blackBtn, canDouble, true});
    buttons_.push_back({Btn::Collect, L_.collectBtn,
                        winAmount_ > 0 || phase_ == Phase::DoubleLost, true});
  }
  if (phase_ != Phase::NameEntry && phase_ != Phase::Bankrupt)
    buttons_.push_back({Btn::NewName, newNameRect(), true, true});
  if (phase_ == Phase::Bankrupt) {
    Rect panel = rectAt(310, 210, 660, 380);
    Rect btn{panel.cx() - px(150), panel.y + px(268), px(300), px(58)};
    buttons_.push_back({Btn::NewName, btn, true, true});
  }
  if (phase_ == Phase::NameEntry) {
    Rect field = L_.nameField;
    Rect startBtn{field.x + px(112), field.y + px(88), field.w - px(224), px(54)};
    buttons_.push_back({Btn::Deal, startBtn, true, true});
  }
}

const char* App::dealLabel() const {
  switch (phase_) {
    case Phase::Holding: return "CSERE";
    case Phase::Showdown: return "KÖVETKEZŐ";
    case Phase::DoubleWon:
    case Phase::DoubleLost: return "ÚJ OSZTÁS";
    default: return "OSZT";
  }
}

bool App::dealEnabled() const {
  switch (phase_) {
    case Phase::Betting: return balance_ > 0 && bet_ > 0;
    case Phase::Holding: return true;
    case Phase::Showdown: return true;  // a FELÍR a nyereményt menti, nem veszik el
    case Phase::DoubleLost: return true;
    case Phase::DoubleWon: return false;            // előbb Felír
    default: return false;
  }
}

void App::render(Canvas& c) {
  layoutButtons();
  drawBackground(c);
  drawHeader(c);

  if (phase_ != Phase::NameEntry && phase_ != Phase::Bankrupt) {
    drawSidebar(c);
    drawCards(c);
    drawHoldButtons(c);
    drawBanner(c);
    drawDoublePanel(c);
    drawBottomBar(c);
  }

  if (phase_ == Phase::NameEntry) drawNameOverlay(c);
  if (phase_ == Phase::Bankrupt) drawBankruptOverlay(c);
}

}  // namespace vp
