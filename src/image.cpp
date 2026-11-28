#include "image.h"

#include <cstring>

#include "platform.h"

namespace vp {

namespace {

// ---------------------------------------------------------------------------
// INFLATE (RFC 1951)
// ---------------------------------------------------------------------------

class BitReader {
 public:
  BitReader(const unsigned char* data, size_t size) : data_(data), size_(size) {}
  // n <= 16 bit (LSB first)
  bool bits(int n, unsigned& out) {
    while (bitCount_ < n) {
      if (pos_ >= size_) return false;
      bitBuf_ |= static_cast<unsigned>(data_[pos_++]) << bitCount_;
      bitCount_ += 8;
    }
    out = bitBuf_ & ((1u << n) - 1u);
    bitBuf_ >>= n;
    bitCount_ -= n;
    return true;
  }
  void alignToByte() {
    bitBuf_ = 0;
    bitCount_ = 0;
  }
  size_t pos() const { return pos_; }
  bool eof() const { return pos_ >= size_ && bitCount_ == 0; }

 private:
  const unsigned char* data_;
  size_t size_;
  size_t pos_ = 0;
  unsigned bitBuf_ = 0;
  int bitCount_ = 0;
};

// Huffman fa: egyszerű lineáris keresés (kicsi fájlok, egyszerű kód)
struct HuffTable {
  // code[i] bits hosszú kód -> symbol[i]
  std::vector<unsigned> code;
  std::vector<int> length;
  std::vector<int> symbol;

  // Kód hossza szerinti lookup: maxbits
  int maxBits = 0;

  void build(const unsigned char* lengths, int n) {
    code.assign(n, 0);
    length.assign(n, 0);
    symbol.clear();
    maxBits = 0;
    int blCount[16] = {0};
    for (int i = 0; i < n; ++i) {
      length[i] = lengths[i];
      if (lengths[i] > maxBits) maxBits = lengths[i];
      if (lengths[i] > 0) ++blCount[lengths[i]];
    }
    int nextCode[16] = {0};
    int c = 0;
    for (int bits = 1; bits <= 15; ++bits) {
      c = (c + blCount[bits - 1]) << 1;
      nextCode[bits] = c;
    }
    for (int i = 0; i < n; ++i) {
      int len = lengths[i];
      if (len > 0) {
        symbol.push_back(i);
        code.push_back(static_cast<unsigned>(nextCode[len]++));
        length.push_back(len);
      }
    }
    // a fenti három vektor párhuzamos: töröljük a felesleges kezdeti elemeket
    // (a length-et újraépítjük, hogy pontosan illeszkedjen)
  }
};

// Egyszerűbb, közvetlen dekóder: kód -> szimbólum térkép
struct Huffman {
  int count[16] = {0};
  std::vector<int> symbols;
  int maxBits = 0;

  void build(const unsigned char* lengths, int n) {
    for (int i = 0; i < 16; ++i) count[i] = 0;
    symbols.clear();
    maxBits = 0;
    for (int i = 0; i < n; ++i) ++count[lengths[i]];
    if (count[0] == n) return;  // üres fa
    count[0] = 0;
    for (int i = 1; i < 16; ++i)
      if (count[i] > 0 && i > maxBits) maxBits = i;
    int offsets[16] = {0};
    for (int i = 1; i < 15; ++i) offsets[i + 1] = offsets[i] + count[i];
    symbols.assign(static_cast<size_t>(offsets[15] + count[15]), 0);
    std::vector<int> off(offsets, offsets + 16);
    for (int i = 0; i < n; ++i) {
      if (lengths[i] != 0) {
        int idx = off[lengths[i]]++;
        if (idx < static_cast<int>(symbols.size())) symbols[static_cast<size_t>(idx)] = i;
      }
    }
  }

  bool decode(BitReader& br, int& sym) const {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
      unsigned b;
      if (!br.bits(1, b)) return false;
      code |= static_cast<int>(b);
      int c = count[len];
      if (code - first < c) {
        if (index + (code - first) >= static_cast<int>(symbols.size())) return false;
        sym = symbols[static_cast<size_t>(index + (code - first))];
        return true;
      }
      index += c;
      first = (first + c) << 1;
      code <<= 1;
    }
    return false;
  }
};

bool inflateBlockData(BitReader& br, std::vector<unsigned char>& out) {
  static const int kLenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,
                                   15, 17, 19, 23, 27, 31, 35, 43, 51,  59,
                                   67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                    2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int kDistBase[30] = {
      1,    2,    3,    4,    5,    7,     9,     13,    17,  25,
      33,   49,   65,   97,   129,  193,   257,   385,   513, 769,
      1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const int kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,
                                     4, 4, 5, 5, 6, 6, 7, 7,  8,  8,
                                     9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

  Huffman lit, dist;
  unsigned hlit, hdist, hclen;
  if (!br.bits(5, hlit) || !br.bits(5, hdist) || !br.bits(4, hclen))
    return false;
  int nlit = static_cast<int>(hlit) + 257;
  int ndist = static_cast<int>(hdist) + 1;
  int nclen = static_cast<int>(hclen) + 4;
  static const int kOrder[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                 11, 4,  12, 3, 13, 2, 14, 1, 15};
  unsigned char clen[19] = {0};
  for (int i = 0; i < nclen; ++i) {
    unsigned v;
    if (!br.bits(3, v)) return false;
    clen[kOrder[i]] = static_cast<unsigned char>(v);
  }
  Huffman clTable;
  clTable.build(clen, 19);
  if (clTable.maxBits == 0) return false;

  std::vector<unsigned char> lengths(static_cast<size_t>(nlit + ndist), 0);
  int i = 0;
  while (i < nlit + ndist) {
    int sym;
    if (!clTable.decode(br, sym)) return false;
    if (sym < 16) {
      lengths[static_cast<size_t>(i++)] = static_cast<unsigned char>(sym);
    } else if (sym == 16) {
      unsigned rep;
      if (i == 0 || !br.bits(2, rep)) return false;
      int prev = lengths[static_cast<size_t>(i - 1)];
      for (int k = 0; k < 3 + static_cast<int>(rep) && i < nlit + ndist; ++k)
        lengths[static_cast<size_t>(i++)] = static_cast<unsigned char>(prev);
    } else if (sym == 17) {
      unsigned rep;
      if (!br.bits(3, rep)) return false;
      for (int k = 0; k < 3 + static_cast<int>(rep) && i < nlit + ndist; ++k)
        lengths[static_cast<size_t>(i++)] = 0;
    } else if (sym == 18) {
      unsigned rep;
      if (!br.bits(7, rep)) return false;
      for (int k = 0; k < 11 + static_cast<int>(rep) && i < nlit + ndist; ++k)
        lengths[static_cast<size_t>(i++)] = 0;
    } else {
      return false;
    }
  }
  lit.build(lengths.data(), nlit);
  dist.build(lengths.data() + nlit, ndist);
  if (lit.maxBits == 0) return false;

  for (;;) {
    int sym;
    if (!lit.decode(br, sym)) return false;
    if (sym < 256) {
      out.push_back(static_cast<unsigned char>(sym));
    } else if (sym == 256) {
      return true;
    } else {
      int idx = sym - 257;
      if (idx < 0 || idx >= 29) return false;
      unsigned extra;
      if (!br.bits(kLenExtra[idx], extra)) return false;
      int length = kLenBase[idx] + static_cast<int>(extra);
      int dsym;
      if (!dist.decode(br, dsym)) return false;
      if (dsym < 0 || dsym >= 30) return false;
      unsigned dextra;
      if (!br.bits(kDistExtra[dsym], dextra)) return false;
      int distance = kDistBase[dsym] + static_cast<int>(dextra);
      if (distance <= 0 || static_cast<size_t>(distance) > out.size())
        return false;
      size_t start = out.size() - static_cast<size_t>(distance);
      for (int k = 0; k < length; ++k)
        out.push_back(out[start + static_cast<size_t>(k)]);
    }
  }
}

// ---------------------------------------------------------------------------
// byte helpers
// ---------------------------------------------------------------------------
uint32_t readBE32(const unsigned char* p) {
  return (static_cast<uint32_t>(p[0]) << 24) |
         (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

int paeth(int a, int b, int c) {
  int p = a + b - c;
  int pa = p > a ? p - a : a - p;
  int pb = p > b ? p - b : b - p;
  int pc = p > c ? p - c : c - p;
  if (pa <= pb && pa <= pc) return a;
  if (pb <= pc) return b;
  return c;
}

const int kSuitFilesUnused = 0;

}  // namespace

bool zlibInflate(const unsigned char* data, size_t size,
                 std::vector<unsigned char>& out) {
  if (size < 2) return false;
  // zlib header: CMF/FLG
  unsigned cmf = data[0], flg = data[1];
  if ((cmf & 0x0f) != 8) return false;             // deflate
  if (((cmf << 8) + flg) % 31 != 0) return false;  // checksum
  if (flg & 0x20) return false;                    // preset dictionary: nem támogatott

  BitReader br(data + 2, size - 2);
  for (;;) {
    unsigned last, type;
    if (!br.bits(1, last) || !br.bits(2, type)) return false;
    if (type == 0) {  // stored
      br.alignToByte();
      size_t p = br.pos();
      if (p + 4 > size - 2) return false;
      const unsigned char* bp = data + 2 + p;
      unsigned len = bp[0] | (bp[1] << 8);
      unsigned nlen = bp[2] | (bp[3] << 8);
      if ((len ^ 0xffffu) != nlen) return false;
      // olvassuk be a nyers bájtokat a bit-olvasón keresztül
      for (unsigned k = 0; k < len; ++k) {
        unsigned byte;
        if (!br.bits(8, byte)) return false;
        out.push_back(static_cast<unsigned char>(byte));
      }
    } else if (type == 1) {  // fix Huffman
      unsigned char lengths[288];
      for (int k = 0; k < 144; ++k) lengths[k] = 8;
      for (int k = 144; k < 256; ++k) lengths[k] = 9;
      for (int k = 256; k < 280; ++k) lengths[k] = 7;
      for (int k = 280; k < 288; ++k) lengths[k] = 8;
      Huffman lit;
      lit.build(lengths, 288);
      unsigned char dlen[30];
      for (int k = 0; k < 30; ++k) dlen[k] = 5;
      Huffman dist;
      dist.build(dlen, 30);
      // a dinamikus blokk logikáját újrahasznosítjuk: itt saját ciklus
      static const int kLenBase[29] = {3,   4,   5,   6,   7,   8,   9,   10,
                                       11,  13,  15,  17,  19,  23,  27,  31,
                                       35,  43,  51,  59,  67,  83,  99,  115,
                                       131, 163, 195, 227, 258};
      static const int kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                        2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
      static const int kDistBase[30] = {
          1,    2,    3,    4,    5,    7,     9,     13,    17,  25,
          33,   49,   65,   97,   129,  193,   257,   385,   513, 769,
          1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
      static const int kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,
                                         4, 4, 5, 5, 6, 6, 7, 7,  8,  8,
                                         9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
      for (;;) {
        int sym;
        if (!lit.decode(br, sym)) return false;
        if (sym < 256) {
          out.push_back(static_cast<unsigned char>(sym));
        } else if (sym == 256) {
          break;
        } else {
          int idx = sym - 257;
          if (idx < 0 || idx >= 29) return false;
          unsigned extra;
          if (!br.bits(kLenExtra[idx], extra)) return false;
          int length = kLenBase[idx] + static_cast<int>(extra);
          int dsym;
          if (!dist.decode(br, dsym)) return false;
          if (dsym < 0 || dsym >= 30) return false;
          unsigned dextra;
          if (!br.bits(kDistExtra[dsym], dextra)) return false;
          int distance = kDistBase[dsym] + static_cast<int>(dextra);
          if (distance <= 0 || static_cast<size_t>(distance) > out.size())
            return false;
          size_t start = out.size() - static_cast<size_t>(distance);
          for (int k = 0; k < length; ++k)
            out.push_back(out[start + static_cast<size_t>(k)]);
        }
      }
    } else if (type == 2) {  // dinamikus Huffman
      if (!inflateBlockData(br, out)) return false;
    } else {
      return false;
    }
    if (last) break;
  }
  return true;
}

bool Image::loadPng(const std::string& path) {
  FILE* f = openUtf8(path, "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  long sz = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (sz <= 0) {
    std::fclose(f);
    return false;
  }
  std::vector<unsigned char> file(static_cast<size_t>(sz));
  size_t got = std::fread(file.data(), 1, file.size(), f);
  std::fclose(f);
  if (got != file.size()) return false;
  return decodePng(file);
}

bool Image::decodePng(const std::vector<unsigned char>& file) {
  static const unsigned char kSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (file.size() < 8 || std::memcmp(file.data(), kSig, 8) != 0) return false;

  int w = 0, h = 0, bitDepth = 0, colorType = 0, interlace = 0;
  std::vector<unsigned char> idat;
  size_t p = 8;
  bool sawIhdr = false;
  while (p + 8 <= file.size()) {
    uint32_t len = readBE32(&file[p]);
    if (p + 12 + len > file.size()) break;
    const char* type = reinterpret_cast<const char*>(&file[p + 4]);
    const unsigned char* data = &file[p + 8];
    if (std::memcmp(type, "IHDR", 4) == 0 && len >= 13) {
      w = static_cast<int>(readBE32(data));
      h = static_cast<int>(readBE32(data + 4));
      bitDepth = data[8];
      colorType = data[9];
      interlace = data[12];
      sawIhdr = true;
    } else if (std::memcmp(type, "IDAT", 4) == 0) {
      idat.insert(idat.end(), data, data + len);
    } else if (std::memcmp(type, "IEND", 4) == 0) {
      break;
    }
    p += 12 + len;
  }
  if (!sawIhdr || w <= 0 || h <= 0) return false;
  if (bitDepth != 8 || interlace != 0) return false;
  int channels;
  switch (colorType) {
    case 2: channels = 3; break;  // RGB
    case 6: channels = 4; break;  // RGBA
    case 0: channels = 1; break;  // szürke
    default: return false;
  }

  std::vector<unsigned char> raw;
  if (!zlibInflate(idat.data(), idat.size(), raw)) return false;

  const size_t stride = static_cast<size_t>(w) * channels;
  if (raw.size() < (stride + 1) * h) return false;

  std::vector<unsigned char> pixels(stride * h);
  for (int y = 0; y < h; ++y) {
    int filter = raw[y * (stride + 1)];
    const unsigned char* src = &raw[y * (stride + 1) + 1];
    unsigned char* dst = &pixels[y * stride];
    const unsigned char* prev = y > 0 ? &pixels[(y - 1) * stride] : nullptr;
    for (size_t x = 0; x < stride; ++x) {
      int a = x >= static_cast<size_t>(channels) ? dst[x - channels] : 0;
      int b = prev ? prev[x] : 0;
      int c = (prev && x >= static_cast<size_t>(channels))
                  ? prev[x - channels]
                  : 0;
      int val = src[x];
      switch (filter) {
        case 0: break;
        case 1: val += a; break;
        case 2: val += b; break;
        case 3: val += (a + b) / 2; break;
        case 4: val += paeth(a, b, c); break;
        default: return false;
      }
      dst[x] = static_cast<unsigned char>(val & 0xff);
    }
  }

  width = w;
  height = h;
  hasAlpha = (colorType == 6);
  bgrx.assign(static_cast<size_t>(w) * h * 4, 0);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const unsigned char* s = &pixels[(static_cast<size_t>(y) * w + x) * channels];
      unsigned char r, g, b;
      if (channels == 1) {
        r = g = b = s[0];
      } else {
        r = s[0];
        g = s[1];
        b = s[2];
      }
      unsigned char* d = &bgrx[(static_cast<size_t>(y) * w + x) * 4];
      d[0] = b;
      d[1] = g;
      d[2] = r;
      d[3] = channels == 4 ? s[3] : 255;
    }
  }
  return true;
}

uint32_t Image::pixelAt(int x, int y) const {
  if (x < 0 || y < 0 || x >= width || y >= height) return 0;
  const unsigned char* d = &bgrx[(static_cast<size_t>(y) * width + x) * 4];
  return (static_cast<uint32_t>(d[2]) << 16) | (static_cast<uint32_t>(d[1]) << 8) |
         d[0];
}

static inline unsigned char clampU8(int v) {
  return static_cast<unsigned char>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

void Image::resize(const Image& src, Image& dst, int w, int h) {
  dst.width = w;
  dst.height = h;
  dst.hasAlpha = src.hasAlpha;
  dst.bgrx.assign(static_cast<size_t>(w) * h * 4, 0);
  if (src.width <= 0 || src.height <= 0 || w <= 0 || h <= 0) return;
  for (int y = 0; y < h; ++y) {
    double sy = (y + 0.5) * src.height / h - 0.5;
    int y0 = static_cast<int>(sy);
    double fy = sy - y0;
    if (y0 < 0) {
      y0 = 0;
      fy = 0;
    }
    int y1 = y0 + 1 >= src.height ? src.height - 1 : y0 + 1;
    for (int x = 0; x < w; ++x) {
      double sx = (x + 0.5) * src.width / w - 0.5;
      int x0 = static_cast<int>(sx);
      double fx = sx - x0;
      if (x0 < 0) {
        x0 = 0;
        fx = 0;
      }
      int x1 = x0 + 1 >= src.width ? src.width - 1 : x0 + 1;
      for (int ch = 0; ch < 4; ++ch) {
        double v00 = src.bgrx[(static_cast<size_t>(y0) * src.width + x0) * 4 + ch];
        double v10 = src.bgrx[(static_cast<size_t>(y0) * src.width + x1) * 4 + ch];
        double v01 = src.bgrx[(static_cast<size_t>(y1) * src.width + x0) * 4 + ch];
        double v11 = src.bgrx[(static_cast<size_t>(y1) * src.width + x1) * 4 + ch];
        double top = v00 * (1 - fx) + v10 * fx;
        double bot = v01 * (1 - fx) + v11 * fx;
        double v = top * (1 - fy) + bot * fy;
        dst.bgrx[(static_cast<size_t>(y) * w + x) * 4 + ch] = clampU8(static_cast<int>(v + 0.5));
      }
    }
  }
}

}  // namespace vp
