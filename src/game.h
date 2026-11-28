// Video Póker (Jacks or Better) - játéklogika
// Ez a modul nem függ grafikus felülettől, így headless is tesztelhető.
#ifndef VIDEOPOKER_GAME_H
#define VIDEOPOKER_GAME_H

#include <array>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace vp {

// Egy kártya: rank 2..14 (J=11, Q=12, K=13, A=14), suit 0..3
// suit: 0 = treff (clubs), 1 = káró (diamonds), 2 = szív (hearts), 3 = pikk (spades)
struct Card {
  int rank = 2;
  int suit = 0;
  bool isRed() const { return suit == 1 || suit == 2; }
  bool isBlack() const { return suit == 0 || suit == 3; }
};

enum class HandKind {
  Nothing = 0,
  JacksOrBetter,   // J pár vagy magasabb pár
  TwoPair,
  ThreeOfAKind,
  Straight,
  Flush,
  FullHouse,
  FourOfAKind,
  StraightFlush,
  RoyalFlush
};

struct HandResult {
  HandKind kind = HandKind::Nothing;
  int multiplier = 0;          // nyeremény = tét * multiplier
  std::string nameHu;          // magyar megnevezés
};

// Kifizetési tábla (tét szorzó) - klasszikus 9/6 Jacks or Better
inline int payoutMultiplier(HandKind k) {
  switch (k) {
    case HandKind::RoyalFlush:    return 250;
    case HandKind::StraightFlush: return 50;
    case HandKind::FourOfAKind:   return 25;
    case HandKind::FullHouse:     return 9;
    case HandKind::Flush:         return 6;
    case HandKind::Straight:      return 4;
    case HandKind::ThreeOfAKind:  return 3;
    case HandKind::TwoPair:       return 2;
    case HandKind::JacksOrBetter: return 1;
    case HandKind::Nothing:       return 0;
  }
  return 0;
}

// Öt lapos kéz kiértékelése
HandResult evaluateHand(const std::array<Card, 5>& hand);

// Kártya fájlneve a cards/ mappában, pl. "ace_of_spades.png"
std::string cardFileName(const Card& c);
// Magyar kártyanév, pl. "Ász pikk", "10 szív"
std::string cardNameHu(const Card& c);

// Összekevert 52 lapos pakli
class Deck {
 public:
  Deck() { reset(); }
  void reset();                                  // új, rendezett pakli
  void shuffle(std::mt19937& rng);               // keverés
  Card draw();                                   // következő lap (üresnél újrakeveri)
  int remaining() const { return static_cast<int>(cards_.size() - pos_); }
  static std::vector<Card> fullDeck();

  // Állapot mentése/visszatöltése (hogy egy félbeszakított játékot folytatni
  // lehessen ismétlődő lapok nélkül).
  void exportState(std::vector<int>& out) const;   // 2*rank+suit párok, utána a pozíció
  bool importState(const std::vector<int>& in);

 private:
  std::vector<Card> cards_;
  size_t pos_ = 0;
};

// Játékos-egyenlegek tárolása fájlban: "név<TAB>egyenleg" soronként.
// A 0 egyenlegű nevek bent maradnak: az illető többé nem játszhat vele.
class PlayerStore {
 public:
  static constexpr long long kStartingBalance = 5000;

  // A betöltés kimenetele: megkülönbözteti a „nincs még mentés” esetet a
  // „valaki hozzányúlt a fájlhoz” esettől.
  enum class LoadStatus {
    Missing,   // nincs ilyen fájl (első indítás)
    Ok,        // rendben betöltve
    Tampered,  // a fájl nem nyitható meg: módosított vagy sérült
  };

  // acceptedLegacyBefore: a régi (szöveges) mentés átvételének felső
  // időkorlátja (a fájl módosítási ideje). 0 = nincs megadva, ilyenkor a
  // program a saját exe-je idejét használja. A játék indításkor rögzít egy
  // időpontot, így egy később létrehozott hamis fájlt nem vesz át.
  bool load(const std::string& path, long long acceptedLegacyBefore = 0);
  LoadStatus status() const { return status_; }
  // Igaz, ha régi (szöveges) mentést vettünk át - ilyenkor érdemes azonnal
  // titkosított formában visszamenti (a játék ezt meg is teszi).
  bool legacyFormat() const { return legacyFormat_; }
  bool save(const std::string& path) const;      // false ha nem írható
  bool exists(const std::string& name) const;
  long long balance(const std::string& name) const;  // -1 ha nincs ilyen név
  void setBalance(const std::string& name, long long balance);
  const std::map<std::string, long long>& all() const { return balances_; }

 private:
  std::map<std::string, long long> balances_;
  LoadStatus status_ = LoadStatus::Missing;
  bool legacyFormat_ = false;
  long long legacyCutoff_ = 0;
};

// Név tisztítása/ellenőrzése: trim, 1..24 karakter, tab/sortörés nem lehet benne.
bool sanitizeName(const std::string& in, std::string& out);
// Pénz formázása magyar stílusban: 5000 -> "5 000 Ft"
std::string formatFt(long long amount);

}  // namespace vp

#endif  // VIDEOPOKER_GAME_H
