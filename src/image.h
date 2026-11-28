// Egyszerű PNG beolvasó + kép-tároló.
// Külső függőség nélkül: saját inflate (RFC 1951) és PNG-dekódolás
// (8 bites RGB / RGBA, nem átlapolt). Az X11-hez a képeket RGB-re alakítjuk.
#ifndef VIDEOPOKER_IMAGE_H
#define VIDEOPOKER_IMAGE_H

#include <cstdint>
#include <string>
#include <vector>

namespace vp {

// zlib/deflate kicsomagolás. Visszaadja a nyers (szűrt) bájtokat.
bool zlibInflate(const unsigned char* data, size_t size,
                 std::vector<unsigned char>& out);

// Beolvas egy PNG fájlt, és 32 bites XRGB pixelekké alakítja.
// A kimenet mérete width*height*4 bájt (BGRX sorrend X11 Imagehez).
class Image {
 public:
  int width = 0;
  int height = 0;
  bool hasAlpha = false;            // az eredeti PNG-nek van alfa-csatornája
  std::vector<unsigned char> bgrx;  // width*height*4

  bool loadPng(const std::string& path);
  // PNG dekódolása memóriából (a kártyaképek beágyazott DLL-ből is jöhetnek).
  bool decodePng(const std::vector<unsigned char>& data);
  // X11 ZPixmap esetén 0x00RRGGBB a pixel; XImage 32bpp little-endian
  // memóriában B,G,R,0 sorrendet jelent.
  uint32_t pixelAt(int x, int y) const;
  // Skálázott kép egy másik Image-be (bilineáris).
  static void resize(const Image& src, Image& dst, int w, int h);
};

}  // namespace vp

#endif  // VIDEOPOKER_IMAGE_H
