#!/usr/bin/env python3
"""Informational check of the NM image: counts the jal instructions whose target is not a symbol of their own
module or of the EXE. The count should be the same as for the original build (compare
python3 tools/nm_jalcheck.py build_nm with the same files from build/): the original also has such «targets» —
data that decodes as jal, and calls into overlays to addresses without a symbol.

Довідкова перевірка NM-образу: рахує інструкції jal, ціль яких — не символ власного модуля чи EXE.
Кількість має бути такою самою, як в оригінальній збірці (порівняйте python3 tools/nm_jalcheck.py build_nm
із тими самими файлами з build/): в оригіналі теж є такі «цілі» — дані, що декодуються як jal, і виклики
в оверлеї за адресами без символу."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import MODULES, map_symbols  # noqa: E402


# Checks that every jal in the NM binaries leads to a symbol (function start) of its own module or the EXE.
# Перевіряє, що кожен jal у двійкових файлах NM-збірки веде на символ (початок функції) свого модуля або EXE.
def syms(p):
    return {a: name for a, name in map_symbols(p)}


d = sys.argv[1]
exe = syms(f'{d}/{MODULES["main"][0]}')
mods = [(binf, mp.removesuffix('.map'), base, hdr) for mp, binf, hdr, base in MODULES.values()]
for binf, mp, base, hdr in mods:
    own = syms(f'{d}/{mp}.map')
    ok = set(own) | set(exe)
    data = open(f'{d}/{binf}', 'rb').read()[hdr:]
    bad = {}
    tot = 0
    for i in range(0, len(data) - 3, 4):
        w = int.from_bytes(data[i:i+4], 'little')
        if w >> 26 == 3:
            t = 0x80000000 | ((w & 0x3FFFFFF) << 2)
            if not (0x80010000 <= t < 0x800D0000):
                continue
            tot += 1
            if t not in ok:
                bad.setdefault(t, []).append(base + i)
    print(f'{binf}: jal {tot}, to unknown addresses {sum(map(len, bad.values()))} ({len(bad)} targets)')
    for t, at in sorted(bad.items())[:8]:
        print(f'   0x{t:08X} ← {", ".join(hex(a) for a in at[:3])}')
