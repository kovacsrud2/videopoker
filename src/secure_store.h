// Titkosított, integritás-védett helyi tároló.
//
// A játék két fájlt ír (egyenlegek, félbeszakított játék). Ha ezek sima
// szövegesek lennének, bárki átírhatná bennük az összegeket. Ezért a tartalom
// bináris, titkosított formában kerül a lemezre, és HMAC-SHA256 pecsét védi:
//
//     "VPK1" | iv[16] | rejtjelezett tartalom | pecsét[16]
//
// A rejtjelezés SHA-256 alapú folyam-rejtjel (a kulcs és az iv függvényében
// generált bájtfolyam XOR-ozása). Ez nem katonai erősségű titkosítás, de a
// felhasználó számára a fájl értelmezhetetlen, és a kézi módosítást a pecsét
// 1/2^128 eséllyel elnéző hamisítás kivételével minden esetben elkapja.
//
// Külső könyvtár nélkül működik (saját SHA-256), így a Windowson is
// fordítható marad további függőségek nélkül.
#ifndef VIDEOPOKER_SECURE_STORE_H
#define VIDEOPOKER_SECURE_STORE_H

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace vp {

// A tömör, 32 bájtos SHA-256 lenyomat.
inline void sha256(const unsigned char* data, size_t size, unsigned char out[32]);

// A tartalom lepecsételése: tömör bináris előállítása.
inline std::string secureSeal(const std::string& plain);

// A lepecsételt tartalom visszaalakítása. false: nem ez a formátum, sérült,
// vagy kézzel módosították (a pecsét nem egyezik).
inline bool secureOpen(const std::string& blob, std::string& plain);

// Ez a bájtfolyam elején a formátum-azonosítója?
inline bool looksSealed(const std::string& blob);

// ---------------------------------------------------------------------------
// Megvalósítás. Szándékosan header-only (inline függvények): így a
// Code::Blocks projektbe nem kell külön .cpp fájlt felvenni, és nem fordulhat
// elő, hogy a linker nem találja a secureSeal/secureOpen/sha256 szimbólumokat.
// ---------------------------------------------------------------------------

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

constexpr const char kMagic[4] = {'V', 'P', 'K', '1'};
constexpr size_t kIvSize = 16;
constexpr size_t kMacSize = 16;   // a pecsét első 16 bájtja (128 bit)
constexpr size_t kHeaderSize = sizeof(kMagic) + kIvSize;

// A program titkosítási kulcsa. Nem titok abban az értelemben, hogy a
// binárisból kinyerhető - a cél az, hogy a mentésfájl ne legyen olvasható és
// kézzel átírható. A pecsét a véletlen módosítások és a naiv hamisítás ellen véd.
const unsigned char kKey[32] = {
    0x9e, 0x37, 0x79, 0xb9, 0x7f, 0x4a, 0x7c, 0x15, 0xa2, 0x51, 0x8c, 0x2d,
    0x4b, 0x6f, 0x0e, 0x33, 0xc7, 0x18, 0x94, 0x5d, 0xe6, 0x71, 0x2a, 0x8b,
    0x03, 0xf5, 0x6c, 0x99, 0x10, 0xdd, 0x47, 0x62};
const size_t kKeySize = sizeof(kKey);

// --- SHA-256 (FIPS 180-4), saját, külső függőség nélkül ---------------------

const uint32_t kInit[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                           0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

const uint32_t kRound[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1,
    0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786,
    0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a,
    0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

inline void sha256Block(uint32_t st[8], const unsigned char block[64]) {
  uint32_t w[64];
  for (int i = 0; i < 16; ++i) {
    w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
           (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
           (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
           static_cast<uint32_t>(block[i * 4 + 3]);
  }
  for (int i = 16; i < 64; ++i) {
    const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
  uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
  for (int i = 0; i < 64; ++i) {
    const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    const uint32_t ch = (e & f) ^ (~e & g);
    const uint32_t t1 = h + S1 + ch + kRound[i] + w[i];
    const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    const uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
    const uint32_t t2 = S0 + mj;
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  st[0] += a; st[1] += b; st[2] += c; st[3] += d;
  st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

void sha256Raw(const unsigned char* data, size_t size, unsigned char out[32]) {
  uint32_t st[8];
  std::memcpy(st, kInit, sizeof(st));
  size_t full = size / 64;
  for (size_t i = 0; i < full; ++i) sha256Block(st, data + i * 64);

  unsigned char tail[128];
  std::memset(tail, 0, sizeof(tail));
  const size_t rest = size - full * 64;
  if (rest) std::memcpy(tail, data + full * 64, rest);
  tail[rest] = 0x80;
  const size_t tailLen = (rest + 1 + 8 <= 64) ? 64 : 128;
  const uint64_t bits = static_cast<uint64_t>(size) * 8;
  for (int i = 0; i < 8; ++i)
    tail[tailLen - 1 - i] = static_cast<unsigned char>((bits >> (8 * i)) & 0xff);
  sha256Block(st, tail);
  if (tailLen == 128) sha256Block(st, tail + 64);

  for (int i = 0; i < 8; ++i) {
    out[i * 4] = static_cast<unsigned char>((st[i] >> 24) & 0xff);
    out[i * 4 + 1] = static_cast<unsigned char>((st[i] >> 16) & 0xff);
    out[i * 4 + 2] = static_cast<unsigned char>((st[i] >> 8) & 0xff);
    out[i * 4 + 3] = static_cast<unsigned char>(st[i] & 0xff);
  }
}

// Kulcsolt lenyomat (HMAC-szerű: H(kulcs || üzenet)).
void keyedHash(const unsigned char* msg, size_t size, unsigned char out[32]) {
  std::vector<unsigned char> buf(kKeySize + size);
  std::memcpy(buf.data(), kKey, kKeySize);
  if (size) std::memcpy(buf.data() + kKeySize, msg, size);
  sha256Raw(buf.data(), buf.size(), out);
}

// Bájtfolyam a rejtjelezéshez: SHA-256(kulcs || iv || számláló).
void keystream(const unsigned char iv[kIvSize], unsigned char* out, size_t size) {
  size_t done = 0;
  uint32_t counter = 0;
  while (done < size) {
    unsigned char input[kKeySize + kIvSize + 4];
    std::memcpy(input, kKey, kKeySize);
    std::memcpy(input + kKeySize, iv, kIvSize);
    input[kKeySize + kIvSize] = static_cast<unsigned char>((counter >> 24) & 0xff);
    input[kKeySize + kIvSize + 1] = static_cast<unsigned char>((counter >> 16) & 0xff);
    input[kKeySize + kIvSize + 2] = static_cast<unsigned char>((counter >> 8) & 0xff);
    input[kKeySize + kIvSize + 3] = static_cast<unsigned char>(counter & 0xff);
    unsigned char block[32];
    sha256Raw(input, sizeof(input), block);
    const size_t n = std::min<size_t>(32, size - done);
    std::memcpy(out + done, block, n);
    done += n;
    ++counter;
  }
}

}  // namespace

inline void sha256(const unsigned char* data, size_t size, unsigned char out[32]) {
  sha256Raw(data, size, out);
}

inline bool looksSealed(const std::string& blob) {
  return blob.size() >= kHeaderSize + kMacSize &&
         std::memcmp(blob.data(), kMagic, sizeof(kMagic)) == 0;
}

inline std::string secureSeal(const std::string& plain) {
  // Véletlen iv: minden mentés más bájtokat ad, így a fájlok összevetéséből
  // sem lehet következtetni a tartalomra.
  std::random_device rd;
  unsigned char iv[kIvSize];
  for (size_t i = 0; i < kIvSize; i += 4) {
    const uint32_t v = rd();
    for (int b = 0; b < 4; ++b)
      iv[i + b] = static_cast<unsigned char>((v >> (8 * b)) & 0xff);
  }

  std::string out;
  out.reserve(kHeaderSize + plain.size() + kMacSize);
  out.append(kMagic, sizeof(kMagic));
  out.append(reinterpret_cast<const char*>(iv), kIvSize);

  std::vector<unsigned char> stream(plain.size());
  if (!plain.empty()) {
    keystream(iv, stream.data(), stream.size());
    for (size_t i = 0; i < plain.size(); ++i)
      out.push_back(static_cast<char>(
          static_cast<unsigned char>(plain[i]) ^ stream[i]));
  }

  // pecsét: az egész blokk (fejléc + rejtjelezett adat) lenyomata
  unsigned char mac[32];
  keyedHash(reinterpret_cast<const unsigned char*>(out.data()), out.size(), mac);
  out.append(reinterpret_cast<const char*>(mac), kMacSize);
  return out;
}

inline bool secureOpen(const std::string& blob, std::string& plain) {
  if (!looksSealed(blob)) return false;
  const size_t bodySize = blob.size() - kHeaderSize - kMacSize;

  // 1) pecsét ellenőrzése
  unsigned char mac[32];
  keyedHash(reinterpret_cast<const unsigned char*>(blob.data()),
            kHeaderSize + bodySize, mac);
  if (std::memcmp(mac, blob.data() + kHeaderSize + bodySize, kMacSize) != 0)
    return false;

  // 2) visszafejtés
  unsigned char iv[kIvSize];
  std::memcpy(iv, blob.data() + sizeof(kMagic), kIvSize);
  plain.assign(bodySize, '\0');
  if (bodySize) {
    std::vector<unsigned char> stream(bodySize);
    keystream(iv, stream.data(), stream.size());
    const unsigned char* body = reinterpret_cast<const unsigned char*>(
        blob.data() + kHeaderSize);
    for (size_t i = 0; i < bodySize; ++i)
      plain[i] = static_cast<char>(body[i] ^ stream[i]);
  }
  return true;
}

}  // namespace vp

#endif  // VIDEOPOKER_SECURE_STORE_H
