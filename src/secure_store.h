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

#include <string>

namespace vp {

// A tömör, 32 bájtos SHA-256 lenyomat.
void sha256(const unsigned char* data, size_t size, unsigned char out[32]);

// A tartalom lepecsételése: tömör bináris előállítása.
std::string secureSeal(const std::string& plain);

// A lepecsételt tartalom visszafejtése. false: nem ez a formátum, sérült,
// vagy kézzel módosították (a pecsét nem egyezik).
bool secureOpen(const std::string& blob, std::string& plain);

// Ez a bájtfolyam elején a formátum azonosítója?
bool looksSealed(const std::string& blob);

}  // namespace vp

#endif  // VIDEOPOKER_SECURE_STORE_H
