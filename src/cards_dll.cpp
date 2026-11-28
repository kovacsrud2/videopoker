// A kártyaképeket tartalmazó DLL (videopoker_cards.dll).
//
// A cards/*.png fájlok tartalma a DLL fájl végére van fűzve (lásd
// tools/pack_cards.py). A DLL indításkor a saját fájlját megnyitja és
// memóriába mappeli, majd onnan szolgálja ki a képeket.
//
// A modul szándékosan minimális: nincs C++ runtime függősége (nincs STL,
// nincs new/delete, nincs kivétel), így bármelyik MinGW/GCC verzióval
// fordított játék mellé odaadható.
//
// Fordítás (Windows, Code::Blocks vagy parancssor):
//   g++ -std=c++17 -O2 -shared -static -static-libgcc -static-libstdc++ ^
//       -Isrc src/cards_dll.cpp -o videopoker_cards.dll
//
// (A fordítás után futtatni kell a tools/pack_cards.py-t, ami a DLL végére
// fűzi a képeket. A build_win.ps1 ezt automatikusan megteszi.)
#define VP_CARDS_DLL_BUILD 1

#include "cards_dll.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdio>
#include <dlfcn.h>
#endif

namespace {

// A csomag leírója az RCDATA erőforrás-blokk elején.
struct PackFooter {
  char magic[8];        // "VPCDPACK"
  uint32_t version;     // 1
  uint32_t count;       // beágyazott fájlok száma
  uint32_t tableOffset; // a bejegyzés-tábla kezdete a fájlon belül
  uint32_t reserved;    // 0
};

struct PackEntry {
  char name[32];
  uint32_t offset;      // a PNG kezdete a fájlon belül
  uint32_t size;
};

const PackEntry* gEntries = nullptr;
uint32_t gCount = 0;

// A csomag előkeresése.
//
// A blokk formátuma (mindkét platformon ugyanaz):
//     [PackFooter][bejegyzéstábla][PNG-k]
// az eltolások a blokk elejétől számítanak.
//
// Windowson a blokk a DLL **erőforrás-szekciójában** van (RCDATA 3000), amit a
// tools/pack_cards.py ír .res fájlba, a windres pedig a DLL-be fordít. Ez a
// szokásos helye a beágyazott adatoknak: a DLL szerkezete teljesen normális
// (nincs a fájl végére fűzött idegen blokk), ezért a vírusirtók heurisztikája
// sem jelez.
//
// Linuxon (fejlesztés) nincs erőforrás, ezért ott a .so végén van a blokk,
// utána a blokk mérete (uint64) - a formátum belül ugyanaz.
const unsigned char* gBlockBase = nullptr;
size_t gBlockSize = 0;

bool parseBlock(const unsigned char* base, size_t size) {
  if (!base || size < sizeof(PackFooter)) return false;
  const PackFooter* footer = reinterpret_cast<const PackFooter*>(base);
  for (int i = 0; i < 8; ++i)
    if (footer->magic[i] != VP_CARDS_PACK_MAGIC[i]) return false;
  if (footer->version != VP_CARDS_DLL_VERSION) return false;
  if (footer->count == 0 || footer->count > 512) return false;
  if (footer->tableOffset < sizeof(PackFooter) ||
      footer->tableOffset > size)
    return false;
  if (footer->tableOffset + footer->count * sizeof(PackEntry) > size)
    return false;
  gEntries = reinterpret_cast<const PackEntry*>(base + footer->tableOffset);
  gCount = footer->count;
  gBlockBase = base;
  gBlockSize = size;
  return true;
}

bool openSelf() {
#ifdef _WIN32
  HMODULE self = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&openSelf), &self))
    return false;
  // Az erőforrás a modul saját címterében van - fájlt sem kell nyitni.
  HRSRC res = FindResourceW(self, MAKEINTRESOURCEW(VP_CARDS_PACK_RESOURCE),
                            MAKEINTRESOURCEW(10) /* RT_RCDATA */);
  if (!res) return false;
  const DWORD size = SizeofResource(self, res);
  if (size < sizeof(PackFooter)) return false;
  HGLOBAL handle = LoadResource(self, res);
  if (!handle) return false;
  const void* data = LockResource(handle);
  if (!data) return false;
  return parseBlock(static_cast<const unsigned char*>(data),
                    static_cast<size_t>(size));
#else
  Dl_info info;
  if (!dladdr(reinterpret_cast<void*>(&openSelf), &info) || !info.dli_fname)
    return false;
  FILE* f = std::fopen(info.dli_fname, "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  long sz = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (sz <= 0 || sz > (64L << 20)) {
    std::fclose(f);
    return false;
  }
  unsigned char* buffer = new unsigned char[static_cast<size_t>(sz)];
  size_t got = std::fread(buffer, 1, static_cast<size_t>(sz), f);
  std::fclose(f);                       // azonnal bezárjuk
  if (got != static_cast<size_t>(sz)) {
    delete[] buffer;
    return false;
  }
  if (static_cast<size_t>(sz) < sizeof(PackFooter) + sizeof(uint64_t)) {
    delete[] buffer;
    return false;
  }
  uint64_t blockSize = 0;
  for (int i = 0; i < 8; ++i)
    blockSize |= static_cast<uint64_t>(buffer[sz - 8 + i]) << (8 * i);
  if (blockSize == 0 || blockSize > static_cast<uint64_t>(sz) - 8) {
    delete[] buffer;
    return false;
  }
  const unsigned char* base = buffer + (static_cast<size_t>(sz) - 8) -
                              static_cast<size_t>(blockSize);
  if (!parseBlock(base, static_cast<size_t>(blockSize))) {
    delete[] buffer;
    return false;
  }
  return true;
#endif
}

// A csomag beolvasása egyszer, az első kéréskor.
bool ensureLoaded() {
  static int state = 0;   // 0 = még nem próbáltuk, 1 = siker, -1 = hiba
  if (state == 0) state = openSelf() ? 1 : -1;
  return state == 1;
}

}  // namespace

extern "C" {

int VP_CARDS_CALL vp_cards_version(void) {
  return VP_CARDS_DLL_VERSION;
}

int VP_CARDS_CALL vp_cards_count(void) {
  if (!ensureLoaded()) return 0;
  return static_cast<int>(gCount);
}

int VP_CARDS_CALL vp_cards_index(int i, VpCardEntry* out) {
  if (!out || !ensureLoaded() || i < 0 || i >= static_cast<int>(gCount))
    return -1;
  const PackEntry& e = gEntries[i];
  int k = 0;
  for (; k < 31 && e.name[k]; ++k) out->name[k] = e.name[k];
  out->name[k] = 0;
  out->size = e.size;
  return 0;
}

int VP_CARDS_CALL vp_cards_read(int i, const unsigned char** data,
                               unsigned int* size) {
  if (!data || !size || !ensureLoaded() || i < 0 ||
      i >= static_cast<int>(gCount))
    return -1;
  const PackEntry& e = gEntries[i];
  if (static_cast<size_t>(e.offset) + e.size > gBlockSize) return -1;
  *data = gBlockBase + e.offset;
  *size = e.size;
  return 0;
}

}  // extern "C"
