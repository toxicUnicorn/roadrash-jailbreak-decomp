#!/usr/bin/env python3
"""Compact asm listing of functions (address + instruction): show_asm.py [-p main|f|g|i] name...

Компактний вивід asm функцій (адреса + інструкція): show_asm.py [-p main|f|g|i] ім'я...  """
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ASM_INSN, asm_files, read_text  # noqa: E402

args = sys.argv[1:]
part = 'main'
if args[:1] == ['-p']:
    part, args = args[1], args[2:]
for name in args:
    found = asm_files(part, name)
    if not found:
        sys.exit(f'{name}: no {name}.s in the asm of part {part}')
    p = found[0]
    print(f'==== {name}')
    for line in read_text(p).splitlines():
        m = ASM_INSN.match(line)
        if m:
            print(f'{m.group(1)[-5:]} {m.group(3)}')
        elif re.match(r'\s*\.L[0-9A-F]+:', line):
            print(line.strip())
        elif re.search(r'\.(asciz|word|byte|short)', line) and '/*' in line:
            print('   ' + re.sub(r'/\*.*?\*/', '', line).strip())
