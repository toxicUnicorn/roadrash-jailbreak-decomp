#!/usr/bin/env python3
"""For functions of the main EXE, shows the lowest and highest rodata address they reference
(main EXE rodata: 0x80010744..0x800116B8). Helps find rodata boundaries between TUs.
Usage: rodata_refs.py [from] [to]

Для функцій головного EXE показує мінімальну й максимальну адресу rodata, на яку вони посилаються
(rodata головного EXE: 0x80010744..0x800116B8). Допомагає знайти межу rodata між TU.
Використання: rodata_refs.py [від] [до]"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ASM_ADDR, ROOT, asm_text_section, read_text  # noqa: E402

ASM = ROOT / 'asm/nonmatchings' # all TUs of the main EXE / усі TU головного EXE
RO_LO, RO_HI = 0x80010744, 0x800116B8
lo = int(sys.argv[1], 16) if len(sys.argv) > 1 else 0
hi = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0xFFFFFFFF
rows = []
for p in ASM.glob('*/*.s'):
    text = read_text(p)
    body = asm_text_section(text)
    a = ASM_ADDR.search(body)
    if not a:
        continue
    addr = int(a.group(1), 16)
    refs = [int(x, 16) for x in re.findall(r'%(?:hi|lo)\((?:D|jtbl)_([0-9A-F]{8})\)', text)]
    # rodata that splat moved into this function's file also counts as referenced by it
    # rodata, яку splat переніс у файл цієї функції, теж зараховуємо до її посилань
    refs += [int(x, 16) for x in re.findall(r'^dlabel (?:D|jtbl)_([0-9A-F]{8})', text, re.M)]
    refs = [r for r in refs if RO_LO <= r < RO_HI]
    if refs and lo <= addr < hi:
        rows.append((addr, p.stem, min(refs), max(refs)))
for addr, name, a, b in sorted(rows):
    print(f'{addr:08X} {name:28} rodata {a:08X}..{b:08X}')
