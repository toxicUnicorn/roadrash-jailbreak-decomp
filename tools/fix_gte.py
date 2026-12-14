#!/usr/bin/env python3
"""Replaces GTE instructions in splat asm with .word carrying the exact encoding.

spimdisasm shows, e.g., 0x4A198001 as «rtps», but the gte_macros.inc macro
assembles the canonical 0x4A180001 and the build stops matching. So the word is
taken straight from the comment spimdisasm puts before each instruction.

Замінює GTE-інструкції в asm від splat на .word з точним кодуванням.

spimdisasm показує, наприклад, 0x4A198001 як «rtps», але макрос із gte_macros.inc
збирає канонічне 0x4A180001, і збірка перестає збігатися. Тому беремо слово
просто з коментаря, який spimdisasm ставить перед кожною інструкцією.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GTE_OPS = set(re.findall(r'^\.macro\s+(\w+)', (ROOT / 'include/gte_macros.inc').read_text(encoding='utf-8'), re.M))
GTE_OPS.discard('cop2op')

LINE = re.compile(r'^(\s*/\* [0-9A-F]+ [0-9A-F]{8} ([0-9A-F]{8}) \*/\s+)(\w+)(\s*)$')


def fix_file(path):
    lines = path.read_text(encoding='utf-8').splitlines(keepends=True)
    changed = 0
    for i, line in enumerate(lines):
        m = LINE.match(line.rstrip('\n'))
        if not m or m.group(3) not in GTE_OPS:
            continue
        b = bytes.fromhex(m.group(2))
        word = int.from_bytes(b, 'little')
        lines[i] = f'{m.group(1)}.word 0x{word:08X} /* {m.group(3)} */\n'
        changed += 1
    if changed:
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(''.join(lines))
    return changed


def main():
    dirs = [pathlib.Path(p) for p in sys.argv[1:]] or [ROOT / 'asm']
    total = 0
    for d in dirs:
        for p in d.rglob('*.s'):
            total += fix_file(p)
    print(f'fix_gte: replaced {total} GTE instructions')


if __name__ == '__main__':
    main()
