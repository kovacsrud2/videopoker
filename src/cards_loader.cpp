#include "cards_loader.h"

#include <cstdio>
#include <cstring>

#include "cards_dll.h"
#include "platform.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace vp {

namespace {

// A csomag belső formátuma (ugyanaz, mint a DLL-ben - src/cards_dll.cpp):
//   [fejléc: magic "VPCDPACK", verzió, darabszám, tábla-eltolás, foglalt]
//   [bejegyzéstábla: 40 bájt/bejegyzés: név[32], eltolás, méret]
//   [PNG-k]
struct PackHeader {
  char magic[8];
  uint32_t version;
  uint32_t count;
  uint32_t tableOffset;
  uint32_t reserved;
};

struct PackEntryItem {
  char name[32];
  uint32_t offset;
  uint32_t size;
};

const char kPackMagic[8] = {'V', 'P', 'C', 'D', 'P', 'A', 'C', 'K'};

#ifndef _WIN32
// A tools/embed_cards.py által generált objektum jelképei (az exe-be linkelve).
extern "C" {
extern const unsigned char vp_embedded_cards[];
extern const unsigned long long vp_embedded_cards_size;
}
#endif

bool parsePack(const unsigned char* base, size_t size, int& count,
               const unsigned char*& table) {
  if (!base || size < sizeof(PackHeader)) return false;
  const PackHeader* h = reinterpret_cast<const PackHeader*>(base);
  if (std::memcmp(h->magic, kPackMagic, 8) != 0) return false;
  if (h->version != 1) return false;
  if (h->count == 0 || h->count > 512) return false;
  if (h->tableOffset < sizeof(PackHeader) || h->tableOffset > size) return false;
  if (h->tableOffset + h->count * sizeof(PackEntryItem) > size) return false;
  count = static_cast<int>(h->count);
  table = base + h->tableOffset;
  return true;
}

const char* kModuleNames[] = {
#ifdef _WIN32
    "videopoker_cards.dll",
#else
    "libvideopoker_cards.so",
    "videopoker_cards.dll",
#endif
};

std::string joinPath(const std::string& dir, const char* name) {
  if (dir.empty()) return std::string(name);
  char last = dir.back();
#ifdef _WIN32
  if (last == '\\' || last == '/') return dir + name;
  return dir + "\\" + name;
#else
  if (last == '/') return dir + name;
  return dir + "/" + name;
#endif
}

}  // namespace

#ifdef _WIN32
// A saját modul megkereséséhez egy fájlszintű függvény címét használjuk
// (tagfüggvény címét nem lehet LPCWSTR-ré alakítani).
void cardsLoaderAnchor() {}
#endif

bool EmbeddedCards::loadFromSelf() {
  found = false;
  count_ = 0;
#ifdef _WIN32
  HMODULE self = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&cardsLoaderAnchor),
                          &self))
    return false;
  HRSRC res = FindResourceW(self, MAKEINTRESOURCEW(VP_CARDS_PACK_RESOURCE),
                            MAKEINTRESOURCEW(10) /* RT_RCDATA */);
  if (!res) return false;
  const DWORD resSize = SizeofResource(self, res);
  if (resSize < sizeof(PackHeader)) return false;
  HGLOBAL handle = LoadResource(self, res);
  if (!handle) return false;
  const void* ptr = LockResource(handle);
  if (!ptr) return false;
  const unsigned char* base = static_cast<const unsigned char*>(ptr);
  const unsigned char* table = nullptr;
  const size_t blockLen = static_cast<size_t>(resSize);
  if (!parsePack(base, blockLen, count_, table)) return false;
  block_ = base;
  blockSize_ = blockLen;
#else
  // Linux/fejlesztés: a csomag az exe-be van LINKELVE (tools/embed_cards.py
  // által generált objektum, "vpcards" szekció), így nincs fájlolvasás.
  const unsigned char* base = vp_embedded_cards;
  const size_t blockLen = static_cast<size_t>(vp_embedded_cards_size);
  const unsigned char* table = nullptr;
  if (!parsePack(base, blockLen, count_, table)) return false;
  block_ = base;
  blockSize_ = blockLen;
#endif
  data = block_;
  size = blockSize_;
  found = count_ > 0;
  return found;
}

bool EmbeddedCards::entryName(int i, std::string& name) const {
  if (!found || i < 0 || i >= count_) return false;
  const unsigned char* table =
      block_ + reinterpret_cast<const PackHeader*>(block_)->tableOffset;
  const PackEntryItem* e =
      reinterpret_cast<const PackEntryItem*>(table) + i;
  name.assign(e->name, strnlen(e->name, sizeof(e->name)));
  return true;
}

bool EmbeddedCards::find(const std::string& name,
                         const unsigned char*& data,
                         unsigned int& size) const {
  if (!found) return false;
  const unsigned char* table =
      block_ + reinterpret_cast<const PackHeader*>(block_)->tableOffset;
  for (int i = 0; i < count_; ++i) {
    const PackEntryItem* e =
        reinterpret_cast<const PackEntryItem*>(table) + i;
    const size_t n = strnlen(e->name, sizeof(e->name));
    if (name.size() == n && std::memcmp(e->name, name.data(), n) == 0) {
      if (static_cast<size_t>(e->offset) + e->size > blockSize_) return false;
      data = block_ + e->offset;
      size = e->size;
      return true;
    }
  }
  return false;
}

CardsModule::~CardsModule() { unload(); }

void CardsModule::unload() {
#ifdef _WIN32
  if (handle_) FreeLibrary(static_cast<HMODULE>(handle_));
#else
  if (handle_) dlclose(handle_);
#endif
  handle_ = nullptr;
  count_ = 0;
  versionFn_ = nullptr;
  countFn_ = nullptr;
  indexFn_ = nullptr;
  readFn_ = nullptr;
}

bool CardsModule::load(const std::string& dirHint,
                       const std::string& moduleName) {
  unload();
  error_.clear();

  // Jelöltek: az exe mellett, a munkakönyvtárban, majd a fejlesztői helyeken.
  std::vector<std::string> names;
  if (!moduleName.empty()) {
    names.push_back(moduleName);
  } else {
    for (const char* name : kModuleNames) names.push_back(name);
  }
  std::vector<std::string> candidates;
  for (const std::string& name : names) {
    if (!dirHint.empty()) candidates.push_back(joinPath(dirHint, name.c_str()));
    candidates.push_back(name);                              // munkakönyvtár
    candidates.push_back(joinPath(exeDir(), name.c_str()));   // exe mellett
    candidates.push_back(joinPath(exeDir() + "/..", name.c_str()));
    candidates.push_back(joinPath(exeDir() + "/../dist", name.c_str()));
    candidates.push_back(joinPath("dist", name.c_str()));     // fejlesztés
    candidates.push_back(joinPath("build", name.c_str()));
  }

  for (const std::string& candidate : candidates) {
    if (!fileExists(candidate)) continue;
#ifdef _WIN32
    // A DLL saját fájlját keresi, ezért érdemes teljes útvonalat adni.
    HMODULE h = LoadLibraryW(utf8ToWide(candidate).c_str());
    if (!h) continue;
    void* handle = static_cast<void*>(h);
#else
    void* h = dlopen(candidate.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h) continue;
    void* handle = h;
#endif
    // A szükséges függvények. A MinGW a GetProcAddress-et FARPROC-ként
    // deklarálja, amit a g++ -Wextra -Wcast-function-type figyelmeztetéssel
    // jelöl, ha közvetlenül függvénytípusra castolunk. Ezért a mutatót először
    // void*-on keresztül vesszük át (az objektum-mutató <-> FARPROC átalakítás
    // nem vált ki figyelmeztetést), majd abból castolunk a valódi típusra.
    auto procAddress = [&](const char* name) -> void* {
#ifdef _WIN32
      return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle),
                                                   name));
#else
      return dlsym(handle, name);
#endif
    };
    auto versionFn =
        reinterpret_cast<int (*)()>(procAddress(VP_CARDS_FN_VERSION));
    auto countFn =
        reinterpret_cast<int (*)()>(procAddress(VP_CARDS_FN_COUNT));
    auto indexFn = reinterpret_cast<int (*)(int, VpCardEntry*)>(
        procAddress(VP_CARDS_FN_INDEX));
    auto readFn = reinterpret_cast<int (*)(int, const unsigned char**,
                                           unsigned int*)>(
        procAddress(VP_CARDS_FN_READ));

    if (!versionFn || !countFn || !indexFn || !readFn) {
#ifdef _WIN32
      FreeLibrary(static_cast<HMODULE>(handle));
#else
      dlclose(handle);
#endif
      continue;
    }
    if (versionFn() != VP_CARDS_DLL_VERSION) {
#ifdef _WIN32
      FreeLibrary(static_cast<HMODULE>(handle));
#else
      dlclose(handle);
#endif
      continue;
    }
    int n = countFn();
    if (n <= 0) {
#ifdef _WIN32
      FreeLibrary(static_cast<HMODULE>(handle));
#else
      dlclose(handle);
#endif
      continue;
    }

    handle_ = handle;
    versionFn_ = versionFn;
    countFn_ = countFn;
    indexFn_ = indexFn;
    readFn_ = readFn;
    count_ = n;
    path_ = candidate;
    return true;
  }

  error_ = "A videopoker_cards.dll nem található vagy sérült (az exe mellett kell lennie).";
  return false;
}

bool CardsModule::entry(int i, std::string& name, const unsigned char*& data,
                        unsigned int& size) const {
  if (!handle_ || i < 0 || i >= count_) return false;
  VpCardEntry e;
  if (indexFn_(i, &e) != 0) return false;
  name = e.name;
  const unsigned char* p = nullptr;
  unsigned int n = 0;
  if (readFn_(i, &p, &n) != 0) return false;
  data = p;
  size = n;
  return true;
}

int CardsModule::find(const std::string& name) const {
  if (!handle_) return -1;
  for (int i = 0; i < count_; ++i) {
    VpCardEntry e;
    if (indexFn_(i, &e) == 0 && name == e.name) return i;
  }
  return -1;
}

}  // namespace vp
