#!/usr/bin/env python3
"""Removes repeated one-line function prototypes from a header (keeps the first declaration of each name).

Прибирає з заголовка повторні однорядкові прототипи функцій (лишає перше оголошення за назвою)."""
import re, sys
p = sys.argv[1]
lines = open(p, encoding='utf-8').read().split('\n')
PROTO = re.compile(r'^(?!typedef|extern|static|#|//)[\w\s\*]+?\b(\w+)\((?:[^()]|\([^()]*\))*\);\s*(//.*)?$')
seen, out, n = set(), [], 0
for l in lines:
    m = PROTO.match(l)
    if m:
        if m.group(1) in seen:
            n += 1
            continue
        seen.add(m.group(1))
    out.append(l)
s = re.sub(r'\n{3,}', '\n\n', '\n'.join(out))
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('removed', n)
