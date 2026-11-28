#!/usr/bin/env python3
"""Bitmap-font generátor a video póker játékhoz.

A DejaVuSans.ttf betűtípusból renderel minden szükséges karaktert
(magyar ékezetesekkel együtt) alfa-maszkként, és C++ fejlécet ír ki
(src/font.h). A játék így nem függ külső font-fájltól és X11 core-fontoktól.

Használat:  python3 tools/gen_font.py
"""
import os
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
OUT_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "font.h")

# ASCII + magyar ékezetesek + néhány különleges jel
CHARS = [chr(c) for c in range(0x20, 0x7F)]
CHARS += list("ÁÉÍÓÖŐÚÜŰáéíóöőúüű")          # magyar
CHARS += ["×", "÷", "–", "—", "„", "“", "”", "‘", "’", "…", "°", "±"]
CHARS += ["♠", "♥", "♦", "♣", "✓", "✗"]        # kártyaszínek, pipák
CHARS = sorted(set(CHARS), key=lambda ch: ord(ch))

SIZES = [16, 20, 24, 28, 36, 48]


def render_glyph(font, ch, size):
    """Visszaadja: (advance, xoff, yoff, w, h, alpha_bytes)."""
    pad = size
    baseline = size * 2
    img = Image.new("L", (size * 3, size * 3), 0)
    d = ImageDraw.Draw(img)
    d.text((pad, baseline), ch, font=font, fill=255, anchor="ls")
    bbox = img.getbbox()
    advance = int(round(font.getlength(ch)))
    if bbox is None:  # pl. szóköz
        return advance, 0, 0, 0, 0, b""
    x0, y0, x1, y1 = bbox
    cropped = img.crop(bbox)
    return advance, x0 - pad, y0 - baseline, x1 - x0, y1 - y0, cropped.tobytes()


def emit_font(f, size):
    font = ImageFont.truetype(FONT_PATH, size)
    ascent, descent = font.getmetrics()
    line_height = ascent + descent

    data = bytearray()
    glyphs = []
    for ch in CHARS:
        adv, xoff, yoff, w, h, alpha = render_glyph(font, ch, size)
        off = len(data)
        data += alpha
        glyphs.append((ord(ch), adv, xoff, yoff, w, h, off))

    f.write(f"// {size}px-es bitmap font ({len(glyphs)} karakter)\n")
    f.write(f"static const unsigned char kFontData{size}[] = {{\n")
    for i in range(0, len(data), 20):
        f.write("  " + ",".join(str(b) for b in data[i:i + 20]) + ",\n")
    f.write("};\n\n")
    f.write(f"static const FontGlyph kGlyphs{size}[] = {{\n")
    for cp, adv, xoff, yoff, w, h, off in glyphs:
        f.write(f"  {{0x{cp:04X}, {adv}, {xoff}, {yoff}, {w}, {h}, {off}}},\n")
    f.write("};\n\n")
    f.write(f"static const BitmapFont kFont{size} = {{ kGlyphs{size}, kFontData{size}, "
            f"{len(glyphs)}, {line_height} }};\n\n")


def main():
    header = """// Auto-generált bitmap font - ne szerkeszd kézzel!
// Előállítva: python3 tools/gen_font.py  (DejaVuSans.ttf alapján)

#ifndef VIDEOPOKER_FONT_H
#define VIDEOPOKER_FONT_H

#include <cstdint>

struct FontGlyph {
  uint32_t codepoint;
  int16_t advance;
  int16_t xoff;   // eltolás a kurzor pozíciójától (balra pozitív)
  int16_t yoff;   // eltolás az alapvonaltól (felfelé negatív)
  uint16_t width;
  uint16_t height;
  uint32_t dataOffset;
};

struct BitmapFont {
  const FontGlyph* glyphs;
  const unsigned char* data;
  int glyphCount;
  int lineHeight;
};

"""
    with open(OUT_PATH, "w", encoding="utf-8") as f:
        f.write(header)
        for size in SIZES:
            emit_font(f, size)
        f.write("#endif  // VIDEOPOKER_FONT_H\n")
    print(f"Kész: {OUT_PATH} ({os.path.getsize(OUT_PATH)} byte)")


if __name__ == "__main__":
    main()
