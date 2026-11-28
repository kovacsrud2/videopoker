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
#include "cards_dll.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdio>
#include <dlfcn.h>
#endif

namespace {

// A csomag leírója a DLL fájl végén (a fájl utolsó 24 bájtja).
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

const unsigned char* gFileBase = nullptr;   // a mappelt DLL fájl eleje
size_t gFileSize = 0;
const PackEntry* gEntries = nullptr;
uint32_t gCount = 0;

// A DLL saját fájljának megkeresése és memóriába mappelése.
bool openSelf() {
#ifdef _WIN32
  HMODULE self = nullptr;
  // A saját modulunk címéről kérjük le a fájl nevét.
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&openSelf), &self))
    return false;
  wchar_t path[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(self, path,
                               static_cast<DWORD>(sizeof(path) / sizeof(path[0])));
  if (n == 0 || n >= sizeof(path) / sizeof(path[0])) return false;

  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size;
  if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0) {
    CloseHandle(file);
    return false;
  }
  HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
  if (!map) {
    CloseHandle(file);
    return false;
  }
  void* view = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0);
  CloseHandle(map);
  CloseHandle(file);
  if (!view) return false;
  gFileBase = static_cast<const unsigned char*>(view);
  gFileSize = static_cast<size_t>(size.QuadPart);
#else
  Dl_info info;
  if (!dladdr(reinterpret_cast<void*>(&openSelf), &info) || !info.dli_fname)
    return false;
  FILE* f = std::fopen(info.dli_fname, "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  long sz = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (sz <= 0) {
    std::fclose(f);
    return false;
  }
  static unsigned char* buffer = nullptr;   // a modul élettartamáig él
  buffer = new unsigned char[static_cast<size_t>(sz)];
  size_t got = std::fread(buffer, 1, static_cast<size_t>(sz), f);
  std::fclose(f);
  if (got != static_cast<size_t>(sz)) {
    delete[] buffer;
    buffer = nullptr;
    return false;
  }
  gFileBase = buffer;
  gFileSize = static_cast<size_t>(sz);
#endif

  if (gFileSize < sizeof(PackFooter)) return false;
  const PackFooter* footer = reinterpret_cast<const PackFooter*>(
      gFileBase + gFileSize - sizeof(PackFooter));
  for (int i = 0; i < 8; ++i)
    if (footer->magic[i] != VP_CARDS_PACK_MAGIC[i]) return false;
  if (footer->version != VP_CARDS_DLL_VERSION) return false;
  if (footer->tableOffset > gFileSize) return false;
  if (footer->count > 512) return false;
  if (footer->tableOffset + footer->count * sizeof(PackEntry) > gFileSize)
    return false;
  gEntries = reinterpret_cast<const PackEntry*>(gFileBase + footer->tableOffset);
  gCount = footer->count;
  return gCount > 0;
}

// A csomag beolvasása egyszer, az első kéréskor.
bool ensureLoaded() {
  static int state = 0;   // 0 = még nem próbáltuk, 1 = siker, -1 = hiba
  if (state == 0) state = openSelf() ? 1 : -1;
  return state == 1;
}

}  // namespace

extern "C" {

VP_CARDS_EXPORT int VP_CARDS_CALL vp_cards_version(void) {
  return VP_CARDS_DLL_VERSION;
}

VP_CARDS_EXPORT int VP_CARDS_CALL vp_cards_count(void) {
  if (!ensureLoaded()) return 0;
  return static_cast<int>(gCount);
}

VP_CARDS_EXPORT int VP_CARDS_CALL vp_cards_index(int i, VpCardEntry* out) {
  if (!out || !ensureLoaded() || i < 0 || i >= static_cast<int>(gCount))
    return -1;
  const PackEntry& e = gEntries[i];
  int k = 0;
  for (; k < 31 && e.name[k]; ++k) out->name[k] = e.name[k];
  out->name[k] = 0;
  out->size = e.size;
  return 0;
}

VP_CARDS_EXPORT int VP_CARDS_CALL vp_cards_read(int i,
                                                const unsigned char** data,
                                                unsigned int* size) {
  if (!data || !size || !ensureLoaded() || i < 0 ||
      i >= static_cast<int>(gCount))
    return -1;
  const PackEntry& e = gEntries[i];
  if (static_cast<size_t>(e.offset) + e.size > gFileSize) return -1;
  *data = gFileBase + e.offset;
  *size = e.size;
  return 0;
}

}  // extern "C"
