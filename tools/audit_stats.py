#!/usr/bin/env python3
"""How many non-matching functions (NON_MATCHING drafts) have been checked against asm for meaning.

The mark is a comment «// Checked against asm <date>: …» in the comment block above the function definition.
«fixed» in the mark means the check found and fixed a semantic error.

  python3 -I tools/audit_stats.py          — summary by part
  python3 -I tools/audit_stats.py -v g     — list of unchecked functions in a part

Скільки незбіжних функцій (NON_MATCHING-чернеток) звірено з asm на зміст.

Позначка — коментар «// Checked against asm <date>: …» (англійський двійник рядка «// Звірено з asm <дата>: …»)
у блоці коментарів над визначенням функції. «fixed» у позначці (у двійнику — «виправлено») означає,
що звірка знайшла й виправила змістову помилку.

  python3 -I tools/audit_stats.py          — підсумок за частинами
  python3 -I tools/audit_stats.py -v g     — список незвірених функцій частини
"""
import re
import subprocess
import sys
from pathlib import Path

PARTS = ['main', 'f', 'g', 'i']
PSYQ = (0x8004032C, 0x80052208) # crt0 and libraries — not game code (as in list_funcs.py) / crt0 і бібліотеки — не код гри (як у list_funcs.py)


def todo(part):
    out = subprocess.run([sys.executable, '-I', 'tools/list_funcs.py', part, '--todo'],
                         capture_output=True, text=True, check=True).stdout
    res = []
    for l in out.splitlines():
        f = l.split()
        if len(f) >= 5:
            addr = int(f[0], 16)
            if part == 'main' and PSYQ[0] <= addr < PSYQ[1]:
                continue
            res.append((f[-1], int(f[1], 16)))
    return res


def marks():
    """Function name → mark text (or None).

    назва функції → текст позначки (або None)."""
    # the marker stands at the start of a NON_MATCHING block (before typedef/extern) — we attribute it
    # to the first function definition after it in the same block
    # позначка стоїть на початку блоку NON_MATCHING (перед typedef/extern) — приписуємо її
    # першому визначенню функції після неї в тому самому блоці
    res = {}
    defn = re.compile(r'^(?!typedef|extern|INCLUDE|#|//|return|if\b)[A-Za-z_][\w \*]*?\b(\w+)\([^;]*$')
    for p in list(Path('src').glob('*.c')) + list(Path('src').glob('ovl_*/*.c')):
        pending = None
        for l in p.read_text(encoding='utf-8', errors='replace').splitlines():
            if 'Checked against asm' in l:
                pending = l.split('Checked against asm', 1)[1].strip()
            elif l.startswith(('#endif', '#else')):
                pending = None
            elif pending:
                m = defn.match(l)
                if m and not l.lstrip().startswith('static inline'):
                    res[m.group(1)] = pending
                    pending = None
    return res


def main():
    verbose = '-v' in sys.argv
    only = [a for a in sys.argv[1:] if a in PARTS]
    mk = marks()
    tot = [0, 0, 0, 0, 0]
    print(f'{"part":8} {"funcs":>8} {"checked":>8} {"fixed":>10}  bytes checked')
    for part in only or PARTS:
        fs = todo(part)
        done = [(n, s) for n, s in fs if mk.get(n)]
        fixed = [n for n, _ in done if 'fixed' in mk[n]]
        b, bd = sum(s for _, s in fs), sum(s for _, s in done)
        print(f'{part:8} {len(fs):8} {len(done):8} {len(fixed):10}  {bd}/{b} ({100 * bd / max(b, 1):.0f}%)')
        for k, v in enumerate((len(fs), len(done), len(fixed), bd, b)):
            tot[k] += v
        if verbose:
            for n, s in fs:
                if not mk.get(n):
                    print(f'   {n} (0x{s:X})')
    if not only:
        print(f'{"total":8} {tot[0]:8} {tot[1]:8} {tot[2]:10}  {tot[3]}/{tot[4]} ({100 * tot[3] / max(tot[4], 1):.0f}%)')


if __name__ == '__main__':
    main()
