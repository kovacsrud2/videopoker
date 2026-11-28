#!/usr/bin/env python3
"""Ellenőrzi, hogy a Code::Blocks projekt MINDEN célja statikusan linkel,
valamint hogy a projekt MINDEN forrásfájlt tartalmaz (fordít).

Ha egy .cpp kimarad a .cbp-ből, a Code::Blocks nem fordítja le, és a linker
„undefined reference” hibát ad (ez történt a secure_store.cpp-vel is).

Ha egy cél (pl. Debug) nem statikus, az exe önálló indításakor hiányzó
MinGW-s DLL-eket jelez (libgcc_s_seh-1.dll, libstdc++-6.dll).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Csak Linuxon (X11) használt belépési pont - Windowson a win32_main.cpp.
LINUX_ONLY = {"main.cpp"}

REQUIRED = ["-static", "-static-libgcc", "-static-libstdc++"]

# A kartyakepek a build utan kerulnek az exe-be (post-build), kulonben a jatek
# nem talalna oket.
REQUIRED_POSTBUILD = "build_cards_resource.bat"


def unit_path(name):
    """A .cbp-ben a források Windows-os elválasztóval szerepelnek (src\\x.cpp)."""
    return "src" + chr(92) + name


def unit_re():
    return r'<Unit filename="src' + chr(92) * 2 + r'([^"]+)"'


def main(path="videopoker.cbp"):
    try:
        src = open(path, encoding="utf-8").read()
    except OSError as exc:
        print(f"HIBA: nem olvashato: {path} ({exc})")
        return 1

    targets = re.findall(r'<Target title="([^"]+)">(.*?)</Target>', src, re.S)
    if not targets:
        print(f"HIBA: nincs cel a projektben: {path}")
        return 1

    problems = []
    for name, body in targets:
        linker = re.search(r"<Linker>(.*?)</Linker>", body, re.S)
        opts = linker.group(1) if linker else ""
        missing = [o for o in REQUIRED if f'<Add option="{o}" />' not in opts]
        if missing:
            problems.append((name, missing))
        if REQUIRED_POSTBUILD not in body:
            problems.append((name, [f"post-build: {REQUIRED_POSTBUILD}"]))

    if problems:
        for name, missing in problems:
            print(f"HIBA: a(z) {name} celbol hianyzik: {', '.join(missing)}")
        print("     (kulonben az exe onallo inditasakor DLL-hiany lep fel)")
        return 1

    # --- minden src/*.cpp benne van-e a projektben? ---
    units = set(re.findall(r'<Unit filename="src\\([^"]+)"', src))
    src_dir = os.path.join(ROOT, "src")
    missing_units = [
        name for name in sorted(os.listdir(src_dir))
        if name.endswith(".cpp") and name not in units and name not in LINUX_ONLY
    ]
    if missing_units:
        for name in missing_units:
            print(f"HIBA: a src/{name} nincs benne a {path}-ben "
                  "(nem fordul le -> undefined reference)")
        return 1
    # a Linux-only fájlok Windowson ne forduljanak (target="none")
    for name in sorted(LINUX_ONLY):
        blocks = re.findall(
            r'<Unit filename="' + re.escape(unit_path(name)) + r'">(.*?)</Unit>',
            src, re.S)
        if not blocks or not all('target="none"' in b for b in blocks):
            print(f"HIBA: a src/{name} (Linux-only) Windowson is fordítódna "
                  '-> <Option target="none" /> kell')
            return 1
    stale = [u for u in units if not os.path.exists(os.path.join(ROOT, "src", u))]
    if stale:
        for name in sorted(stale):
            print(f"HIBA: a {path}-ben szerepel a src/{name}, de a fájl nem "
                  "létezik (a Code::Blocks hibát jelez)")
        return 1

    names = ", ".join(name for name, _ in targets)
    print(f"{path}: statikus linkeles es beagyazott kepek rendben ({names})")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
