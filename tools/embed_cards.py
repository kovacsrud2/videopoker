#!/usr/bin/env python3
"""A kártyaképek csomagját a Linux-os exe végére fűzi (fejlesztői út).

Windowson a képek **erőforrásként** kerülnek az exe-be (.rc -> windres), ami a
szokásos és vírusirtó-barát megoldás. Linuxon nincs ilyen erőforrás-rendszer,
ezért a fejlesztéshez az exe végére fűzzük a csomagot + a blokk méretét.

Formátum (a src/cards_loader.cpp EmbeddedCards::loadFromSelf szerint):
    [exe bájtjai]
    [csomag-blokk]
    [a blokk mérete: uint64 little-endian]

Használat:
    python3 tools/embed_cards.py build/videopoker            # a helyben
    python3 tools/embed_cards.py <kimenet> <objektum>        # .o a linkernek

A második forma egy apró C++ objektumot ír, ami a csomagot tartalmazza, hogy
a linker tegye az exe-be (nincs utólagos fájlmódosítás).
"""

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import pack_cards  # noqa: E402


def write_object(obj_path, blob):
    """A csomagot tartalmazó C++ objektum (a linker teszi az exe-be)."""
    cpp_path = obj_path + ".cpp"
    lines = [
        "// GENERALt - a kartyakepek csomagja (tools/embed_cards.py)",
        "#include <cstddef>",
        'extern "C" {',
        '__attribute__((used, externally_visible, section("vpcards")))',
        "extern const unsigned char vp_embedded_cards[] = {",
    ]
    for off in range(0, len(blob), 20):
        lines.append("  " + ",".join(str(b) for b in blob[off:off + 20]) + ",")
    lines += [
        "};",
        '__attribute__((used, externally_visible, section("vpcards")))',
        "extern const unsigned long long vp_embedded_cards_size = %dull;"
        % len(blob),
        "}",
        "",
    ]
    with open(cpp_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    cmd = 'g++ -std=c++17 -O2 -c "%s" -o "%s"' % (cpp_path, obj_path)
    if os.system(cmd) != 0:
        raise SystemExit("HIBA: az objektum forditasa nem sikerult")
    os.remove(cpp_path)
    print("Objektum kesz: %s (%d bajt csomag)" % (obj_path, len(blob)))


def append_to_exe(exe_path, blob):
    with open(exe_path, "rb") as f:
        raw = f.read()
    raw = pack_cards.strip_previous_pack(raw) if False else raw
    out = raw + blob + struct.pack("<Q", len(blob))
    with open(exe_path, "wb") as f:
        f.write(out)
    print(f"Beagyazva: {exe_path} (+{len(blob)} bajt)")


def main(argv):
    args = argv[1:]
    blob = pack_cards.build_block()
    if len(args) >= 2:
        write_object(args[1], blob)
        return 0
    target = args[0] if args else os.path.join(ROOT, "build", "videopoker")
    append_to_exe(target, blob)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
