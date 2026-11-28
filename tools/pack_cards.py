#!/usr/bin/env python3
"""A cards/*.png fájlokból elkészíti a kártyaképek csomagját.

Két kimenet (a platformtól függ, melyik kell):

  * Windows: ``videopoker_cards_dll/cards.res`` - **erőforrás-fájl** (COFF),
    benne a csomag RCDATA-ként (azonosító: 3000) és a DLL verzióinformációja.
    A windres vagy közvetlenül a linker illeszti a DLL erőforrás-szekciójába.
    Így a DLL szerkezete teljesen szokásos (nincs a fájl végére fűzött adat),
    amit a vírusirtók heurisztikája is így lát jónak.

  * Linux (fejlesztés): a csomag a ``.so`` fájl végére kerül, utána a blokk
    mérete (uint64). A belső formátum ugyanaz.

A csomag belső formátuma (src/cards_dll.cpp):
    [PackFooter: 24 bájt]
        char     magic[8]     = "VPCDPACK"
        uint32   version      = 1
        uint32   count        (beágyazott fájlok száma)
        uint32   tableOffset  (a bejegyzéstábla helye a blokk elejétől)
        uint32   reserved     = 0
    [bejegyzéstábla: count darab 40 bájtos bejegyzés]
        char name[32], uint32 offset, uint32 size
    [PNG-k egymás után]

Használat:
    python3 tools/pack_cards.py                 # .res + a meglévő DLL/so végére
    python3 tools/pack_cards.py --check         # ellenőrzi, hogy naprakész-e
    python3 tools/pack_cards.py --info <fájl>   # kiírja a csomag tartalmát
    python3 tools/pack_cards.py --res <fájl>    # csak az erőforrás-fájlt írja
"""

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CARDS_DIR = os.path.join(ROOT, "cards")
RES_DIR = os.path.join(ROOT, "videopoker_cards_dll")
RES_BLOB = os.path.join(RES_DIR, "cards.blob")
RES_RC = os.path.join(RES_DIR, "cards.rc")
MAGIC = b"VPCDPACK"
VERSION = 1
FOOTER_SIZE = 24
ENTRY_SIZE = 40          # char name[32] + uint32 offset + uint32 size
NAME_LEN = 32
RESOURCE_ID = 3000       # RCDATA: a kártyaképek csomagja
RT_RCDATA = 10
RT_VERSION = 16
VERSION_RES_ID = 1

# A verzióinformáció (a DLL tulajdonságai alatt megjelenik, és a vírusirtók /
# Windows is szokásos, aláírt-szerű metaadatként látja).
FILE_VERSION = (1, 0, 0, 0)
# A verzióinformáció szövegei ASCII-ban (a windres/Windows metaadatok
# nyelvfüggetlenül jelenítik meg, az ékezet nélküli forma a biztonságos).
PRODUCT_NAME = "Video Poker - kartyakepek"
FILE_DESCRIPTION = "Video Poker - beagyazott kartyakepek modulja"
COMPANY_NAME = "Video Poker"
INTERNAL_NAME = "videopoker_cards"
ORIGINAL_NAME = "videopoker_cards.dll"
LEGAL_COPYRIGHT = "Sajat fejlesztesu jatek - kartyakepek"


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


def build_block(cards_dir=CARDS_DIR):
    """A teljes csomag-blokk bájtjai (leíró + tábla + PNG-k)."""
    names = card_names()
    blobs = []
    for name in names:
        path = os.path.join(cards_dir, name)
        if not os.path.exists(path):
            raise SystemExit(f"HIBA: hiányzó kártyakép: {path}")
        with open(path, "rb") as f:
            blobs.append(f.read())

    table_offset = FOOTER_SIZE
    data_start = table_offset + len(names) * ENTRY_SIZE
    offsets = []
    pos = data_start
    for blob in blobs:
        offsets.append(pos)
        pos += len(blob)

    out = bytearray(struct.pack("<8sIIII", MAGIC, VERSION, len(names),
                                table_offset, 0))
    for name, off, blob in zip(names, offsets, blobs):
        raw = name.encode("ascii")
        if len(raw) >= NAME_LEN:
            raise SystemExit(f"HIBA: túl hosszú fájlnév: {name}")
        out += raw + b"\0" * (NAME_LEN - len(raw))
        out += struct.pack("<II", off, len(blob))
    for blob in blobs:
        out += blob
    return bytes(out)


# ---------------------------------------------------------------------------
# Windows: .rc erőforrás-forrás (a windres fordítja a DLL erőforrás-szekciójába)
# ---------------------------------------------------------------------------

def write_rc(blob_path, rc_path, quiet=False, app_resources=False):
    """Megírja a cards.rc + cards.blob párost.

    A .rc-t a MinGW windres-e fordítja le (a binutils része, a Code::Blocks
    MinGW-jében is ott van), így a bináris erőforrás-formátumot nem nekünk
    kell előállítani - a DLL erőforrás-szekciója teljesen szokásos lesz.
    """
    blob_bytes = build_block()
    with open(blob_path, "wb") as f:
        f.write(blob_bytes)

    blob_name = os.path.basename(blob_path)
    filetype = "VFT_APP" if app_resources else "VFT_DLL"
    intname = "videopoker" if app_resources else INTERNAL_NAME
    origname = "videopoker.exe" if app_resources else ORIGINAL_NAME
    desc = ("Video Poker - Jacks or Better" if app_resources
            else FILE_DESCRIPTION)
    rc = f"""// GENERÁLT FÁJL - ne szerkeszd kézzel!
// Készült: python3 tools/pack_cards.py (a cards/*.png fájlokból)
//
// A kártyaképek csomagja RCDATA erőforrásként (azonosító: {RESOURCE_ID}),
// valamint a modul verzióinformációja. A windres ezt a DLL erőforrás-
// szekciójába fordítja, így a DLL szerkezete teljesen szokásos.

#include <winver.h>

{RESOURCE_ID} RCDATA "{blob_name}"

VS_VERSION_INFO VERSIONINFO
 FILEVERSION {FILE_VERSION[0]},{FILE_VERSION[1]},{FILE_VERSION[2]},{FILE_VERSION[3]}
 PRODUCTVERSION {FILE_VERSION[0]},{FILE_VERSION[1]},{FILE_VERSION[2]},{FILE_VERSION[3]}
 FILEFLAGSMASK 0x3fL
#ifdef _DEBUG
 FILEFLAGS VS_FF_DEBUG
#else
 FILEFLAGS 0x0L
#endif
 FILEOS VOS_NT_WINDOWS32
 FILETYPE {filetype}
 FILESUBTYPE 0x0L
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "040904B0"
        BEGIN
            VALUE "CompanyName", "{COMPANY_NAME}"
            VALUE "FileDescription", "{desc}"
            VALUE "FileVersion", "{'.'.join(str(v) for v in FILE_VERSION)}"
            VALUE "InternalName", "{intname}"
            VALUE "LegalCopyright", "{LEGAL_COPYRIGHT}"
            VALUE "OriginalFilename", "{origname}"
            VALUE "ProductName", "{PRODUCT_NAME}"
            VALUE "ProductVersion", "{'.'.join(str(v) for v in FILE_VERSION)}"
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x409, 1200
    END
END
"""
    with open(rc_path, "w", encoding="utf-8") as f:
        f.write(rc)
    if not quiet:
        print(f"Erőforrás: {os.path.relpath(rc_path, ROOT)} + "
              f"{os.path.relpath(blob_path, ROOT)} "
              f"({len(blob_bytes) / 1024 / 1024:.2f} MB, "
              f"{len(card_names())} kép)")
    return len(blob_bytes)


# ---------------------------------------------------------------------------
# Linux/fejlesztői út: a csomag a .so végén
# ---------------------------------------------------------------------------

def strip_previous_pack(raw):
    """Ha a fájl végén már van csomag, levágja."""
    if len(raw) < FOOTER_SIZE + 8:
        return raw
    size = struct.unpack("<Q", raw[-8:])[0]
    start = len(raw) - 8 - size
    if start < 0 or size < FOOTER_SIZE:
        return raw
    if raw[start:start + 8] != MAGIC:
        return raw
    return raw[:start]


def pack(binary_path, cards_dir=CARDS_DIR, quiet=False):
    if not os.path.exists(binary_path):
        raise SystemExit(f"HIBA: nincs ilyen fájl: {binary_path}")
    with open(binary_path, "rb") as f:
        raw = f.read()
    base = strip_previous_pack(raw)
    block_bytes = build_block(cards_dir)
    result = base + block_bytes + struct.pack("<Q", len(block_bytes))
    with open(binary_path, "wb") as f:
        f.write(result)
    if not quiet:
        print(f"Csomagolva: {os.path.relpath(binary_path, ROOT)}")
        print(f"  modul: {len(base)} bájt")
        print(f"  {len(card_names())} kép: {len(block_bytes)} bájt")
        print(f"  összesen: {len(result)} bájt "
              f"({len(result) / 1024 / 1024:.2f} MB)")
    return len(result)


# ---------------------------------------------------------------------------
# Ellenőrzés
# ---------------------------------------------------------------------------

def parse_block(block_bytes):
    if len(block_bytes) < FOOTER_SIZE:
        return None
    magic, version, count, table_off, _ = struct.unpack_from(
        "<8sIIII", block_bytes, 0)
    if magic != MAGIC or version != VERSION:
        return None
    entries = []
    for i in range(count):
        start = table_off + i * ENTRY_SIZE
        name = block_bytes[start:start + NAME_LEN].split(b"\0", 1)[0].decode("ascii")
        off, size = struct.unpack_from("<II", block_bytes, start + NAME_LEN)
        entries.append((name, block_bytes[off:off + size]))
    return entries


def read_pack(path):
    """A fájlban lévő csomag: (.so végéről vagy .res-ből)."""
    with open(path, "rb") as f:
        raw = f.read()
    if path.lower().endswith(".res"):
        # az első RCDATA bejegyzés adata
        if len(raw) < 32:
            return None
        pos = 32
        while pos + 24 <= len(raw):
            type_id = struct.unpack_from("<H", raw, pos + 2)[0]
            size = struct.unpack_from("<I", raw, pos + 8)[0]
            data_start = pos + 24
            if type_id == RT_RCDATA:
                return parse_block(raw[data_start:data_start + size])
            pos = data_start + size + ((-size) % 4)
        return None
    if len(raw) < FOOTER_SIZE + 8:
        return None
    size = struct.unpack("<Q", raw[-8:])[0]
    start = len(raw) - 8 - size
    if start < 0:
        return None
    return parse_block(raw[start:start + size])


def check(path, cards_dir=CARDS_DIR):
    entries = read_pack(path)
    if entries is None:
        print(f"HIBA: a fájlban nincs érvényes csomag: {path}")
        return 1
    got = [name for name, _ in entries]
    expected = card_names()
    if got != expected:
        print("HIBA: a csomag tartalma elavult (más fájllista).")
        print("      Futtasd: python3 tools/pack_cards.py")
        return 1
    for name, blob in entries:
        src = os.path.join(cards_dir, name)
        if not os.path.exists(src):
            continue          # a cards/ mappa csak a fejlesztéshez kell
        with open(src, "rb") as f:
            if f.read() != blob:
                print(f"HIBA: a beágyazott kép elavult: {name}")
                print("      Futtasd: python3 tools/pack_cards.py")
                return 1
    print(f"{os.path.basename(path)}: {len(entries)} kép, naprakész.")
    return 0


def info(path):
    entries = read_pack(path)
    if entries is None:
        print("nincs csomag")
        return 1
    total = 0
    for name, blob in entries:
        total += len(blob)
    print(f"  {len(entries)} kép, {total} bájt")
    print(f"  első: {entries[0][0]} ({len(entries[0][1])} bájt)")
    print(f"  utolsó: {entries[-1][0]} ({len(entries[-1][1])} bájt)")
    return 0


def default_path():
    for cand in ("dist/videopoker_cards.dll", "bin/Debug/videopoker_cards.dll",
                 "bin/Release/videopoker_cards.dll", "build/libvideopoker_cards.so"):
        if os.path.exists(os.path.join(ROOT, cand)):
            return os.path.join(ROOT, cand)
    return os.path.join(ROOT, "videopoker_cards.dll")


def main(argv):
    args = argv[1:]
    if args and args[0] == "--info":
        return info(args[1] if len(args) > 1 else default_path())
    if args and args[0] == "--check":
        return check(args[1] if len(args) > 1 else default_path())
    if args and args[0] == "--rc":
        write_rc(RES_BLOB, RES_RC)
        return 0
    if args and args[0] == "--app":
        write_rc(RES_BLOB, RES_RC, app_resources=True)
        return 0
    # alapértelmezés: .rc + .blob (Windows) és a bináris végére csomagolás
    write_rc(RES_BLOB, RES_RC)
    target = args[0] if args else None
    if target and os.path.exists(target):
        pack(target)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
