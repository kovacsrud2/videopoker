// Platformfüggetlen "gazdagép" réteg: a játék inicializálása, a frame
// kirajzolása egy pixel-pufferbe, és a natív billentyű-események leképezése
// a felület által értett billentyű formátumra.
//
// Ezt használja a Linux/X11 (main.cpp) és a Windows/GDI (win32_main.cpp)
// változat is, így a két platformon ugyanaz a viselkedés.
#ifndef VIDEOPOKER_APP_HOST_H
#define VIDEOPOKER_APP_HOST_H

#include <cstdint>
#include <string>

#include "canvas.h"
#include "cards_loader.h"
#include "game.h"
#include "ui.h"

namespace vp {

// A billentyű-események platformfüggetlen leírása.
enum class Key {
  Unknown = 0,
  Escape,
  Enter,
  Backspace,
  Delete,
  Tab,
  Space,
  Left,
  Right,
  Home,
  End,
  Char,  // nyomtatható karakter (a text mezőben UTF-8-ként)
};

struct KeyEvent {
  Key key = Key::Unknown;
  std::string text;  // csak Key::Char esetén, UTF-8
  char32_t ch = 0;   // csak Key::Char esetén
  bool ctrl = false;
  bool shift = false;
};

// A UI belső billentyű-kódjai (X11 KeySym konvenció; a Win32 réteg is
// erre képez, így az ui.cpp billentyűlogikája közös marad).
namespace keysym {
constexpr unsigned long kEscape = 0xff1b;
constexpr unsigned long kReturn = 0xff0d;
constexpr unsigned long kBackSpace = 0xff08;
}  // namespace keysym

class AppHost {
 public:
  // Betölti a kártyákat, beállítja a mentési helyet. Hiba esetén false,
  // a hibaüzenet a lastError()-ben.
  bool init();
  // Ablakméret beállítása (átméretezéskor is hívható).
  void setSize(int w, int h);
  // Egy frame kirajzolása a belső vászonra.
  void renderFrame();
  // A kirajzolt kép: 32bpp, 0x00RRGGBB pixelek, w*h méret.
  const Canvas& canvas() const { return canvas_; }
  int width() const { return canvas_.width; }
  int height() const { return canvas_.height; }

  void onMouseMove(int x, int y) { app_.onMouseMove(x, y); }
  void onMouseDown(int x, int y) { app_.onMouseDown(x, y); }
  void onMouseUp(int x, int y) { app_.onMouseUp(x, y); }
  void onKey(const KeyEvent& ev);
  void tick(double dt) { app_.tick(dt); }

  // Félbeszakított játék: visszaállítás indításkor, illetve mentés kilépéskor.
  bool resumeSession() { return app_.loadSession(); }
  void saveSession() { app_.saveSession(); }
  bool quitRequested() const { return app_.quitRequested(); }
  const std::string& lastError() const { return error_; }
  const std::string& cardsDir() const { return cardsDir_; }
  const std::string& savePath() const { return savePath_; }
  bool resumed() const { return resumed_; }
  // Honnan jöttek a kártyaképek (beépített erőforrás / DLL / mappa).
  const std::string& assetsSource() const { return source_; }
  App& app() { return app_; }
  Assets& assets() { return assets_; }

 private:
  App app_;
  Assets assets_;
  Canvas canvas_;
  std::string cardsDir_;
  std::string source_;
  EmbeddedCards embeddedCards_;   // az exe-be ágyazott kártyaképek (elsődleges)
  CardsModule cardsModule_;       // külön DLL (tartalék/másodlagos)
  std::string savePath_;
  std::string error_;
  bool resumed_ = false;
};

}  // namespace vp

#endif  // VIDEOPOKER_APP_HOST_H
