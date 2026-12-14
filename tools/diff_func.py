#!/usr/bin/env python3
"""Compares a function in the built and the original binary and shows the differing instructions.

Usage: diff_func.py <function or address> [binary: main|f|g|i]

Порівнює функцію в зібраному й оригінальному двійковому файлі та показує розбіжні інструкції.

Використання: diff_func.py <функція або адреса> [двійковий файл: main|f|g|i]
"""
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import PARTS, ROOT, all_asm_dirs, asm_entries, read_text  # noqa: E402

TOOLS = Path.home() / 'rrdec-tools'
OBJDUMP = TOOLS / 'bin' / 'mips-linux-gnu-objdump'


def find_func(name, part='main'):
    """Finds a function's address and size: first among all functions (asm and C), then in the splat files
    of every TU of the part.

    Шукає адресу й розмір функції: спершу серед усіх функцій (asm і C), потім у файлах splat
    усіх TU частини."""
    import list_funcs
    for addr, size, fname, *_ in list_funcs.functions(part):
        if fname == name or f'{addr:08X}' == name.upper().removeprefix('0X'):
            return addr, size, fname
    for d in all_asm_dirs(part):
        for p in d.glob('*.s'):
            for ename, size, addr in asm_entries(read_text(p)):
                if addr is not None and (ename == name or f'{addr:08X}' == name.upper().removeprefix('0X')):
                    return addr, size, ename
    sys.exit(f'function {name} not found in the asm of part {part}')


def disasm(data, vram):
    # a separate temporary file for each call: with the shared build/.diff_tmp.bin parallel runs
    # overwrote each other's bytes and gave false mismatch counts
    # окремий тимчасовий файл на кожен виклик: зі спільним build/.diff_tmp.bin паралельні запуски
    # перезаписували байти один одного й давали хибну кількість розбіжностей
    import tempfile
    with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as f:
        f.write(data)
        tmp = f.name
    try:
        out = subprocess.run([str(OBJDUMP), '-D', '-z', '-b', 'binary', '-m', 'mips:3000', '-EL',
                              f'--adjust-vma=0x{vram:X}', tmp], capture_output=True, text=True).stdout
    finally:
        os.unlink(tmp)
    lines = []
    for line in out.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+([0-9a-f]{8})\s+(.*)', line)
        if m:
            lines.append((int(m.group(1), 16), m.group(2), m.group(3).split('#')[0].strip()))
    return lines


def main():
    name = sys.argv[1]
    target = sys.argv[2] if len(sys.argv) > 2 else 'main'
    _, _, _, orig_path, built_path, base = PARTS[target]
    vram, size, fname = find_func(name, target)
    off = vram - base
    orig = (ROOT / orig_path).read_bytes()[off:off + size]
    built = (ROOT / built_path).read_bytes()[off:off + size]
    a, b = disasm(orig, vram), disasm(built, vram)
    diffs = 0
    print(f'{fname} @ {vram:08X}, 0x{size:X} bytes   (original on the left, build on the right)')
    for (addr, wa, ia), (_, wb, ib) in zip(a, b):
        mark = '  ' if wa == wb else '!!'
        if wa != wb:
            diffs += 1
        print(f'{mark} {addr:08X}  {ia:<38} {ib}')
    print(f'\ndiffering instructions: {diffs} of {len(a)}')


if __name__ == '__main__':
    main()
