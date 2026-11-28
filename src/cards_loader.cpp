#include "cards_loader.h"

#include <cstdio>
#include <cstring>

#include "platform.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace vp {

namespace {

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
    // a szükséges függvények
    auto versionFn = reinterpret_cast<int (*)()>(
#ifdef _WIN32
        GetProcAddress(static_cast<HMODULE>(handle), VP_CARDS_FN_VERSION));
#else
        dlsym(handle, VP_CARDS_FN_VERSION));
#endif
    auto countFn = reinterpret_cast<int (*)()>(
#ifdef _WIN32
        GetProcAddress(static_cast<HMODULE>(handle), VP_CARDS_FN_COUNT));
#else
        dlsym(handle, VP_CARDS_FN_COUNT));
#endif
    auto indexFn = reinterpret_cast<int (*)(int, VpCardEntry*)>(
#ifdef _WIN32
        GetProcAddress(static_cast<HMODULE>(handle), VP_CARDS_FN_INDEX));
#else
        dlsym(handle, VP_CARDS_FN_INDEX));
#endif
    auto readFn = reinterpret_cast<int (*)(int, const unsigned char**,
                                           unsigned int*)>(
#ifdef _WIN32
        GetProcAddress(static_cast<HMODULE>(handle), VP_CARDS_FN_READ));
#else
        dlsym(handle, VP_CARDS_FN_READ));
#endif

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
