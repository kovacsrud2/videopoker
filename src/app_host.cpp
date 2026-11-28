#include "app_host.h"

#include "platform.h"

namespace vp {

bool AppHost::init() {
  // 1) A kártyaképek elsődleges forrása a videopoker_cards.dll az exe mellett.
  //    Így nem kell cards/ mappát másolni, és a mappa-keresés sem törékeny.
  bool haveModule = cardsModule_.load(exeDir());
  if (haveModule && !assets_.loadFromModule(cardsModule_)) {
    // a DLL megvan, de a képek nem dekódolhatók benne: inkább próbáljuk a mappát
    haveModule = false;
  }
  if (!haveModule) {
    // 2) Tartalék: cards/ mappa (fejlesztés közben ez a kényelmes út).
    cardsDir_ = locateCardsDir();
    if (cardsDir_.empty()) {
      error_ = cardsModule_.isLoaded()
                   ? cardsModule_.error()
                   : "A videopoker_cards.dll nem található az exe mellett, és a "
                     "cards/ mappa sincs meg. Másold a videopoker_cards.dll-t a "
                     "futtatható fájl mellé.";
      return false;
    }
    assets_.load(cardsDir_);
    if (!assets_.loaded) {
      error_ = assets_.error.empty() ? "A kártyaképek nem tölthetők be."
                                     : assets_.error;
      return false;
    }
  }
  savePath_ = defaultSavePath();
  canvas_.resize(1280, 820);
  app_.init(&assets_, savePath_);
  app_.resize(1280, 820);

  // Ha van félbeszakított játék, ott folytatjuk, ahol a játékos abbahagyta.
  resumed_ = app_.loadSession();
  return true;
}

void AppHost::setSize(int w, int h) {
  if (w <= 0 || h <= 0) return;
  if (canvas_.width == w && canvas_.height == h) return;
  canvas_.resize(w, h);
  app_.resize(w, h);
}

void AppHost::renderFrame() {
  app_.render(canvas_);
}

void AppHost::onKey(const KeyEvent& ev) {
  unsigned long ks = 0;
  std::string text;
  switch (ev.key) {
    case Key::Escape: ks = keysym::kEscape; break;
    case Key::Enter: ks = keysym::kReturn; break;
    case Key::Backspace: ks = keysym::kBackSpace; break;
    case Key::Delete: ks = 0xffff; break;
    case Key::Tab: ks = ' '; break;  // a Tabot szóközként kezeljük
    case Key::Space: ks = ' '; break;
    case Key::Left: ks = 0xff51; break;
    case Key::Right: ks = 0xff53; break;
    case Key::Home: ks = 0xff50; break;
    case Key::End: ks = 0xff57; break;
    case Key::Char:
      text = ev.text;
      if (ev.ch > 0 && ev.ch < 0x80) {
        ks = static_cast<unsigned long>(ev.ch);
        if (ev.ch >= 'A' && ev.ch <= 'Z') ks += 32;  // 'A' -> 'a'
      }
      break;
    case Key::Unknown:
    default: break;
  }
  app_.onKey(ks, text, ev.ctrl);
}

}  // namespace vp
