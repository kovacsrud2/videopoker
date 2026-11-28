#!/usr/bin/env python3
"""Ellenőrzi, hogy a Code::Blocks projekt MINDEN célja statikusan linkel.

Ha egy cél (pl. Debug) nem statikus, az exe önálló indításakor hiányzó
MinGW-s DLL-eket jelez (libgcc_s_seh-1.dll, libstdc++-6.dll).
"""
import re
import sys

REQUIRED = ["-static", "-static-libgcc", "-static-libstdc++"]

# A kartyakepek a build utan kerulnek az exe-be (post-build), kulonben a jatek
# nem talalna oket.
REQUIRED_POSTBUILD = "build_cards_resource.bat"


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

    names = ", ".join(name for name, _ in targets)
    print(f"{path}: statikus linkeles es beagyazott kepek rendben ({names})")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
