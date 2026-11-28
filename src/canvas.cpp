#include "canvas.h"

#include <algorithm>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstring>

namespace vp {

void Canvas::resize(int w, int h) {
  width = w;
  height = h;
  px.assign(static_cast<size_t>(w) * h, 0);
}

void Canvas::clear(Color c) { std::fill(px.begin(), px.end(), c); }

void Canvas::setClip(const Rect& r, int radius) {
  clipActive_ = true;
  clipRect_ = r;
  clipRadius_ = radius;
}

void Canvas::clearClip() { clipActive_ = false; }

static bool insideRoundRect(const Rect& r, int radius, int x, int y) {
  if (!r.contains(x, y)) return false;
  const double rad = std::min<double>(radius, std::min(r.w, r.h) / 2.0);
  if (rad <= 0) return true;
  const double cx = r.x + r.w / 2.0, cy = r.y + r.h / 2.0;
  const double hw = r.w / 2.0 - rad, hh = r.h / 2.0 - rad;
  double qx = std::abs(x + 0.5 - cx) - hw;
  double qy = std::abs(y + 0.5 - cy) - hh;
  double ax = std::max(qx, 0.0), ay = std::max(qy, 0.0);
  return ax * ax + ay * ay <= rad * rad + 0.75;
}

void Canvas::put(int x, int y, Color c) {
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  if (clipActive_ && !insideRoundRect(clipRect_, clipRadius_, x, y)) return;
  px[static_cast<size_t>(y) * width + x] = c;
}

void Canvas::blendPut(int x, int y, Color c, int alpha) {
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  if (alpha <= 0) return;
  if (clipActive_ && !insideRoundRect(clipRect_, clipRadius_, x, y)) return;
  if (alpha >= 255) {
    px[static_cast<size_t>(y) * width + x] = c;
    return;
  }
  uint32_t& d = px[static_cast<size_t>(y) * width + x];
  int a = alpha;
  int inv = 255 - a;
  int dr = static_cast<int>((d >> 16) & 0xff);
  int dg = static_cast<int>((d >> 8) & 0xff);
  int db = static_cast<int>(d & 0xff);
  int sr = static_cast<int>((c >> 16) & 0xff);
  int sg = static_cast<int>((c >> 8) & 0xff);
  int sb = static_cast<int>(c & 0xff);
  int r = (sr * a + dr * inv) / 255;
  int g = (sg * a + dg * inv) / 255;
  int b = (sb * a + db * inv) / 255;
  d = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) |
      static_cast<uint32_t>(b);
}

void Canvas::fillRect(const Rect& r, Color c) { fillRect(r.x, r.y, r.w, r.h, c); }

void Canvas::fillRect(int x, int y, int w, int h, Color c) {
  int x0 = std::max(0, x), y0 = std::max(0, y);
  int x1 = std::min(width, x + w), y1 = std::min(height, y + h);
  if (x0 >= x1 || y0 >= y1) return;
  if (clipActive_) {
    for (int yy = y0; yy < y1; ++yy)
      for (int xx = x0; xx < x1; ++xx) blendPut(xx, yy, c, 255);
    return;
  }
  for (int yy = y0; yy < y1; ++yy) {
    uint32_t* row = &px[static_cast<size_t>(yy) * width];
    std::fill(row + x0, row + x1, c);
  }
}

void Canvas::fillRectBlend(int x, int y, int w, int h, Color c, int alpha) {
  if (alpha <= 0) return;
  if (alpha >= 255) {
    fillRect(x, y, w, h, c);
    return;
  }
  int x0 = std::max(0, x), y0 = std::max(0, y);
  int x1 = std::min(width, x + w), y1 = std::min(height, y + h);
  for (int yy = y0; yy < y1; ++yy)
    for (int xx = x0; xx < x1; ++xx) blendPut(xx, yy, c, alpha);
}

void Canvas::fillRoundRect(const Rect& r, int radius, Color c) {
  fillRoundRectBlend(r, radius, c, 255);
}

void Canvas::fillRoundRectBlend(const Rect& r, int radius, Color c, int alpha) {
  if (r.w <= 0 || r.h <= 0) return;
  const double rad = std::min<double>(radius, std::min(r.w, r.h) / 2.0);
  const double hw = r.w / 2.0, hh = r.h / 2.0;
  const double cx = r.x + hw, cy = r.y + hh;
  int x0 = std::max(0, r.x), x1 = std::min(width, r.x + r.w);
  int y0 = std::max(0, r.y), y1 = std::min(height, r.y + r.h);
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      double qx = std::abs(x + 0.5 - cx) - (hw - rad);
      double qy = std::abs(y + 0.5 - cy) - (hh - rad);
      double ax = std::max(qx, 0.0), ay = std::max(qy, 0.0);
      double d = std::sqrt(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.0) - rad;
      double cov = 0.5 - d;
      if (cov <= 0) continue;
      if (cov > 1) cov = 1;
      blendPut(x, y, c, static_cast<int>(cov * alpha));
    }
  }
}

void Canvas::strokeRoundRect(const Rect& r, int radius, Color c, int thickness) {
  if (r.w <= 0 || r.h <= 0) return;
  const double rad = std::min<double>(radius, std::min(r.w, r.h) / 2.0);
  const double hw = r.w / 2.0, hh = r.h / 2.0;
  const double cx = r.x + hw, cy = r.y + hh;
  const double half = std::max(0.5, thickness / 2.0);
  int x0 = std::max(0, r.x - 1), x1 = std::min(width, r.x + r.w + 1);
  int y0 = std::max(0, r.y - 1), y1 = std::min(height, r.y + r.h + 1);
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      double qx = std::abs(x + 0.5 - cx) - (hw - rad);
      double qy = std::abs(y + 0.5 - cy) - (hh - rad);
      double ax = std::max(qx, 0.0), ay = std::max(qy, 0.0);
      double d = std::sqrt(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.0) - rad;
      double cov = std::min(1.0, half + 0.5 - std::abs(d));
      if (cov <= 0) continue;
      blendPut(x, y, c, static_cast<int>(cov * 255));
    }
  }
}

void Canvas::fillCircle(int cx, int cy, int radius, Color c) {
  fillCircleBlend(cx, cy, radius, c, 255);
}

void Canvas::fillCircleBlend(int cx, int cy, int radius, Color c, int alpha) {
  if (radius <= 0) return;
  for (int y = -radius; y <= radius; ++y) {
    int span = static_cast<int>(std::sqrt(static_cast<double>(radius * radius - y * y)));
    for (int x = -span; x <= span; ++x) blendPut(cx + x, cy + y, c, alpha);
  }
}

void Canvas::fillCircleAA(int cx, int cy, double radius, Color c) {
  int r = static_cast<int>(std::ceil(radius)) + 1;
  for (int y = -r; y <= r; ++y) {
    for (int x = -r; x <= r; ++x) {
      double d = std::sqrt(static_cast<double>(x * x + y * y));
      double cov = radius - d + 0.5;
      if (cov <= 0) continue;
      int a = static_cast<int>(std::min(1.0, cov) * 255);
      blendPut(cx + x, cy + y, c, a);
    }
  }
}

void Canvas::fillRectAA(double x, double y, double w, double h, Color c) {
  int x0 = static_cast<int>(std::floor(x));
  int y0 = static_cast<int>(std::floor(y));
  int x1 = static_cast<int>(std::ceil(x + w));
  int y1 = static_cast<int>(std::ceil(y + h));
  for (int yy = y0; yy < y1; ++yy) {
    double covY = std::min(static_cast<double>(yy + 1), y + h) - std::max(static_cast<double>(yy), y);
    if (covY <= 0) continue;
    for (int xx = x0; xx < x1; ++xx) {
      double covX = std::min(static_cast<double>(xx + 1), x + w) - std::max(static_cast<double>(xx), x);
      if (covX <= 0) continue;
      int a = static_cast<int>(covX * covY * 255);
      blendPut(xx, yy, c, std::min(255, a));
    }
  }
}

void Canvas::verticalGradient3(const Rect& r, Color top, Color mid, Color bottom) {
  if (r.h <= 0) return;
  for (int y = 0; y < r.h; ++y) {
    double t = r.h > 1 ? static_cast<double>(y) / (r.h - 1) : 0.0;
    Color c = t < 0.5 ? blendColor(top, mid, t * 2.0)
                      : blendColor(mid, bottom, (t - 0.5) * 2.0);
    fillRect(r.x, r.y + y, r.w, 1, c);
  }
}

void Canvas::verticalGradient(const Rect& r, Color top, Color bottom) {
  if (r.h <= 0) return;
  for (int y = 0; y < r.h; ++y) {
    double t = r.h > 1 ? static_cast<double>(y) / (r.h - 1) : 0.0;
    Color c = blendColor(top, bottom, t);
    fillRect(r.x, r.y + y, r.w, 1, c);
  }
}

void Canvas::radialGlow(int cx, int cy, int radius, Color c, int maxAlpha) {
  int r2 = radius * radius;
  int x0 = std::max(0, cx - radius), x1 = std::min(width, cx + radius);
  int y0 = std::max(0, cy - radius), y1 = std::min(height, cy + radius);
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      int dx = x - cx, dy = y - cy;
      int d2 = dx * dx + dy * dy;
      if (d2 >= r2) continue;
      double t = 1.0 - std::sqrt(static_cast<double>(d2)) / radius;
      int a = static_cast<int>(t * t * maxAlpha);
      blendPut(x, y, c, a);
    }
  }
}

void Canvas::drawImage(const Image& img, int x, int y) {
  drawImageScaled(img, x, y, img.width, img.height);
}

void Canvas::drawImageAlpha(const Image& img, int x, int y) {
  if (img.width <= 0 || img.height <= 0) return;
  for (int yy = 0; yy < img.height; ++yy) {
    int dy = y + yy;
    if (dy < 0 || dy >= height) continue;
    for (int xx = 0; xx < img.width; ++xx) {
      int dx = x + xx;
      if (dx < 0 || dx >= width) continue;
      const unsigned char* s =
          &img.bgrx[(static_cast<size_t>(yy) * img.width + xx) * 4];
      int a = s[3];
      if (a == 0) continue;
      Color c = (static_cast<uint32_t>(s[2]) << 16) |
                (static_cast<uint32_t>(s[1]) << 8) | s[0];
      blendPut(dx, dy, c, a);
    }
  }
}

void Canvas::drawImageScaled(const Image& img, int x, int y, int w, int h) {
  if (w <= 0 || h <= 0 || img.width <= 0 || img.height <= 0) return;
  for (int yy = 0; yy < h; ++yy) {
    int dy = y + yy;
    if (dy < 0 || dy >= height) continue;
    int sy = yy * img.height / h;
    const unsigned char* srow =
        &img.bgrx[static_cast<size_t>(sy) * img.width * 4];
    if (w == img.width && x >= 0 && x + w <= width) {
      uint32_t* drow = &px[static_cast<size_t>(dy) * width + x];
      for (int xx = 0; xx < w; ++xx) {
        const unsigned char* s = srow + xx * 4;
        drow[xx] = (static_cast<uint32_t>(s[2]) << 16) |
                   (static_cast<uint32_t>(s[1]) << 8) | s[0];
      }
      continue;
    }
    for (int xx = 0; xx < w; ++xx) {
      int dx = x + xx;
      if (dx < 0 || dx >= width) continue;
      int sx = xx * img.width / w;
      const unsigned char* s = srow + sx * 4;
      px[static_cast<size_t>(dy) * width + dx] =
          (static_cast<uint32_t>(s[2]) << 16) |
          (static_cast<uint32_t>(s[1]) << 8) | s[0];
    }
  }
}

// --- szöveg -----------------------------------------------------------------

static const FontGlyph* findGlyph(const BitmapFont& f, uint32_t cp) {
  // lineáris keresés: kicsi tábla, gyorsítótárral
  static int lastFontSize = -1;
  static int lastIndex = 0;
  static uint32_t lastCp = 0xFFFFFFFF;
  if (lastFontSize != f.lineHeight) {
    lastFontSize = f.lineHeight;
    lastCp = 0xFFFFFFFF;
  }
  if (lastCp == cp && lastIndex < f.glyphCount) return &f.glyphs[lastIndex];
  int lo = 0, hi = f.glyphCount - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.glyphs[mid].codepoint == cp) {
      lastIndex = mid;
      lastCp = cp;
      return &f.glyphs[mid];
    }
    if (f.glyphs[mid].codepoint < cp)
      lo = mid + 1;
    else
      hi = mid - 1;
  }
  return nullptr;
}

static uint32_t utf8Next(const std::string& s, size_t& i) {
  unsigned char c = static_cast<unsigned char>(s[i]);
  if (c < 0x80) {
    ++i;
    return c;
  }
  if ((c >> 5) == 0x6 && i + 1 < s.size()) {
    uint32_t cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
    i += 2;
    return cp;
  }
  if ((c >> 4) == 0xE && i + 2 < s.size()) {
    uint32_t cp = ((c & 0x0Fu) << 12) |
                  ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) |
                  (static_cast<unsigned char>(s[i + 2]) & 0x3Fu);
    i += 3;
    return cp;
  }
  if ((c >> 3) == 0x1E && i + 3 < s.size()) {
    uint32_t cp = ((c & 0x07u) << 18) |
                  ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 12) |
                  ((static_cast<unsigned char>(s[i + 2]) & 0x3Fu) << 6) |
                  (static_cast<unsigned char>(s[i + 3]) & 0x3Fu);
    i += 4;
    return cp;
  }
  ++i;
  return '?';
}

int Canvas::textWidth(const BitmapFont& f, const std::string& text, int tracking) const {
  int w = 0;
  size_t i = 0;
  while (i < text.size()) {
    uint32_t cp = utf8Next(text, i);
    const FontGlyph* g = findGlyph(f, cp);
    w += (g ? g->advance : f.lineHeight / 2) + tracking;
  }
  if (!text.empty()) w -= tracking;
  return w;
}

void Canvas::drawText(const BitmapFont& f, int x, int y, const std::string& text,
                      Color c, int tracking) {
  drawTextBlend(f, x, y, text, c, 255, tracking);
}

void Canvas::drawTextBlend(const BitmapFont& f, int x, int y,
                           const std::string& text, Color c, int alpha,
                           int tracking) {
  int penX = x;
  // y = a sor felső éle (nem baseline)
  int baseY = y + f.lineHeight;
  size_t i = 0;
  while (i < text.size()) {
    uint32_t cp = utf8Next(text, i);
    const FontGlyph* g = findGlyph(f, cp);
    if (!g) {
      penX += f.lineHeight / 2 + tracking;
      continue;
    }
    if (g->width > 0 && g->height > 0) {
      int gx = penX + g->xoff;
      int gy = baseY + g->yoff;
      for (int row = 0; row < g->height; ++row) {
        const unsigned char* src = f.data + g->dataOffset +
                                   static_cast<size_t>(row) * g->width;
        for (int col = 0; col < g->width; ++col) {
          int a = src[col];
          if (a == 0) continue;
          blendPut(gx + col, gy + row, c, a * alpha / 255);
        }
      }
    }
    penX += g->advance + tracking;
  }
}

void Canvas::drawTextCentered(const BitmapFont& f, const Rect& r,
                              const std::string& text, Color c, int tracking) {
  int w = textWidth(f, text, tracking);
  drawText(f, r.x + (r.w - w) / 2, r.y + (r.h - f.lineHeight) / 2, text, c, tracking);
}

void Canvas::drawTextRight(const BitmapFont& f, int rightX, int y,
                           const std::string& text, Color c, int tracking) {
  int w = textWidth(f, text, tracking);
  drawText(f, rightX - w, y, text, c, tracking);
}

}  // namespace vp
