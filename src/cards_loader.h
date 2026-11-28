// A kártyaképek forrása: a videopoker_cards.dll (elsődleges) vagy a cards/
// mappa (tartalék, fejlesztés közben).
//
// A DLL-t futásidőben töltjük be (nem linkelünk ellene), így a játék akkor is
// elindul, ha a DLL hiányzik - ilyenkor a cards/ mappát használja, és a hiba
// csak akkor jelentkezik, ha az sem található.
#ifndef VIDEOPOKER_CARDS_LOADER_H
#define VIDEOPOKER_CARDS_LOADER_H

#include <string>
#include <vector>

#include "cards_dll.h"

namespace vp {

class CardsModule {
 public:
  CardsModule() = default;
  ~CardsModule();
  CardsModule(const CardsModule&) = delete;
  CardsModule& operator=(const CardsModule&) = delete;

  // Megkeresi és betölti a DLL-t az exe mellett (majd a szokásos helyeken).
  // dirHint: a futtatható fájl mappája (opcionális).
  // moduleName: ha meg van adva, csak ezt a fájlnevet keresi (tesztekhez).
  bool load(const std::string& dirHint = std::string(),
            const std::string& moduleName = std::string());
  void unload();

  bool isLoaded() const { return handle_ != nullptr; }
  int count() const { return count_; }
  const std::string& path() const { return path_; }
  const std::string& error() const { return error_; }

  // Az i. kép neve és a PNG bájtjai (a DLL élettartamáig érvényesek).
  bool entry(int i, std::string& name, const unsigned char*& data,
             unsigned int& size) const;

  // Név szerinti keresés (pl. "ace_of_spades.png").
  int find(const std::string& name) const;

 private:
  void* handle_ = nullptr;
  int count_ = 0;
  std::string path_;
  std::string error_;
  // a DLL függvényei
  int (*versionFn_)() = nullptr;
  int (*countFn_)() = nullptr;
  int (*indexFn_)(int, VpCardEntry*) = nullptr;
  int (*readFn_)(int, const unsigned char**, unsigned int*) = nullptr;
};

}  // namespace vp

#endif  // VIDEOPOKER_CARDS_LOADER_H
