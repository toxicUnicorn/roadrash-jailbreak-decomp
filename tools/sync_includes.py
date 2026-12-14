#!/usr/bin/env python3
"""Syncs the INCLUDE_ASM lines in C files with what splat has just generated.

For each TU, removes INCLUDE_* for files that no longer exist and inserts INCLUDE_ASM for new
functions in address order (after the nearest preceding function). Leaves decompiled C code alone.
Usage: sync_includes.py [main|f|g|i]   (no argument means all parts)

Узгоджує рядки INCLUDE_ASM у C-файлах з тим, що зараз згенерував splat.

Для кожного TU прибирає INCLUDE_* на файли, яких більше немає, і вставляє INCLUDE_ASM для нових
функцій у порядку адрес (після найближчої попередньої функції). Декомпільований C-код не чіпає.
Використання: sync_includes.py [main|f|g|i]   (без аргументу — усі частини)
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ASM_ADDR, PARTS, ROOT, asm_text_section, read_text, tus, write_text

NONMATCH = re.compile(r'^nonmatching (\w+)', re.M)
INC = re.compile(r'^INCLUDE_(ASM|RODATA)\("([^"]+)", (\w+)\);\s*$')
DEF = re.compile(r'^[\w\s\*]+?\b(\w+)\([^;]*\)\s*\{\s*$')


def sync(asm_dir, c_file):
    asm_path = ROOT / asm_dir
    cp = ROOT / c_file
    if not cp.exists() or not asm_path.exists():
        return
    files, funcs = {}, {}
    for p in asm_path.glob('*.s'):
        text = read_text(p)
        a = ASM_ADDR.search(text)
        if not a:
            continue
        files[p.stem] = int(a.group(1), 16)
        m = NONMATCH.search(asm_text_section(text))
        if m and m.group(1) == p.stem and not p.stem.startswith(('D_', 'jtbl_')):
            funcs[p.stem] = files[p.stem]

    out, present, removed = [], set(), 0
    for line in read_text(cp).split('\n'):
        m = INC.match(line)
        if m and m.group(2) == asm_dir and m.group(3) not in files:
            removed += 1
            continue
        if m:
            present.add(m.group(3))
        d = DEF.match(line)
        if d:
            present.add(d.group(1))
        out.append(line)

    def addr_of_line(line):
        m = INC.match(line)
        d = DEF.match(line)
        name = m.group(3) if m else (d.group(1) if d else None)
        return files.get(name) if name else None

    missing = sorted((a, n) for n, a in funcs.items() if n not in present)
    for a, name in missing:
        best = None
        for i, line in enumerate(out):
            la = addr_of_line(line)
            if la is not None and la < a:
                best = i
        pos = (best if best is not None else 0) + 1
        if best is not None and DEF.match(out[best]):
            while pos < len(out) and out[pos] != '}':
                pos += 1
            pos += 1
        out[pos:pos] = ['', f'INCLUDE_ASM("{asm_dir}", {name});']
    write_text(cp, re.sub(r'\n{3,}', '\n\n', '\n'.join(out)))
    if removed or missing:
        print(f'{c_file}: removed {removed}, added {len(missing)}')


def main():
    for part in ([sys.argv[1]] if len(sys.argv) > 1 else PARTS):
        for _, asm_dir, c_file in tus(part):
            sync(asm_dir, c_file)


if __name__ == '__main__':
    main()
