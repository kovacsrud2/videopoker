// A kártyaképeket tartalmazó DLL (videopoker_cards.dll) nyilvános felülete.
//
// A játék nem fájlrendszerből, hanem a mellette lévő DLL-ből olvassa a
// kártyaképeket: így nem kell mellé másolni a cards/ mappát, és nem lehet
// elrontani a mappát/elnevezést sem. Egyetlen fájl: videopoker_cards.dll.
//
// A képek a DLL fájl végére fűzött csomagban vannak (a PNG-k bájtjai
// változatlanul), a DLL a saját fájlját olvassa be és a memóriába mappeli.
// Így a modul határán csak bájtok mennek át, nincs C++ objektum/DLL-határ
// probléma (eltérő runtime stb.), és a DLL forrása néhány KB marad.
//
// A csomag formátumát a tools/pack_cards.py írja, a DLL olvassa.
//
// Ha a DLL nem található vagy nem érvényes, a játék visszaesik a cards/
// mappára (fejlesztés közben ez a kényelmes út).
#ifndef VIDEOPOKER_CARDS_DLL_H
#define VIDEOPOKER_CARDS_DLL_H

#include <cstddef>
#include <cstdint>

// Verzió: 1. Ha az adatformátum változik, növeljük.
#define VP_CARDS_DLL_VERSION 1

// A DLL exportált függvényeinek nevei.
#define VP_CARDS_FN_VERSION "vp_cards_version"
#define VP_CARDS_FN_COUNT "vp_cards_count"
#define VP_CARDS_FN_INDEX "vp_cards_index"
#define VP_CARDS_FN_READ "vp_cards_read"

// A csomag azonosítója. A .res (erőforrás) fájlbeli RCDATA blokk elején áll,
// a DLL pedig az erőforrásból olvassa (nem a fájl végéről).
#define VP_CARDS_PACK_MAGIC "VPCDPACK"
#define VP_CARDS_PACK_RESOURCE 3000   // az RCDATA erőforrás azonosítója

// Windows-on __declspec/__cdecl kell; a Linux-os szintaxis-ellenőrzéshez
// (stub windows.h, -DVP_NO_DECLSPEC) ezek nélkül is fordulnia kell.
#if defined(_WIN32) && !defined(VP_NO_DECLSPEC)
#define VP_CARDS_CALL __cdecl
// A DLL saját fordításakor exportálunk, a játékban importálunk. A deklaráció
// hordozza az attribútumot, a definíció örökli - így nincs „redeclared
// without dllimport” figyelmeztetés.
#if defined(VP_CARDS_DLL_BUILD)
#define VP_CARDS_API extern "C" __declspec(dllexport)
#else
#define VP_CARDS_API extern "C" __declspec(dllimport)
#endif
#else
#define VP_CARDS_CALL
#define VP_CARDS_API extern "C"
#endif

#ifndef VP_CARDS_API
#define VP_CARDS_API extern "C"
#endif

// Egy beágyazott fájl leírója (a játék ezt kéri le a listához, hogy
// ellenőrizhesse, minden szükséges kép megvan-e).
struct VpCardEntry {
  char name[32];     // pl. "ace_of_spades.png", "card_back_red.png"
  uint32_t size;     // a PNG mérete bájtban
};

VP_CARDS_API int VP_CARDS_CALL vp_cards_version(void);
// A beágyazott fájlok száma.
VP_CARDS_API int VP_CARDS_CALL vp_cards_count(void);
// Az i. fájl leírója; 0 = siker, -1 = érvénytelen index.
VP_CARDS_API int VP_CARDS_CALL vp_cards_index(int i, VpCardEntry* out);
// Az i. fájl PNG-bájtjai. Siker esetén *data a DLL belső, memóriába mappelt
// területére mutat (nem kell felszabadítani, a DLL élettartamáig érvényes),
// *size a méret.
VP_CARDS_API int VP_CARDS_CALL vp_cards_read(int i, const unsigned char** data,
                                              unsigned int* size);

#endif  // VIDEOPOKER_CARDS_DLL_H
