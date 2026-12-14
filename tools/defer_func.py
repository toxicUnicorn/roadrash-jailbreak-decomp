#!/usr/bin/env python3
"""Defers a function that does not match: moves its C body to nonmatching/<function>.c
with a note comment and puts INCLUDE_ASM back in its place.

Usage: defer_func.py <function> "<what is left>" [tu]   (tu defaults to gamestate)

tu is a TU name from the splat configs (gamestate, ovl_f…) or its C file (src/ovl_f/ovl_f.c); overlays work too.
Paths are relative to the repository root, whatever the current directory.

Відкладає функцію, що не збігається: переносить її C-тіло в nonmatching/<функція>.c
з коментарем-приміткою і повертає на її місце INCLUDE_ASM.

Використання: defer_func.py <функція> "<що лишилось>" [tu]   (tu за замовчуванням gamestate)

tu — ім'я TU з конфігів splat (gamestate, ovl_f…) або його C-файл (src/ovl_f/ovl_f.c); оверлеї теж підходять.
Шляхи відлічуються від кореня репозиторію, хоч би яким був поточний каталог.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import PARTS, ROOT, c_func_span, read_text, tus, write_text  # noqa: E402

name, note = sys.argv[1], sys.argv[2]
tu = sys.argv[3] if len(sys.argv) > 3 else 'gamestate'
found = [(asm_dir, c_file) for part in PARTS for t, asm_dir, c_file in tus(part)
         if tu.replace('\\', '/').removeprefix('./') in (t, c_file)]
if not found:
    sys.exit(f'defer_func.py: unknown TU {tu}')
asm_dir, c_file = found[0]
path = ROOT / c_file
s = read_text(path)
# only a definition (the line ends with «{»), not a prototype
# лише визначення (рядок закінчується на «{»), не прототип
span = c_func_span(s, name)
if not span:
    sys.exit(f'defer_func.py: definition of {name} not found in {c_file}')
i, j = span[0], span[1] + 1
write_text(ROOT / 'nonmatching' / f'{name}.c', f'// {note}\n' + s[i:j])
s = s[:i] + f'INCLUDE_ASM("{asm_dir}", {name});\n' + s[j:]
write_text(path, s)
