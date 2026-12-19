#!/usr/bin/env python3
"""deadscan.py DRAFT.c SRC [MAX]: tries a check with an unused result, `if (X == 0) { V = 0; }`, at every statement start.

The compiler drops the dead store only after the first scheduling pass, so the empty branch still splits a block: it
moves loads, changes register priorities and hides constants. DRAFT.c holds the function (FUNC.c), X and V are locals
and parameters (environment: X=expr,expr V=var,var K=shape). Prints the best variants; a winner must still be given a meaning by hand.

Пробує перевірку з невикористаним результатом на початку кожної інструкції. Компілятор викидає мертвий запис лише після
першого планування, тож порожній перехід ділить блок: пересуває читання, змінює пріоритети регістрів, ховає сталі.
Переможця треба осмислити вручну.
"""
import sys, re, os, itertools, multiprocessing as mp
sys.path[:0] = ['tools/match', 'tools']
import mini

P, S = sys.argv[1:3]
MAX = int(sys.argv[3]) if len(sys.argv) > 3 else 4000
F = os.path.basename(P).split('.')[0]
m = mini.Mini(S, F)
m.prep()
B = open(P, encoding='utf-8').read()


def names(sig, body):
    v = []
    for t, star, n in re.findall(r'\b(s32|u32|s16|u16|u8|s8|[A-Z]\w+)\s*(\*?)\s*(?:P32\s+)?(\w+)\s*(?=[,)])', sig):
        v.append((n, bool(star)))
    for ln in re.findall(r'^\s*(?:s32|u32|s16|u16|u8|s8|[A-Z]\w+)\s*\*?\s*(?:P32\s+)?\w+\s*(?:=[^;]*)?;', body, re.M):
        q = re.match(r'\s*(\w+)\s*(\*?)\s*(?:P32\s+)?(\w+)', ln)
        if q[1] not in ('return', 'goto', 'else', 'case', 'break', 'continue'):
            v.append((q[3], bool(q[2])))
    return list(dict.fromkeys(v))


i = [x for x in re.finditer(r'\b%s\([^;{]*\)\s*\{' % F, B)][-1]
sig, st = i.group(0), i.end()
body = B[st:]
V = names(sig, body)
ints = [n for n, p in V if not p][:5]
if os.environ.get('V'):
    ints = os.environ['V'].split(',')
if os.environ.get('X') == 'mem':  # the most used memory operands of the body / найвживаніші операнди з пам'яті
    from collections import Counter
    c = Counter(re.findall(r'\*\([^()]*\*(?: P32\*)?\)\([^()]*\)|\b\w+(?:\[\w+\])?->\w+(?:\.\w+)*(?:\[\w+\])?', body))
    V = [(x, 1) for x, _ in c.most_common(int(os.environ.get('NX', 8)))]
elif os.environ.get('X'):
    V = [(x, 1) for x in os.environ['X'].split(',')]
# K: shape of the check, {x} is the condition operand, {v} the dead variable
K = os.environ.get('K', 'if ({x} == 0) {{ {v} = 0; }}')
# statement starts: after ; { } followed by a newline, outside declarations
pos = [st + x.end() for x in re.finditer(r'[;{}]\s*\n(?=\s*(?!else|case|default|s32|u32|s16|u16|u8|s8|[A-Z]\w+\*? |#|//)\S)', body)]
out = []
for p in pos:
    for x, ptr in V:
        for v in ints:
            if v != x:
                out.append(('%d %s %s :: %s' % (B.count('\n', 0, p) + 1, x, v, B[p:B.index('\n', p)].strip()[:50]),
                            B[:p] + K.format(x=x, v=v) + '\n' + B[p:]))
if len(out) > MAX:
    out = out[::len(out) // MAX + 1]


def one(c):
    r = []
    for (h, _), a in zip(c, m.asm([b for _, b in c])):
        r.append((10**6 if a is None else m.fine(a), h))
    return r


if __name__ == '__main__':
    base = m.fine(m.asm([B])[0])
    print(F, 'base', base, 'positions', len(pos), 'variants', len(out), flush=True)
    # helpers before the function would be redefined, so compile one variant at a time
    # допоміжні функції перед нею було б оголошено повторно, тож по одному варіанту за компіляцію
    step = 1 if re.search(r'^(typedef|static|#define)', B, re.M) else 6
    with mp.get_context('fork').Pool(24) as pool:
        R = sorted(sum(pool.map(one, [out[k:k + step] for k in range(0, len(out), step)]), []))
    for r in R[:8]:
        print(*r)
