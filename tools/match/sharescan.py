# sharescan.py DRAFT.c SRC.c FUNC [2]: score every draft where two local s32/u32 variables are one variable
# sharescan.py ЧЕРНЕТКА.c ДЖЕРЕЛО.c ФУНКЦІЯ [2]: оцінити чернетки, де дві локальні змінні s32/u32 — одна змінна
# (2 — also merge two pairs at once / також зливати дві пари разом)
import sys, re, itertools, os
sys.path[:0] = [os.path.dirname(__file__), 'tools']
import mini
from concurrent.futures import ThreadPoolExecutor

P, S, F = sys.argv[1:4]
m = mini.Mini(S, F); m.prep()
DECL = re.compile(r'^([ \t]*)(?:register )?(s32|u32|int) (\w+)( = [^;]+)?;[^\n]*\n', re.M)

def body(t):
    i = re.search(r'^[\w* ]+\b%s\([^;]*?\) \{' % F, t, re.M).end()
    return i, t.index('\n}\n', i) + 1

def lift(t):
    """Unique names for every local, declarations moved to the top, initialisers become assignments."""
    i, j = body(t); b = t[i:j]; names = {}; tops = []
    while True:
        d = DECL.search(b)
        if not d: break
        n = d[3]; k = names.get(n, 0); names[n] = k + 1; u = n if k == 0 else '%s_%d' % (n, k + 1)
        dep = 0; e = len(b)
        for x in range(d.end(), len(b)):
            if b[x] == '{': dep += 1
            elif b[x] == '}':
                dep -= 1
                if dep < 0: e = x; break
        rest = re.sub(r'(?<![\w.>])%s\b' % n, u, b[d.end():e]) if u != n else b[d.end():e]
        head = '%s@D %s%s;\n' % (d[1], u, d[4]) if d[4] else ''
        b = b[:d.start()] + head + rest + b[e:]; tops.append((d[2], u))
    return t[:i], b, t[j:], tops

def emit(pre, b, post, tops):
    """Assignments from initialisers go after the declarations of their block."""
    L = b.split('\n'); out = []; pend = []
    for l in L:
        if '@D ' in l: pend.append(l.replace('@D ', '')); continue
        if pend and not re.match(r'\s*(?:const )?[\w]+\*?( P32\*)* \*?\w+(\[\w*\])*( = .*)?;\s*(//.*)?$', l) and l.strip(): out += pend; pend = []
        out.append(l)
    return pre + '\n' + ''.join('    %s %s;\n' % x for x in tops) + '\n'.join(out) + post

def merge(p, a, c):
    pre, b, post, tops = p
    return pre, re.sub(r'(?<![\w.>])%s\b' % c, a, b), post, [x for x in tops if x[1] != c]

p = lift(open(P, encoding='utf-8').read())
V = [('lifted', emit(*p))]; N = [x[1] for x in p[3]]
prs = list(itertools.combinations(N, 2))
for a, c in prs: V.append(('%s=%s' % (a, c), emit(*merge(p, a, c))))
if len(sys.argv) > 4:
    for (a, c), (d, e) in itertools.combinations(prs, 2):
        if len({a, c, d, e}) == 4: V.append(('%s=%s %s=%s' % (a, c, d, e), emit(*merge(merge(p, a, c), d, e))))
def sc(v):
    try: return m.fine(m.asm([v[1]])[0]), v[0]
    except Exception: return 10**6, v[0]
with ThreadPoolExecutor(12) as ex: R = sorted(ex.map(sc, V), key=lambda x: (x[0] is None, x[0]))
print([r for r in R if r[1] == 'lifted'], len(V))
for s, n in R[:15]: print(s, n)
