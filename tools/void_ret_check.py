# Finds functions declared void in src after whose call (jal) the asm code reads $v0 before writing to it —
# a sign that the function actually returns something (like Clut_Upload).
# Run: python3 -I tools/void_ret_check.py
# Шукає функції, оголошені в src як void, після виклику яких (jal) код у asm читає $v0 до запису в нього —
# ознака того, що функція насправді щось повертає (як Clut_Upload).
# Запуск: python3 -I tools/void_ret_check.py
import glob, re

voids = set()
for f in glob.glob('src/*.c') + glob.glob('src/ovl_*/*.c'):
    for m in re.finditer(r'^void\s+(\w+)\s*\(', open(f, encoding='utf-8').read(), re.M):
        voids.add(m.group(1))

ins = re.compile(r'^\s*/\*.*?\*/\s+(\S+)\s*(.*)$')
hits = {}
for f in glob.glob('asm/**/*.s', recursive=True):
    lines = []
    for l in open(f, encoding='utf-8', errors='replace'):
        m = ins.match(l)
        if m:
            lines.append((m.group(1), m.group(2)))
        elif l.strip().startswith('.L'):
            lines.append(('label', '')) # another execution path / інший шлях виконання
    for i, (op, args) in enumerate(lines):
        if op != 'jal' or args.strip() not in voids:
            continue
        # the delay slot executes before the return, so we look from i + 2
        # слот затримки виконується до повернення, тож дивимось з i + 2
        for op2, a2 in lines[i + 2:i + 8]:
            if op2 in ('label', 'j', 'b'):
                break
            regs = [r.strip() for r in re.split(r'[,()]', a2) if r.strip()]
            if not regs:
                continue
            dst, srcs = (None, regs) if op2 in ('sw', 'sh', 'sb', 'swl', 'swr', 'swc2') or op2.startswith(('b', 'j')) else (regs[0], regs[1:])
            if '$v0' in srcs:
                hits.setdefault(args.strip(), set()).add(f.split('/')[-1][:-2] + ': ' + op2 + ' ' + a2)
                break
            if dst == '$v0' or op2 in ('jal', 'jalr', 'jr'):
                break
for fn in sorted(hits):
    print(fn, len(hits[fn]), sorted(hits[fn])[:2])
