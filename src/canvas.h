// Szoftveres rajzoló vászon: 32 bites XRGB pixelek, saját primitívek,
// átlátszóság-kezelés és bitmap-font kiírás.
#ifndef VIDEOPOKER_CANVAS_H
#define VIDEOPOKER_CANVAS_H

#include <cstdint>
#include <string>
#include <vector>

#include "font.h"
#include "image.h"

namespace vp {

// Szín 0xRRGGBB formában
using Color = uint32_t;

inline Color rgb(int r, int g, int b) {
  return (static_cast<uint32_t>(r & 0xff) << 16) |
         (static_cast<uint32_t>(g & 0xff) << 8) | static_cast<uint32_t>(b & 0xff);
}
inline Color blendColor(Color a, Color b, double t) {
  auto ch = [&](int shift) {
    int ca = static_cast<int>((a >> shift) & 0xff);
    int cb = static_cast<int>((b >> shift) & 0xff);
    int v = static_cast<int>(ca + (cb - ca) * t + 0.5);
    return static_cast<uint32_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
  };
  return (ch(16) << 16) | (ch(8) << 8) | ch(0);
}
inline Color dimColor(Color c, double factor) {
  return blendColor(0x000000, c, factor);
}

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  bool contains(int px, int py) const {
    return px >= x && py >= y && px < x + w && py < y + h;
  }
  int cx() const { return x + w / 2; }
  int cy() const { return y + h / 2; }
};

struct Canvas {
  int width = 0;
  int height = 0;
  std::vector<uint32_t> px;

  bool clipActive_ = false;
  Rect clipRect_;
  int clipRadius_ = 0;

  void resize(int w, int h);
  void clear(Color c);

  // Lekerekített clip-terület (a sarkoknál átlátszó marad a háttér)
  void setClip(const Rect& r, int radius);
  void clearClip();
  bool isClipped() const { return clipActive_; }

  void put(int x, int y, Color c);
  void blendPut(int x, int y, Color c, int alpha);  // alpha 0..255
  void fillRect(const Rect& r, Color c);
  void fillRect(int x, int y, int w, int h, Color c);
  void fillRectBlend(int x, int y, int w, int h, Color c, int alpha);
  void fillRoundRect(const Rect& r, int radius, Color c);
  void fillRoundRectBlend(const Rect& r, int radius, Color c, int alpha);
  void strokeRoundRect(const Rect& r, int radius, Color c, int thickness = 2);
  void fillCircle(int cx, int cy, int radius, Color c);
  void fillCircleBlend(int cx, int cy, int radius, Color c, int alpha);
  void fillCircleAA(int cx, int cy, double radius, Color c);
  void fillRectAA(double x, double y, double w, double h, Color c);
  // Színátmenet (függőleges)
  void verticalGradient(const Rect& r, Color top, Color bottom);
  void verticalGradient3(const Rect& r, Color top, Color mid, Color bottom);
  void radialGlow(int cx, int cy, int radius, Color c, int maxAlpha);

  // Kép kirajzolása (opcionális méretezéssel, alfa-keveréssel)
  void drawImage(const Image& img, int x, int y);
  // Átlátszó PNG: az alfa=0 pixelek alatt a háttér marad (kerek sarkok)
  void drawImageAlpha(const Image& img, int x, int y);
  void drawImageScaled(const Image& img, int x, int y, int w, int h);

  // Szöveg
  int textWidth(const BitmapFont& f, const std::string& text, int tracking = 0) const;
  void drawText(const BitmapFont& f, int x, int y, const std::string& text, Color c,
                int tracking = 0);
  void drawTextBlend(const BitmapFont& f, int x, int y, const std::string& text,
                     Color c, int alpha, int tracking = 0);
  void drawTextCentered(const BitmapFont& f, const Rect& r, const std::string& text,
                        Color c, int tracking = 0);
  void drawTextRight(const BitmapFont& f, int rightX, int y, const std::string& text,
                     Color c, int tracking = 0);
};

}  // namespace vp

#endif  // VIDEOPOKER_CANVAS_H
