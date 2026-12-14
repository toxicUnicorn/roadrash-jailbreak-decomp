#!/usr/bin/env python3
"""Renames overlay functions (rename.js skips them: overlay addresses are shared).

List line: `<f|g|i> <NewName> <hex address>`. The old name is func_<ADDRESS>.
Updates symbol_addrs_ovl_<x>.txt (keeping size: and other attributes), replaces the name as a whole word
in src/ovl_<x>/*.c, src/ovl_<x>/*.h and include/*.h. Leaves other overlays and the EXE alone: a different function
may live at the same address there. Afterwards: make split and touch src/*.c src/ovl_*/*.c.

  python3 -I tools/rename_ovl.py names.txt

Перейменовує функції оверлеїв (rename.js їх пропускає: адреси оверлеїв спільні).

Рядок списку: `<f|g|i> <НоваНазва> <адреса hex>`. Старе ім'я — func_<АДРЕСА>.
Оновлює symbol_addrs_ovl_<x>.txt (зберігає size: та інші атрибути), замінює ім'я цілим словом
у src/ovl_<x>/*.c, src/ovl_<x>/*.h і include/*.h. Інших оверлеїв і EXE не чіпає: там за тією самою адресою
може бути інша функція. Після цього: make split і touch src/*.c src/ovl_*/*.c.

  python3 -I tools/rename_ovl.py names.txt
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ROOT, read_text, write_text  # noqa: E402

items = [l.split() for l in read_text(sys.argv[1]).splitlines() if l.strip() and not l.startswith('#')]
by_part = {}
for part, name, addr in items:
    by_part.setdefault(part, []).append((name, addr.upper()))

for part, lst in by_part.items():
    sf = ROOT / f'symbol_addrs_ovl_{part}.txt'
    lines = read_text(sf).splitlines()
    for name, addr in lst:
        pat = re.compile(rf'^\w+ = 0x{addr};(.*)$')
        for k, l in enumerate(lines):
            m = pat.match(l)
            if m:
                lines[k] = f'{name} = 0x{addr};{m.group(1)}'
                break
        else:
            lines.append(f'{name} = 0x{addr}; // type:func')
    write_text(sf, '\n'.join(lines) + '\n')

    files = list((ROOT / f'src/ovl_{part}').glob('*.[ch]')) + list((ROOT / 'include').glob('*.h'))
    for p in files:
        t = read_text(p)
        n = t
        for name, addr in lst:
            n = re.sub(rf'\bfunc_{addr}\b', name, n)
        if n != t:
            write_text(p, n)
            print(f'{p.relative_to(ROOT).as_posix()}: updated')
