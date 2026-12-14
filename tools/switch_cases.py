# switch_cases.py asm.s — interprets a function that is one big switch, taken from splat assembly (argument in
# a0, result in v0), and prints the case values grouped by result, in the order in which the result blocks
# appear in the asm. The output is a starting point for writing the switch in C.
# switch_cases.py asm.s — інтерпретує функцію, що є одним великим switch, з асемблера splat (аргумент в a0,
# результат у v0) і друкує значення case, згруповані за результатом, у тому порядку, в якому блоки
# результатів ідуть в asm. З цього виводу зручно починати писати switch на C.
import re, sys

lines = open(sys.argv[1], encoding='utf-8').read().splitlines()
ins = []
labels = {}
for l in lines:
    m = re.match(r'\s*\.(L[0-9A-F]+):', l)
    if m:
        labels[m.group(1)] = len(ins)
        continue
    m = re.match(r'\s*/\* \w+ (\w+) \w+ \*/\s+(\w+)\s*(.*)$', l)
    if m:
        ins.append((int(m.group(1), 16), m.group(2), m.group(3).strip()))

def val(regs, s):
    s = s.strip()
    if s.startswith('$'):
        return regs.get(s[1:], 0)
    m = re.match(r'\((0x[0-9A-Fa-f]+) >> 16\)', s)
    if m:
        return int(m.group(1), 16) >> 16
    m = re.match(r'\((0x[0-9A-Fa-f]+) & 0xFFFF\)', s)
    if m:
        return int(m.group(1), 16) & 0xFFFF
    m = re.match(r'%hi\((\w+)\)', s)
    if m:
        return ('hi', m.group(1))
    m = re.match(r'%lo\((\w+)\)', s)
    if m:
        return ('lo', m.group(1))
    return int(s, 0) & 0xFFFFFFFF

def sx16(x):
    return x - 0x10000 if x & 0x8000 else x

def run(a0):
    regs = {'zero': 0, 'a0': a0}
    pc = 0
    cmps = []
    steps = 0
    while True:
        steps += 1
        assert steps < 10000
        addr, op, args = ins[pc]
        a = [x.strip() for x in re.split(r',(?![^(]*\))', args)] if args else []
        nxt = pc + 1
        br = None
        if op == 'lui':
            v = val(regs, a[1])
            regs[a[0][1:]] = (v << 16) & 0xFFFFFFFF if isinstance(v, int) else ('sym', v[1])
        elif op == 'ori':
            regs[a[0][1:]] = val(regs, a[1]) | val(regs, a[2])
        elif op == 'addiu':
            b = val(regs, a[1]); c = val(regs, a[2])
            if isinstance(c, tuple) or isinstance(b, tuple):
                regs[a[0][1:]] = ('sym', c[1] if isinstance(c, tuple) else b[1])
            else:
                regs[a[0][1:]] = (b + sx16(c)) & 0xFFFFFFFF
        elif op == 'addu':
            b = val(regs, a[1]); c = val(regs, a[2])
            regs[a[0][1:]] = b if c == 0 else (c if b == 0 else (b + c) & 0xFFFFFFFF)
        elif op == 'sltu':
            regs[a[0][1:]] = 1 if val(regs, a[1]) < val(regs, a[2]) else 0
        elif op == 'sltiu':
            regs[a[0][1:]] = 1 if val(regs, a[1]) < (sx16(val(regs, a[2])) & 0xFFFFFFFF) else 0
        elif op in ('beq', 'bne'):
            x = val(regs, a[0]); y = val(regs, a[1])
            cmps.append(y if a[0] == '$a0' else x)
            if (x == y) == (op == 'beq'):
                br = labels[a[2][1:]]
        elif op in ('beqz', 'bnez'):
            x = val(regs, a[0])
            if (x == 0) == (op == 'beqz'):
                br = labels[a[1][1:]]
        elif op == 'j':
            br = labels[a[0][1:]]
        elif op == 'jr':
            # delay slot
            d = ins[pc + 1]
            return regs, cmps, pc
        elif op == 'nop':
            pass
        else:
            raise Exception('op ' + op)
        if op in ('beq', 'bne', 'beqz', 'bnez', 'j'):
            # execute the delay slot
            # виконати слот затримки
            d_addr, d_op, d_args = ins[pc + 1]
            save = pc
            pc = pc + 1
            # recursively execute one instruction
            # рекурсивно виконати одну інструкцію
            ins_backup = None
            r2, _, _ = None, None, None
            exec_one(regs, pc)
            nxt = br if br is not None else pc + 1
        pc = nxt

def exec_one(regs, pc):
    addr, op, args = ins[pc]
    a = [x.strip() for x in re.split(r',(?![^(]*\))', args)] if args else []
    if op == 'lui':
        v = val(regs, a[1])
        regs[a[0][1:]] = (v << 16) & 0xFFFFFFFF if isinstance(v, int) else ('sym', v[1])
    elif op == 'ori':
        regs[a[0][1:]] = val(regs, a[1]) | val(regs, a[2])
    elif op == 'addiu':
        b = val(regs, a[1]); c = val(regs, a[2])
        if isinstance(c, tuple) or isinstance(b, tuple):
            regs[a[0][1:]] = ('sym', c[1] if isinstance(c, tuple) else b[1])
        else:
            regs[a[0][1:]] = (b + sx16(c)) & 0xFFFFFFFF
    elif op == 'addu':
        b = val(regs, a[1]); c = val(regs, a[2])
        regs[a[0][1:]] = b if c == 0 else (c if b == 0 else (b + c) & 0xFFFFFFFF)
    elif op == 'sltu':
        regs[a[0][1:]] = 1 if val(regs, a[1]) < val(regs, a[2]) else 0
    elif op == 'nop':
        pass
    else:
        raise Exception('slot op ' + op)

cand = set()
for addr, op, args in ins:
    for m in re.finditer(r'\((0x[0-9A-Fa-f]{8}) >> 16\)', args):
        cand.add(int(m.group(1), 16))
seen = set()
res = {}
todo = list(cand) + [0]
while todo:
    v = todo.pop()
    if v in seen:
        continue
    seen.add(v)
    regs, cmps, pc = run(v)
    for c in cmps:
        if isinstance(c, int) and c not in seen:
            todo.append(c)
    r = regs.get('v0')
    res[v] = r
while True:
    known = sorted(v for v in seen)
    probes = []
    for lo, hi in zip(known, known[1:]):
        if hi - lo > 1:
            probes += [lo + 1, (lo + hi) // 2, hi - 1]
    probes = [p for p in probes if p not in seen]
    new = 0
    for v in probes:
        seen.add(v)
        regs, cmps, pc = run(v)
        res[v] = regs.get('v0')
        for c in cmps:
            if isinstance(c, int) and c not in seen:
                seen.add(c)
                regs2, cm2, _ = run(c)
                res[c] = regs2.get('v0')
                new += 1
    if not new:
        break
cases = {v: r for v, r in res.items() if r not in (0, None) and r != ('sym', None)}
cases = {v: r for v, r in cases.items() if not (isinstance(r, int))}
print('cases', len(cases), file=sys.stderr)
# block order: the address of the first addiu %lo(sym) instruction
# порядок блоків: адреса першої інструкції addiu %lo(sym)
order = []
for addr, op, args in ins:
    m = re.search(r'%lo\((\w+)\)', args)
    if m and op == 'addiu' and m.group(1) not in order:
        order.append(m.group(1))
groups = {}
for v, r in cases.items():
    groups.setdefault(r[1], []).append(v)
for sym in order:
    vs = sorted(groups.get(sym, []))
    for v in vs:
        print('    case 0x%08X:' % v)
    print('        r = %s;' % sym)
    print('        break;')
missing = set(groups) - set(order)
print('missing', missing, file=sys.stderr)
