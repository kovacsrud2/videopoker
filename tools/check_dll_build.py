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
    if re.search(r"\bReadFile\s*\(", impl) is None:
        problems.append("src/cards_dll.cpp: a DLL nem ReadFile-lal olvassa "
                        "a saját fájlját")
    # a fájlt megosztva kell megnyitni, hogy a linker is hozzáférhessen
    if "FILE_SHARE_DELETE" not in impl:
        problems.append("src/cards_dll.cpp: a fájlt FILE_SHARE_DELETE-tel kell "
                        "megnyitni (felülírható maradjon)")

    # --- 3) a build szkriptek zárják le a futó játékot ---
    for script in ("build_cards_dll.bat", "build_win.bat"):
        text = read(script)
        if "taskkill" not in text:
            problems.append(
                f"{script}: nincs benne a futó videopoker.exe lezárása "
                "(a DLL lehet zárolt)")
    ps1 = read("build_win.ps1")
    if "Stop-Process" not in ps1:
        problems.append("build_win.ps1: nincs benne a futó játék lezárása")

    if problems:
        for p in problems:
            print("HIBA: " + p)
        return 1

    print("kártyaképek DLL-je: export/import és fájlzár rendben")
    return 0


if __name__ == "__main__":
    sys.exit(main())
