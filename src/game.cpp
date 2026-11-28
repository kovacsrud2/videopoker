#include "game.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

#include "platform.h"

namespace vp {

namespace {

// fájlnevekhez: a képek nevei "jack_of_hearts.png" stb.
const char* const kRankFileNames[] = {"",  "",     "2",     "3",    "4",    "5",
                                      "6", "7",    "8",     "9",    "10",   "jack",
                                      "queen", "king", "ace"};

const char* const kRankNamesHu[] = {"",     "",     "2",    "3",   "4",    "5",
                                    "6",    "7",    "8",    "9",   "10",   "Bubi",
                                    "Dáma", "Király", "Ász"};

// suit: 0 = treff, 1 = káró, 2 = szív, 3 = pikk
const char* const kSuitFiles[] = {"clubs", "diamonds", "hearts", "spades"};
const char* const kSuitNamesHu[] = {"treff", "káró", "szív", "pikk"};

std::string trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

}  // namespace

std::string cardFileName(const Card& c) {
  return std::string(kRankFileNames[c.rank]) + "_of_" + kSuitFiles[c.suit] + ".png";
}

std::string cardNameHu(const Card& c) {
  return std::string(kRankNamesHu[c.rank]) + " " + kSuitNamesHu[c.suit];
}

HandResult evaluateHand(const std::array<Card, 5>& hand) {
  int rankCount[15] = {0};
  int suitCount[4] = {0};
  for (const Card& c : hand) {
    ++rankCount[c.rank];
    ++suitCount[c.suit];
  }

  bool flush = false;
  for (int s = 0; s < 4; ++s)
    if (suitCount[s] == 5) flush = true;

  // Sorrend: royal (!), sor, full house, szín, drill, két pár, pár
  std::vector<int> ranks;
  for (int r = 2; r <= 14; ++r)
    if (rankCount[r] > 0) ranks.push_back(r);

  bool straight = false;
  int straightHigh = 0;
  if (ranks.size() == 5) {
    bool consecutive = true;
    for (size_t i = 1; i < ranks.size(); ++i)
      if (ranks[i] != ranks[i - 1] + 1) consecutive = false;
    if (consecutive) {
      straight = true;
      straightHigh = ranks.back();
    } else if (ranks[0] == 2 && ranks[1] == 3 && ranks[2] == 4 &&
               ranks[3] == 5 && ranks[4] == 14) {
      // A-2-3-4-5: pókerváltozat, Ász lent
      straight = true;
      straightHigh = 5;
    }
  }

  if (straight && flush && straightHigh == 14) {
    return {HandKind::RoyalFlush, payoutMultiplier(HandKind::RoyalFlush),
            "Royal Flush"};
  }
  if (straight && flush) {
    return {HandKind::StraightFlush, payoutMultiplier(HandKind::StraightFlush),
            "Színsor"};
  }

  int four = 0, three = 0, pairs = 0, highPairRank = 0;
  for (int r = 2; r <= 14; ++r) {
    if (rankCount[r] == 4) four = r;
    if (rankCount[r] == 3) three = r;
    if (rankCount[r] == 2) {
      ++pairs;
      if (r > highPairRank) highPairRank = r;
    }
  }

  if (four) {
    return {HandKind::FourOfAKind, payoutMultiplier(HandKind::FourOfAKind),
            "Póker (négy egyforma)"};
  }
  if (three && pairs == 1) {
    return {HandKind::FullHouse, payoutMultiplier(HandKind::FullHouse),
            "Full House"};
  }
  if (flush) {
    return {HandKind::Flush, payoutMultiplier(HandKind::Flush), "Szín"};
  }
  if (straight) {
    return {HandKind::Straight, payoutMultiplier(HandKind::Straight), "Sor"};
  }
  if (three) {
    return {HandKind::ThreeOfAKind, payoutMultiplier(HandKind::ThreeOfAKind),
            "Drill (három egyforma)"};
  }
  if (pairs >= 2) {
    return {HandKind::TwoPair, payoutMultiplier(HandKind::TwoPair), "Két pár"};
  }
  // Jacks or Better: csak J pár vagy magasabb pár nyer
  if (pairs == 1 && highPairRank >= 11) {
    const char* name = highPairRank == 11   ? "J pár"
                       : highPairRank == 12 ? "Q pár"
                       : highPairRank == 13 ? "K pár"
                                            : "Ász pár";
    return {HandKind::JacksOrBetter, payoutMultiplier(HandKind::JacksOrBetter),
            name};
  }

  return {HandKind::Nothing, 0, "Nincs nyerő kombináció"};
}

std::vector<Card> Deck::fullDeck() {
  std::vector<Card> v;
  v.reserve(52);
  for (int suit = 0; suit < 4; ++suit)
    for (int rank = 2; rank <= 14; ++rank) v.push_back({rank, suit});
  return v;
}

void Deck::reset() {
  cards_ = fullDeck();
  pos_ = 0;
}

void Deck::shuffle(std::mt19937& rng) {
  std::shuffle(cards_.begin(), cards_.end(), rng);
  pos_ = 0;
}

void Deck::exportState(std::vector<int>& out) const {
  out.clear();
  out.reserve(cards_.size() * 2 + 1);
  for (const Card& c : cards_) {
    out.push_back(c.rank);
    out.push_back(c.suit);
  }
  out.push_back(static_cast<int>(pos_));
}

bool Deck::importState(const std::vector<int>& in) {
  if (in.empty() || in.size() % 2 != 1) return false;
  cards_.clear();
  const size_t n = (in.size() - 1) / 2;
  bool seen[4][15] = {{false}};
  for (size_t i = 0; i < n; ++i) {
    int rank = in[i * 2];
    int suit = in[i * 2 + 1];
    if (rank < 2 || rank > 14 || suit < 0 || suit > 3) return false;
    if (seen[suit][rank]) return false;   // ismétlődő lap: érvénytelen
    seen[suit][rank] = true;
    cards_.push_back({rank, suit});
  }
  int pos = in.back();
  if (pos < 0 || static_cast<size_t>(pos) > cards_.size()) return false;
  pos_ = static_cast<size_t>(pos);
  return true;
}

Card Deck::draw() {
  if (pos_ >= cards_.size()) reset();  // biztonsági újratöltés
  return cards_[pos_++];
}

bool PlayerStore::load(const std::string& path) {
  balances_.clear();
  FILE* fp = openUtf8(path, "rb");
  if (!fp) return false;
  std::string content;
  char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0) content.append(buf, n);
  std::fclose(fp);

  std::istringstream in(content);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) continue;
    std::istringstream ss(line);
    std::string name;
    long long bal = 0;
    if (!std::getline(ss, name, '\t')) continue;
    if (!(ss >> bal)) continue;
    if (!name.empty()) balances_[name] = bal;
  }
  return true;
}

bool PlayerStore::save(const std::string& path) const {
  FILE* fp = openUtf8(path, "wb");
  if (!fp) return false;
  for (const auto& kv : balances_) {
    std::string line = kv.first + "\t" + std::to_string(kv.second) + "\n";
    std::fwrite(line.data(), 1, line.size(), fp);
  }
  std::fclose(fp);
  return true;
}

bool PlayerStore::exists(const std::string& name) const {
  return balances_.find(name) != balances_.end();
}

long long PlayerStore::balance(const std::string& name) const {
  auto it = balances_.find(name);
  return it == balances_.end() ? -1 : it->second;
}

void PlayerStore::setBalance(const std::string& name, long long balance) {
  balances_[name] = balance;
}

bool sanitizeName(const std::string& in, std::string& out) {
  std::string s = trim(in);
  if (s.size() < 1 || s.size() > 24) return false;
  for (unsigned char c : s) {
    // UTF-8 többbájtos karakterek (magyar ékezetek) megengedettek
    if (c < 0x20 || c == 0x7f) return false;
    if (c == '\t') return false;
  }
  // ne legyen csak szóköz
  out = s;
  return true;
}

std::string formatFt(long long amount) {
  bool neg = amount < 0;
  unsigned long long v = neg ? static_cast<unsigned long long>(-amount)
                             : static_cast<unsigned long long>(amount);
  std::string digits = std::to_string(v);
  std::string grouped;
  int count = 0;
  for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
    grouped.push_back(digits[static_cast<size_t>(i)]);
    if (++count % 3 == 0 && i > 0) grouped.push_back(' ');
  }
  std::reverse(grouped.begin(), grouped.end());
  return (neg ? "-" : "") + grouped + " Ft";
}

}  // namespace vp
