#!/usr/bin/env python3
"""Ellenőrzi a kártyaképek DLL-jének Windows-buildjét (a gyakori hibák ellen).

Két hiba fordult már elő a Code::Blocksos buildnél:

1. „warning: 'vp_cards_version()' redeclared without dllimport attribute”
   -> a DLL-t építő fordításban a fejléc-deklarációnak dllexportot kell adnia
      (VP_CARDS_DLL_BUILD a fejléc include ELŐTT), és a definíciónak nem szabad
      külön attribútumot tennie.

2. „ld.exe: cannot open output file ... Permission denied”
   -> a DLL nem mappelheti memóriába a saját fájlját (MapViewOfFile), mert a
      leképezés életben tartja a fájlt, és a linker nem tudja felülírni.
      A build szkripteknek ezen kívül le kell zárniuk a futó játékot.

3. a mentésfájlok NEM íródhatnak sima szövegként
   -> az egyenlegek és a félbeszakított játék csak a secure_store pecsételt
      (titkosított + HMAC) formátumában menthető. Ha valaki visszatesz egy
      fputs/fprintf-alapú mentést, a fájl újra olvasható és kézzel hamisítható
      lenne.

4. Vírusirtó hamis pozitív (Bitdefender: Gen:Variant.Tedy)
   -> a képek nem lehetnek külön DLL-ben (a Bitdefender létre sem engedi hozni),
      ezért az EXE erőforrás-szekciójába kerülnek (.rc + windres): egyetlen
      fajl, a videopoker.exe.

Használat: python3 tools/check_dll_build.py
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    path = os.path.join(ROOT, rel)
    try:
        with open(path, encoding="utf-8") as f:
            return f.read()
    except OSError as exc:
        print(f"HIBA: nem olvasható: {rel} ({exc})")
        sys.exit(2)


def main():
    problems = []
    header = read("src/cards_dll.h")
    impl = read("src/cards_dll.cpp")

    # --- 1) export/import attribútumok ---
    before_include = impl.split('#include "cards_dll.h"')[0]
    if "define VP_CARDS_DLL_BUILD" not in before_include:
        problems.append(
            "src/cards_dll.cpp: a VP_CARDS_DLL_BUILD-ot a cards_dll.h include "
            "ELŐTT kell definiálni (különben dllimport/dllexport ütközés)")
    if "defined(VP_CARDS_DLL_BUILD)" not in header:
        problems.append(
            "src/cards_dll.h: nincs VP_CARDS_DLL_BUILD ág (a DLL-ben "
            "dllexport, a játékban dllimport kell)")
    if "__declspec(dllexport)" not in header:
        problems.append("src/cards_dll.h: hiányzik a __declspec(dllexport)")
    if "__declspec(dllimport)" not in header:
        problems.append("src/cards_dll.h: hiányzik a __declspec(dllimport)")

    exports = ["vp_cards_version", "vp_cards_count", "vp_cards_index",
               "vp_cards_read"]
    for name in exports:
        if not re.search(r"VP_CARDS_API[^;]*\b" + name + r"\b", header):
            problems.append(f"src/cards_dll.h: a {name} deklarációja nem "
                            "VP_CARDS_API-val történik")

    # a definíciók ne tegyenek külön attribútumot a deklaráció után
    for name in exports:
        pattern = r"^\s*(?:\w+\s+)*" + name + r"\s*\("
        for line in impl.splitlines():
            if re.match(pattern, line) and line.rstrip().endswith("{"):
                if "__declspec" in line:
                    problems.append(
                        f"src/cards_dll.cpp: a {name} definícióján külön "
                        "__declspec van (figyelmeztetést okoz)")
                break

    # --- 2) ne mappeljük memóriába a saját fájlt ---
    for banned in ("MapViewOfFile", "CreateFileMappingW", "CreateFileMappingA"):
        if re.search(r"\b" + banned + r"\s*\(", impl):
            problems.append(
                f"src/cards_dll.cpp: {banned} - a saját fájl mappelése "
                "fájlzárat okoz (Permission denied a következő buildnél)")

    # --- 3) a képek erőforrásból jöjjenek (vírusirtó-hamis pozitív ellen) ---
    loader = read("src/cards_loader.cpp")
    if "FindResourceW" not in loader:
        problems.append(
            "src/cards_loader.cpp: a kártyaképeket Windows-on erőforrásból "
            "(FindResourceW) kell olvasni, nem fájlból/DLL-ből")
    if "VP_CARDS_PACK_RESOURCE" not in loader:
        problems.append(
            "src/cards_loader.cpp: az erőforrás azonosítója "
            "(VP_CARDS_PACK_RESOURCE) nem használt")
    if "FindResourceW" not in impl:
        problems.append(
            "src/cards_dll.cpp: ha a külön DLL is támogatott, ott is "
            "erőforrásból kell olvasni (FindResourceW)")
    if "RT_RCDATA" in impl and "MAKEINTRESOURCEW(10)" not in impl:
        problems.append("src/cards_dll.cpp: az RCDATA típus 10 kell legyen")
    rc_path = os.path.join("videopoker_cards_dll", "cards.rc")
    if not os.path.exists(os.path.join(ROOT, rc_path)):
        problems.append(f"hiányzik az erőforrás-forrás: {rc_path}")
    else:
        rc = read(rc_path)
        if "RCDATA" not in rc:
            problems.append(f"{rc_path}: nincs RCDATA bejegyzés")
        if "VERSIONINFO" not in rc:
            problems.append(
                f"{rc_path}: nincs VERSIONINFO (a DLL szokásos metaadata, "
                "a vírusirtók is ezt várják)")

    # --- 3) a build szkriptek zárják le a futó játékot ---
    for script in ("build_cards_resource.bat", "build_win.bat"):
        text = read(script)
        if "taskkill" not in text:
            problems.append(
                f"{script}: nincs benne a futó videopoker.exe lezárása "
                "(az exe lehet zárolt)")
        # --- 4) a képek az EXE erőforrásába kerüljenek ---
        if "windres" not in text:
            problems.append(
                f"{script}: nincs benne a windres lépés (a képek "
                "erőforrásba fordítása)")
        if "--app" not in text:
            problems.append(
                f"{script}: a képek az EXE-hez készülő erőforrásba kellenek "
                "(pack_cards.py --app)")
        if re.search(r"pack_cards\.py\"?\s+%DLL%|pack_cards\.py\"?\s+\$dll", text):
            problems.append(
                f"{script}: a képeket külön DLL-be csomagolja - helyette "
                "az EXE erőforrásába (vírusirtó-hamis pozitív)")
    ps1 = read("build_win.ps1")
    if "--app" not in ps1 or "windres" not in ps1:
        problems.append("build_win.ps1: a képek az EXE erőforrásába kellenek "
                        "(--app + windres)")

    # --- 4) a mentés csak pecsételve (titkosítva) íródhat ---
    game = read("src/game.cpp")
    save_body = game[game.index("bool PlayerStore::save") :]
    save_body = save_body[: save_body.index("\n}\n")]
    if "secureSeal(" not in save_body:
        problems.append(
            "src/game.cpp: a PlayerStore::save nem a secureSeal()-t használja - "
            "a mentés nem titkosított/pecsételt")
    if "fwrite(sealed." not in save_body:
        problems.append(
            "src/game.cpp: a PlayerStore::save nem a pecsételt bájtokat írja ki")
    for banned in ("fputs(", "fprintf(", "std::fputs(", "std::fprintf(",
                   "openUtf8(path, \"w\")"):
        if banned in save_body:
            problems.append(
                f"src/game.cpp: a PlayerStore::save sima szöveget ír "
                f"({banned}) - a mentés csak secureSeal-lel mehet")

    app = read("src/ui.cpp")
    for fn in ("saveSession",):
        match = re.search(r"\nvoid App::" + fn + r"\b.*?\n}\n", app, re.S)
        if not match:
            problems.append(f"src/ui.cpp: nem található az App::{fn}")
            continue
        body = match.group(0)
        if "secureSeal(" not in body:
            problems.append(
                f"src/ui.cpp: az App::{fn} nem használ secureSeal-t - a "
                "félbeszakított játék mentése nem védett")
        if "fwrite(sealed." not in body:
            problems.append(
                f"src/ui.cpp: az App::{fn} nem a pecsételt bájtokat írja ki")
        for banned in ("fputs(", "fprintf("):
            if banned in body:
                problems.append(
                    f"src/ui.cpp: az App::{fn} sima szöveget ír ({banned})")

    # a mentésért felelős helyeken ne legyen pecsét nélküli betöltés
    loads = [m.start() for m in re.finditer(r"PlayerStore\b", game)]
    if "secureOpen(" not in game:
        problems.append(
            "src/game.cpp: a PlayerStore::load nem a secureOpen()-t használja")
    if not loads:
        problems.append("src/game.cpp: nem található a PlayerStore")

    # --- 5) a mentés-titkosítás header-only legyen ---
    # A külön .cpp fájl kimaradhat a Code::Blocks buildből (kézzel szerkesztett
    # szerkezet), ekkor a linker „undefined reference to vp::secureSeal” hibát
    # ad. Ezért a megvalósítás a fejlécben van, inline függvényekkel.
    sec_h = read("src/secure_store.h")
    for fn in ("sha256", "secureSeal", "secureOpen", "looksSealed"):
        if not re.search(r"inline\s+(?:void|bool|std::string)\s+" + fn + r"\s*\(", sec_h):
            problems.append(
                f"src/secure_store.h: a(z) {fn} nincs inline megvalósítva a "
                "fejlécben (header-only kell, különben a Code::Blocks kihagyja)")
    sec_cpp = read("src/secure_store.cpp")
    for fn in ("sha256", "secureSeal", "secureOpen", "looksSealed"):
        if re.search(r"^\s*(?:void|bool|std::string)\s+" + fn + r"\s*\(.*\)\s*\{",
                     sec_cpp, re.M):
            problems.append(
                f"src/secure_store.cpp: a(z) {fn} definíciója itt van - ha ez a "
                "fájl kimarad a buildből, a linker nem találja (header-only kell)")
    # a Windows-os build szkriptek fordítsák a játék összes .cpp-jét
    for script in ("build_win.bat", "build_win.ps1"):
        text = read(script)
        for unit in ("game.cpp", "ui.cpp", "cards_loader.cpp", "app_host.cpp"):
            if unit.endswith(".cpp") and unit not in text:
                problems.append(f"{script}: nincs benne a src/{unit}")

    if problems:
        for p in problems:
            print("HIBA: " + p)
        return 1

    print("kártyaképek: az EXE erőforrásába ágyazva, rendben")
    return 0


if __name__ == "__main__":
    sys.exit(main())
