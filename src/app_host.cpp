#include "app_host.h"

#include "platform.h"

namespace vp {

bool AppHost::init() {
  // 1) A kártyaképek a saját exe-be vannak ágyazva (erőforrásként). Így a
  //    játékhoz egyetlen fájl kell, és nincs külön DLL, amit a vírusirtó
  //    karanténba tehetne.
  bool loaded = false;
  source_ = "beépített erőforrás";
  if (embeddedCards_.loadFromSelf() && assets_.loadFromEmbedded(embeddedCards_)) {
    loaded = true;
  }

  // 2) Külön kártyaképek DLL (ha valaki azt használja / régi telepítés).
  if (!loaded && cardsModule_.load(exeDir()) &&
      assets_.loadFromModule(cardsModule_)) {
    loaded = true;
    source_ = cardsModule_.path();
  }

  // 3) Tartalék: cards/ mappa (fejlesztés közben ez a kényelmes út).
  if (!loaded) {
    cardsDir_ = locateCardsDir();
    if (!cardsDir_.empty()) {
      assets_.load(cardsDir_);
      loaded = assets_.loaded;
      if (loaded) source_ = cardsDir_;
    }
  }

  if (!loaded) {
    error_ = assets_.error.empty()
                 ? "A kártyaképek nem tölthetők be: sem a programba ágyazott "
                   "képek, sem a cards/ mappa nem használható."
                 : assets_.error;
    return false;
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
