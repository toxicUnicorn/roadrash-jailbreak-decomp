"""Converts a function from `u8* r` to `Racer* r` (or another struct: --struct Name --header include/x.h):
raw `*(T*)(r + 0xOFF)` → `r->field`.

  python tools/racer_conv.py <file.c> <function> [<variable>=r] [--dry]

A field is substituted only when Racer (include/game.h) has a field of the same type at that offset
(s32/u32 are not mixed: signedness changes comparisons). Other raw accesses become
`*(T*)((u8*)r + 0xOFF)`, other arithmetic on r becomes `(u8*)r + …`, indexing becomes `((u8*)r)[…]`.
After the conversion always run `make` (4×OK) and tools/nm_link_check.sh.

Переводить функцію з `u8* r` на `Racer* r` (або іншу структуру: --struct Name --header include/x.h):
сирі `*(T*)(r + 0xOFF)` → `r->поле`.

  python tools/racer_conv.py <файл.c> <функція> [<змінна>=r] [--dry]

Поле підставляється, лише коли в Racer (include/game.h) на цьому зміщенні є поле того самого
типу (s32/u32 не змішуються: від знаковості залежать порівняння). Решта сирих звертань стає
`*(T*)((u8*)r + 0xOFF)`, інша арифметика з r — `(u8*)r + …`, індексація — `((u8*)r)[…]`.
Після перетворення обов'язково `make` (4×OK) і tools/nm_link_check.sh.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ROOT, c_func_span  # noqa: E402

CAST_LOADS = '--cast-loads' in sys.argv


def _opt(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


STRUCT = _opt('--struct', 'Racer')
HEADER = _opt('--header', 'include/game.h')
SIZES = {'s8': 1, 'u8': 1, 's16': 2, 'u16': 2, 's32': 4, 'u32': 4}


def racer_fields():
    if STRUCT != 'Racer':
        return struct_fields(STRUCT, HEADER)
    """{(offset, type): field expression} for the scalar fields and array elements of Racer.

    {(зміщення, тип): вираз поля} для скалярних полів і елементів масивів Racer."""
    return struct_fields('Racer', 'include/game.h', racer_extra=True)


def struct_fields(name, header, racer_extra=False):
    src = (ROOT / header).read_text(encoding='utf-8')
    end = src.index('} ' + name + ';')
    start = src.rindex('typedef struct', 0, end)
    body = src[start:end]
    out = {}

    def add_to(out, off, typ, name, dims):
        size = SIZES.get(typ, 4)
        if not dims:
            out.setdefault((off, typ), name)
            return
        total = 1
        for d in dims:
            total *= d
        for k in range(total):
            idx, rem = [], k
            for d in reversed(dims):
                idx.append(rem % d); rem //= d
            out.setdefault((off + k * size, typ), name + ''.join(f'[{i}]' for i in reversed(idx)))

    stack = [[]] # fields of the current nesting level: [(key, name)] / поля поточного рівня вкладеності: [(ключ, назва)]
    for line in body.splitlines()[1:]:
        s = line.split('//')[0].strip()
        lead = re.match(r'/\*\s*0x([0-9A-Fa-f]+)\s*\*/\s*', s)
        rest = s[lead.end():] if lead else s
        if not rest:
            continue
        if rest.startswith(('union', 'struct')) and rest.endswith('{'):
            stack.append([]); continue
        m = re.match(r'}\s*(\w+)\s*;', rest)
        if m:
            inner = stack.pop()
            stack[-1] += [(k, m.group(1) + '.' + v) for k, v in inner]
            continue
        if not lead or ':' in rest:
            continue
        m = re.match(r'(?:struct\s+)?(\w+\s*\**)\s*(.*);', rest)
        if not m:
            continue
        off = int(lead.group(1), 16); typ = m.group(1).replace(' ', '')
        if typ not in SIZES and not typ.endswith('*'):
            continue
        size = SIZES.get(typ, 4)
        for i, n in enumerate(x.strip() for x in m.group(2).split(',')):
            dm = re.match(r'(\w+)((?:\[[^\]]+\])*)$', n)
            if not dm or dm.group(1).startswith('pad'):
                continue
            dims = [int(eval(d)) for d in re.findall(r'\[([^\]]+)\]', dm.group(2))]
            tmp = {}
            add_to(tmp, off + i * size, typ, dm.group(1), dims)
            stack[-1] += list(tmp.items())
    for k, v in stack[0]:
        out.setdefault(k, v)
    if not racer_extra:
        return out
    # u238.anim is nested twice: union u238 { struct { … } anim; }
    # u238.anim вкладений двічі: union u238 { struct { … } anim; }
    for i, n in enumerate(('phase', 'grp', 'step')):
        out[(0x238 + i, 'u8')] = f'u238.anim.{n}'
    out[(0x23B, 's8')] = 'u238.anim.slot'
    out[(0x238, 'u32')] = 'u238.flags'
    out[(0x168, 'u32')] = 'route.key'
    out[(0x16C, 's32')] = 'route.dir'
    out[(0x170, 's32')] = 'route.pos'
    for i, (n, t) in enumerate((('list', 'Ent20List*'), ('route', 'RouteEnt*'), ('seg', 'RouteSeg*'), ('node', 'RouteNode*'))):
        out[(0x148 + i * 4, t)] = 'at.' + n
    out[(0x160, 'Ent12*')] = 'at.grp'
    out[(0x164, 'Ent12*')] = 'at.item'
    out[(0x184, 'u32')] = 'u184.flags'
    out[(0x184, 's32')] = 'u184.v'
    out[(0x158, 's32')] = 'at.unk10'
    out[(0x15C, 's32')] = 'at.unk14'
    out[(0x25C, 'u32')] = 'u25C.animClass'
    out[(0x25C, 's32')] = 'u25C.rpm'
    return out


def func_span(text, name):
    span = c_func_span(text, name)
    if not span:
        sys.exit(f'{name}: definition not found')
    return span


def convert(code, var, fields):
    n_field = n_raw = 0
    sig_end = code.index('{')
    sig, body = code[:sig_end], code[sig_end:]
    sig2 = re.sub(r'\bu8\*\s*' + var + r'\b', STRUCT + '* ' + var, sig)
    if sig2 == sig and not re.search(r'\b' + STRUCT + r'\*\s*' + var + r'\b', sig):
        # local variable: u8* v; / u8* v = (u8*)…; assignment (u8*)… → (Racer*)…
        # локальна змінна: u8* v; / u8* v = (u8*)…; присвоєння (u8*)… → (Racer*)…
        body2 = re.sub(r'\bu8\*(\s*)' + var + r'\b(?=\s*[;=])', STRUCT + r'*\1' + var, body, 1)
        if body2 == body:
            sys.exit(f'no parameter or local u8* {var}')
        body = re.sub(r'(\b' + var + r'\s*=\s*)\(u8\*\)', r'\1(' + STRUCT + '*)', body2)
        body = re.sub(r'\breturn ' + var + r';', f'return (u8*){var};', body)

    def raw(m):
        nonlocal n_field, n_raw
        typ, off = m.group(1).replace(' ', ''), int(m.group(2), 16)
        f = fields.get((off, typ))
        rest0 = m.string[m.end():].lstrip()
        if not f and typ in SIZES and rest0.startswith('=') and not rest0.startswith('=='):
            # a plain store: signedness does not affect sb/sh/sw — a field of the same size fits
            # простий запис: знаковість не впливає на sb/sh/sw — підходить поле того самого розміру
            for (o, t), v in fields.items():
                if o == off and t in SIZES and SIZES[t] == SIZES[typ]:
                    f = v
                    break
        if not f and typ in SIZES and CAST_LOADS:
            same = [v for (o, t), v in fields.items() if o == off and t in SIZES and SIZES[t] == SIZES[typ]]
            if same:
                n_field += 1
                return f'({typ}){var}->{same[0]}'
        if not f and typ.endswith('*'):
            # a pointer field of another type: substituted for reads only, with a cast to the type of the access
            # поле-покажчик іншого типу: підставляємо лише для читання, з перетворенням на тип доступу
            ptr = [v for (o, t), v in fields.items() if o == off and t.endswith('*')]
            rest = m.string[m.end():].lstrip()
            lvalue = (rest.startswith('=') and not rest.startswith('==')) or rest[:2] in ('++', '--') \
                or re.match(r'[-+*/|&^]=', rest[:2]) or m.string[:m.start()].rstrip().endswith('&')
            if ptr and not lvalue:
                n_field += 1
                return f'(({typ}){var}->{ptr[0]})'
        if f:
            n_field += 1
            return f'{var}->{f}'
        n_raw += 1
        return f'*({m.group(1)}*)((u8*){var} + {m.group(2)})'

    body = re.sub(r'\*\((\w+\s*\**)\*\)\((?:\(u8\*\))?' + var + r' \+ (0x[0-9A-Fa-f]+|\d+)\)', raw, body)
    def addr(m):
        nonlocal n_field
        typ, off = m.group(1).replace(' ', ''), int(m.group(2), 16)
        f = fields.get((off, typ))
        if not f and typ in SIZES:
            same = [v for (o, t), v in fields.items() if o == off and t in SIZES and SIZES[t] == SIZES[typ]]
            if same:
                n_field += 1
                return f'({typ}*)&{var}->{same[0]}'
        if not f:
            return m.group(0)
        n_field += 1
        return f'&{var}->{f}'

    body = re.sub(r'(?<!\*)\((\w+\s*\**)\*\)\(\(u8\*\)' + var + r' \+ (0x[0-9A-Fa-f]+)\)', addr, body)

    def idx(m):
        nonlocal n_field, n_raw
        f = fields.get((int(m.group(1), 16), 'u8'))
        if f:
            n_field += 1
            return f'{var}->{f}'
        n_raw += 1
        return f'((u8*){var})[{m.group(1)}]'

    body = re.sub(r'(?<![\w.>])' + var + r'\[(0x[0-9A-Fa-f]+)\]', idx, body)
    body = re.sub(r'(?<![\w.>)])(?<!\(u8\*\))' + var + r' \+ ', f'(u8*){var} + ', body)
    body = re.sub(r'(?<![\w.>])' + var + r'\[', f'((u8*){var})[', body)
    return sig2 + body, n_field, n_raw


def main():
    args = []
    skip = False
    for a in sys.argv[1:]:
        if skip:
            skip = False
        elif a in ('--struct', '--header'):
            skip = True
        elif not a.startswith('--'):
            args.append(a)
    path, name = Path(args[0]), args[1]
    var = args[2] if len(args) > 2 else 'r'
    text = path.read_text(encoding='utf-8')
    a, b = func_span(text, name)
    new, nf, nr = convert(text[a:b], var, racer_fields())
    print(f'{name}: fields {nf}, raw left {nr}')
    if '--dry' in sys.argv:
        print(new)
    else:
        path.write_text(text[:a] + new + text[b:], encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
