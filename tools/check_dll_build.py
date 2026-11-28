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

3. Vírusirtó hamis pozitív (pl. Gen:Variant.Tedy)
   -> a képek nem lehetnek a DLL végére fűzött idegen blokkban: a szokásos
      helyük az erőforrás-szekció (RCDATA), verzióinformációval együtt.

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
    if "FindResourceW" not in impl or "VP_CARDS_PACK_RESOURCE" not in impl:
        problems.append(
            "src/cards_dll.cpp: a kártyaképeket Windows-on erőforrásból "
            "(FindResourceW) kell olvasni, nem a fájl végéről - különben a "
            "vírusirtó hamis pozitívot jelezhet")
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
    for script in ("build_cards_dll.bat", "build_win.bat"):
        text = read(script)
        if "taskkill" not in text:
            problems.append(
                f"{script}: nincs benne a futó videopoker.exe lezárása "
                "(a DLL lehet zárolt)")
        # --- 4) a képek az erőforrásba kerüljenek, ne a fájl végére ---
        if "windres" not in text:
            problems.append(
                f"{script}: nincs benne a windres lépés (a képek "
                "erőforrásba fordítása)")
        if re.search(r"pack_cards\.py\"?\s+%DLL%|pack_cards\.py\"?\s+\$dll", text):
            problems.append(
                f"{script}: a képeket a fájl végére csomagolja - helyette "
                "--rc + windres kell (vírusirtó-hamis pozitív)")
    ps1 = read("build_win.ps1")
    if "Stop-Process" not in ps1:
        problems.append("build_win.ps1: nincs benne a futó játék lezárása")

    if problems:
        for p in problems:
            print("HIBA: " + p)
        return 1

    print("kártyaképek DLL-je: export/import, fájlzár és erőforrás rendben")
    return 0


if __name__ == "__main__":
    sys.exit(main())
