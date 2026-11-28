#!/usr/bin/env python3
"""A cards/*.png fájlokat a videopoker_cards.dll végére fűzi.

A játék a DLL-ből olvassa a kártyaképeket, így nem kell mellé cards/ mappa.
A képek a DLL fájl végén, egy csomagban vannak (a PNG-k bájtjai változatlanul),
a csomag leírója pedig a fájl legvégén - a DLL ezt a saját fájljából olvassa.

Formátum (a src/cards_dll.h / cards_dll.cpp szerint):
    [DLL bájtjai]
    [bejegyzéstábla: count darab 40 bájtos bejegyzés]
    [PNG-k egymás után]
    [PackFooter: 24 bájt]
        char     magic[8]     = "VPCDPACK"
        uint32   version      = 1
        uint32   count
        uint32   tableOffset  (a bejegyzéstábla kezdete)
        uint32   reserved     = 0

Használat:
    python3 tools/pack_cards.py                 # a meglévő DLL végére fűz
    python3 tools/pack_cards.py --check         # ellenőrzi, hogy a DLL naprakész-e
    python3 tools/pack_cards.py --info <dll>    # kiírja a csomag tartalmát
"""

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CARDS_DIR = os.path.join(ROOT, "cards")
MAGIC = b"VPCDPACK"
VERSION = 1
FOOTER_SIZE = 24
ENTRY_SIZE = 40            # char name[32] + uint32 offset + uint32 size
NAME_LEN = 32


def card_names():
    """A játék által használt fájlnevek, determinisztikus sorrendben."""
    names = []
    suits = ["clubs", "diamonds", "hearts", "spades"]
    ranks = ["2", "3", "4", "5", "6", "7", "8", "9", "10",
             "jack", "queen", "king", "ace"]
    for suit in suits:
        for rank in ranks:
            names.append(f"{rank}_of_{suit}.png")
    names.append("card_back_red.png")
    names.append("card_back_blue.png")
    names.append("card_back_black.png")
    return names


def build_payload(cards_dir, table_offset=0):
    """Visszaadja a (bejegyzéstábla, adatok) bájtokat.

    Az eltolások a DLL fájlon belüli abszolút pozíciók (a DLL így olvassa),
    ezért a tábla helyét (table_offset) hozzá kell adni.
    """
    names = card_names()
    blobs = []
    for name in names:
        path = os.path.join(cards_dir, name)
        if not os.path.exists(path):
            raise SystemExit(f"HIBA: hiányzó kártyakép: {path}")
        with open(path, "rb") as f:
            blobs.append(f.read())

    # két menet: először kiszámoljuk a méreteket, aztán az eltolásokat
    table_size = len(names) * ENTRY_SIZE
    data_offset = table_offset + table_size
    offsets = []
    for blob in blobs:
        offsets.append(data_offset)
        data_offset += len(blob)

    table = bytearray()
    for name, off, blob in zip(names, offsets, blobs):
        raw = name.encode("ascii")
        if len(raw) >= NAME_LEN:
            raise SystemExit(f"HIBA: túl hosszú fájlnév: {name}")
        table += raw + b"\0" * (NAME_LEN - len(raw))
        table += struct.pack("<II", off, len(blob))

    data = b"".join(blobs)
    return bytes(table), data


def strip_previous_pack(dll_bytes):
    """Ha a DLL végén már van csomag, levágja (újrapakoláshoz)."""
    if len(dll_bytes) < FOOTER_SIZE:
        return dll_bytes
    magic, version, count, table_off, _ = struct.unpack(
        "<8sIIII", dll_bytes[-FOOTER_SIZE:])
    if magic != MAGIC or version != VERSION:
        return dll_bytes
    if table_off >= len(dll_bytes):
        return dll_bytes
    return dll_bytes[:table_off]


def pack(dll_path, cards_dir=CARDS_DIR, quiet=False):
    if not os.path.exists(dll_path):
        raise SystemExit(f"HIBA: nincs DLL: {dll_path}\n"
                         "Előbb fordítsd le a videopoker_cards.dll-t.")
    with open(dll_path, "rb") as f:
        raw = f.read()
    base = strip_previous_pack(raw)
    table_offset = len(base)
    table, data = build_payload(cards_dir, table_offset)

    count = len(table) // ENTRY_SIZE
    payload = base + table + data
    footer = struct.pack("<8sIIII", MAGIC, VERSION, count, table_offset, 0)
    result = payload + footer

    with open(dll_path, "wb") as f:
        f.write(result)

    if not quiet:
        print(f"Csomagolva: {os.path.relpath(dll_path, ROOT)}")
        print(f"  DLL mag: {len(base)} bájt")
        print(f"  {count} kép: {len(data)} bájt")
        print(f"  összesen: {len(result)} bájt "
              f"({len(result) / 1024 / 1024:.2f} MB)")
    return len(result)


def read_pack(dll_path):
    """Visszaadja a DLL csomagját: [(név, bájtok), ...] vagy None."""
    with open(dll_path, "rb") as f:
        raw = f.read()
    if len(raw) < FOOTER_SIZE:
        return None
    magic, version, count, table_off, _ = struct.unpack(
        "<8sIIII", raw[-FOOTER_SIZE:])
    if magic != MAGIC or version != VERSION or table_off >= len(raw):
        return None
    entries = []
    for i in range(count):
        start = table_off + i * ENTRY_SIZE
        name = raw[start:start + NAME_LEN].split(b"\0", 1)[0].decode("ascii")
        off, size = struct.unpack_from("<II", raw, start + NAME_LEN)
        entries.append((name, raw[off:off + size]))
    return entries


def check(dll_path, cards_dir=CARDS_DIR):
    entries = read_pack(dll_path)
    if entries is None:
        print(f"HIBA: a DLL-ben nincs csomag: {dll_path}")
        return 1
    if not os.path.isdir(cards_dir):
        # A cards/ mappa nem kell a futtatashoz (csak a fejleszteshez): ha nincs,
        # a csomag onmagaban is rendben van, ha minden szukseges kep megvan.
        got = {name for name, _ in entries}
        missing = [n for n in card_names() if n not in got]
        if missing:
            print(f"HIBA: hianyzik {len(missing)} kep a csomagbol (pl. {missing[0]})")
            return 1
        print(f"{os.path.basename(dll_path)}: {len(entries)} kep, "
              "rendben (cards/ mappa nelkul is)")
        return 0
    expected = card_names()
    got = [name for name, _ in entries]
    if got != expected:
        print("HIBA: a csomag tartalma elavult (más fájllista).")
        print("      Futtasd: python3 tools/pack_cards.py")
        return 1
    for name, blob in entries:
        path = os.path.join(cards_dir, name)
        if not os.path.exists(path):
            continue          # a mappa lehet reszleges (csak a fejleszteshez)
        with open(path, "rb") as f:
            if f.read() != blob:
                print(f"HIBA: a beágyazott kép elavult: {name}")
                print("      Futtasd: python3 tools/pack_cards.py")
                return 1
    print(f"videopoker_cards.dll: {len(entries)} kép, naprakész.")
    return 0


def info(dll_path):
    entries = read_pack(dll_path)
    if entries is None:
        print("nincs csomag")
        return 1
    total = 0
    for name, blob in entries:
        total += len(blob)
        print(f"  {name:24s} {len(blob):8d} bájt")
    print(f"összesen: {len(entries)} kép, {total} bájt")
    return 0


def main(argv):
    args = argv[1:]
    if args and args[0] == "--info":
        return info(args[1] if len(args) > 1 else default_dll())
    if args and args[0] == "--check":
        return check(args[1] if len(args) > 1 else default_dll())
    dll = args[0] if args else default_dll()
    pack(dll)
    return 0


def default_dll():
    for cand in ("dist/videopoker_cards.dll", "bin/Debug/videopoker_cards.dll",
                 "bin/Release/videopoker_cards.dll",
                 "videopoker_cards_dll/videopoker_cards.dll"):
        if os.path.exists(os.path.join(ROOT, cand)):
            return os.path.join(ROOT, cand)
    return os.path.join(ROOT, "videopoker_cards.dll")


if __name__ == "__main__":
    sys.exit(main(sys.argv))
