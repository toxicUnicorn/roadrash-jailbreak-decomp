#!/usr/bin/env python3
"""Fast checks of C variants against the original asm: one cpp | cc1 run per TU, no linking.

Usage (WSL, from any directory):
  vt.py try SRC FUNC VARFILE [-v N]  variants from VARFILE (full definitions of FUNC separated by lines '=====')
                                     are compiled next to the draft; prints the mismatch count of each one,
                                     -v N shows the diff of variant N (-v -1: the draft itself)
  vt.py rank [SRC...]                mismatch counts of every NON_MATCHING draft (all TUs by default)
  vt.py extract SRC FUNC             prints the C definition of FUNC (handy as the first variant)

The count compares normalized instructions: registers by number, pseudo-instructions (move, li, negu, ...),
symbols turned into addresses via symbol_addrs*.txt, branch targets checked for consistency. 0 means the code
is the same; the final word is still `make` (4×OK).

Швидка перевірка варіантів C проти оригінального asm: одна компіляція cpp | cc1 на TU, без лінкування.

Використання (WSL, з будь-якого каталогу):
  vt.py try SRC FUNC VARFILE [-v N]  варіанти з VARFILE (повні визначення FUNC, розділені рядками '=====')
                                     компілюються поруч із чернеткою; друкує кількість розбіжностей кожного,
                                     -v N показує різницю варіанта N (-v -1 — самої чернетки)
  vt.py rank [SRC...]                кількість розбіжностей усіх NON_MATCHING-чернеток (типово — усіх TU)
  vt.py extract SRC FUNC             друкує C-визначення FUNC (зручно як перший варіант)

Порівнюються нормалізовані інструкції: регістри за номером, псевдоінструкції (move, li, negu, ...), символи
перетворено на адреси за symbol_addrs*.txt, цілі переходів перевіряються на узгодженість. 0 означає той самий
код; останнє слово все одно за `make` (4×OK).
"""
import difflib
import glob
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/'
CC1 = os.path.expanduser('~/rrdec-tools/gcc/2.8.1-psx/cc1')
REG = {n: i for i, n in enumerate('zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 '
                                   't8 t9 k0 k1 gp sp fp ra'.split())}
REG['s8'] = 30

SYMS = {}
for _f in glob.glob(ROOT + 'symbol_addrs*.txt'):
    for _l in open(_f, encoding='utf-8'):
        _m = re.match(r'\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+);', _l)
        if _m:
            SYMS[_m.group(1)] = int(_m.group(2), 16)


def symaddr(m):
    """name[+off] → @ADDR, so that D_XXXXXXXX in asm and name+off in C compare equal.
    ім'я[+зсув] → @АДРЕСА, щоб D_XXXXXXXX в asm і ім'я+зсув у C порівнювались як однакові."""
    n, off = m.group(1), int(m.group(3) or 0)
    if re.match(r'^(D|func)_[0-9A-F]{8}$', n):
        a = int(n.split('_')[1], 16)
    elif n in SYMS:
        a = SYMS[n]
    else:
        return m.group(0)
    return '@%X' % (a + off)


def nrm(x):
    """One instruction in canonical form (or None). / Одна інструкція в канонічному вигляді (або None)."""
    x = re.sub(r'/\*.*?\*/', '', x)
    x = re.sub(r'\s+', ' ', x.split('#')[0]).strip()
    if not x or x == 'nop':
        return None
    x = re.sub(r'\$([a-z][a-z0-9]*)\b', lambda m: '$%d' % REG[m.group(1)] if m.group(1) in REG else m.group(0), x)
    x = re.sub(r'0x[0-9A-Fa-f]+', lambda m: str(int(m.group(0), 16)), x)
    x = re.sub(r'\((-?\d+) >> 16\)', lambda m: str((int(m.group(1)) & 0xFFFFFFFF) >> 16), x)
    x = re.sub(r'\((-?\d+) & 65535\)', lambda m: str(int(m.group(1)) & 0xFFFF), x)
    x = x.replace(', ', ',')
    x = re.sub(r'\s*\+\s*', '+', x)
    op, _, args = x.partition(' ')
    imm3 = re.match(r'^\$\d+,\$\d+,-?\d+$', args)
    if op == 'addu' and args.endswith(',$0'):
        op, args = 'move', args[:-3]
    if op == 'addiu' and ',$0,' in args:
        a = args.split(',')
        op, args = 'li', a[0] + ',' + a[2]
    if op == 'addiu' and args.startswith('$29,$29,-'):
        op, args = 'subu', '$29,$29,' + args.split('-')[1]
    if op == 'addiu' and args.startswith('$29,$29,'):
        op = 'addu'
    if op == 'ori' and re.match(r'^\$\d+,\$0,\d+$', args):
        a = args.split(',')
        op, args = 'li', a[0] + ',' + a[2]
    if op == 'jr':
        op = 'j'
    if op == 'subu' and re.match(r'^\$\d+,\$0,\$\d+$', args):
        op, args = 'negu', args.split(',')[0] + ',' + args.split(',')[2]
    if op in ('sltu', 'slt') and imm3:
        op = {'sltu': 'sltiu', 'slt': 'slti'}[op]
    if op == 'addu' and imm3 and not args.startswith('$29,$29,'):
        op = 'addiu'
    if op in ('beqz', 'bnez'):
        a = args.split(',')
        op, args = op[:3], a[0] + ',$0,' + a[1]
    args = re.sub(r'%gp_rel\((\w+)\)\(\$28\)', r'\1', args)
    m = re.match(r'^(\$\d+),\$28,%gp_rel\((\w+)\)$', args)
    if op == 'addiu' and m:
        op, args = 'la', m.group(1) + ',' + m.group(2)
    args = re.sub(r'%(hi|lo)\((jtbl_[0-9A-F]+|\$L\d+)\)', 'JTBL', args)
    args = re.sub(r'\bjtbl_[0-9A-F]+\b', 'JTBL', args)
    args = re.sub(r'\.?L[0-9A-F]{8}\b|\$L\d+', lambda m: 'LBL<' + m.group(0).lstrip('.') + '>', args)
    args = re.sub(r'%lo\(([\w+]+)\)\(\$1\)', r'\1', args)
    args = re.sub(r'%(hi|lo)\(([\w+]+)\)', r'\2', args)
    args = re.sub(r'\b([A-Za-z_]\w*)(\+(\d+))?\b', symaddr, args)
    # Store to an absolute address: `sw $r,N` (macro) ↔ `sw $r,lo($1)` (after the skipped `lui $1,hi`)
    # Запис за абсолютною адресою: `sw $r,N` (макрос) ↔ `sw $r,lo($1)` (після пропущеного `lui $1,hi`)
    m = re.match(r'^(\$\d+),(-?\d+)$', args)
    if op in ('sw', 'sh', 'sb', 'swl', 'swr') and m:
        lo = int(m.group(2)) & 0xFFFF
        args = '%s,%d($1)' % (m.group(1), lo - 0x10000 if lo >= 0x8000 else lo)
    return op + ' ' + args


def strip_labels(lst):
    return [re.sub(r'LBL<[^>]+>', 'L', x) for x in lst]


def asm_path(func):
    p = glob.glob(ROOT + 'asm/nonmatchings/**/' + func + '.s', recursive=True) + \
        glob.glob(ROOT + 'asm/ovl_*/nonmatchings/**/' + func + '.s', recursive=True)
    return p[0] if p else None


def fold_lui(out):
    """cc1 prints `lw $2,sym` as one macro, or as lui + lw: fold `lui rX,sym` + `lw rX,sym(rX)` on both sides.
    cc1 друкує `lw $2,sym` то одним макросом, то як lui + lw: згортаємо `lui rX,sym` + `lw rX,sym(rX)` з обох боків."""
    res, skip = [], False
    for i, x in enumerate(out):
        if skip:
            skip = False
            continue
        if x.startswith('lui ') and i + 1 < len(out):
            r, sym = x[4:].split(',')
            nx = out[i + 1]
            if nx.startswith('l') and not nx.startswith('li ') and (sym + '(' + r + ')') in nx \
                    and nx.split(' ', 1)[1].split(',')[0] == r:
                res.append(nx.replace(sym + '(' + r + ')', sym))
                skip = True
                continue
            # Absolute address (e.g. the scratchpad 0x1F800000): `lui rX,N` + `lw rX,M(rX)` -> `lw rX,ADDR`
            # Абсолютна адреса (напр. scratchpad 0x1F800000): `lui rX,N` + `lw rX,M(rX)` -> `lw rX,ADDR`
            m = re.match(r'(l\w+) (\$\d+),(-?\d+)\((\$\d+)\)$', nx)
            if re.fullmatch(r'-?\d+', sym) and m and not nx.startswith('li ') and m.group(2) == r == m.group(4):
                res.append('%s %s,%d' % (m.group(1), r, ((int(sym) << 16) + int(m.group(3))) & 0xFFFFFFFF))
                skip = True
                continue
        res.append(x)
    # A %lo(sym) offset left after a shared lui: `@ADDR($r)` ↔ the number `lo($r)` in the original
    # Зсув %lo(sym) після спільного lui: `@ADDR($r)` ↔ число `lo($r)` в оригіналі
    def lo(m):
        v = int(m.group(1), 16) & 0xFFFF
        return '%d(%s)' % (v - 0x10000 if v >= 0x8000 else v, m.group(2))
    return [re.sub(r'@([0-9A-F]+)\((\$\d+)\)', lo, x) for x in res]


def target(func):
    """Original instructions of FUNC. / Інструкції FUNC з оригіналу."""
    out = []
    for line in open(asm_path(func)):
        m = re.match(r'\s*/\*.*?\*/\s+(.*)', line)
        if m:
            n = nrm(m.group(1))
            if n and not n.startswith('lui $1,') and n.strip() != 'nop' and not n.startswith('.'):
                out.append(n)
    return fold_lui(out)


def compile_tu(src, text):
    """cc1 output for TU text (src gives the include dir and -G). / Вихід cc1 для тексту TU (src дає теку й -G)."""
    flags = subprocess.run(['make', '-s', 'print-CC_FLAGS'], cwd=ROOT, capture_output=True, text=True).stdout.split()
    if 'ovl_' in src:
        flags = ['-G0' if x == '-G8' else x for x in flags]
    with tempfile.NamedTemporaryFile('w', suffix='.c', delete=False) as f:
        f.write(text)
        tmp = f.name
    try:
        cp = subprocess.run(['cpp', '-nostdinc', '-Iinclude', '-Isrc', '-I' + os.path.dirname(src), '-undef', '-lang-c',
                             '-fno-builtin', '-D_LANGUAGE_C', '-DPSX', '-DMIPSEL', '-DNON_MATCHING', tmp],
                            cwd=ROOT, capture_output=True, text=True)
    finally:
        os.unlink(tmp)
    r = subprocess.run([CC1] + flags, input=cp.stdout, capture_output=True, text=True)
    errs = [l for l in (r.stderr + cp.stderr).split('\n') if re.match(r'^[^ ]+:\d+: ', l) and 'warning' not in l]
    return r.stdout, errs


def functions(asm):
    """Normalized instructions of every function in cc1 output. / Нормалізовані інструкції кожної функції."""
    res, cur = {}, None
    for line in asm.split('\n'):
        m = re.match(r'^(\w+):', line)
        if m and not re.match(r'^(LM|LBB|LBE|Le|Lb)\d', line):
            cur = m.group(1)
            res[cur] = []
            continue
        if cur and line.startswith('\t') and not line.strip().startswith('.'):
            n = nrm(line)
            if not n or n.startswith('#'):
                continue
            # gas macros of cc1 output: 3-operand div, shifts by a register
            # макроси gas у виводі cc1: div на 3 операнди, зсуви на регістр
            m = re.match(r'^(divu?) (\$\d+),(\$\d+),(\$\d+)$', n)
            if m:
                res[cur] += ['%s $0,%s,%s' % (m.group(1), m.group(3), m.group(4)), 'mflo ' + m.group(2)]
                continue
            m = re.match(r'^rem(u?) (\$\d+),(\$\d+),(\$\d+)$', n)
            if m:
                res[cur] += ['div%s $0,%s,%s' % (m.group(1), m.group(3), m.group(4)), 'mfhi ' + m.group(2)]
                continue
            n = re.sub(r'^(sll|srl|sra) (\$\d+,\$\d+,\$\d+)$', r'\1v \2', n)
            m = re.match(r'^li (\$\d+),(-?\d+)$', n)
            if m and not -0x8000 <= int(m.group(2)) <= 0xFFFF:
                v = int(m.group(2)) & 0xFFFFFFFF
                res[cur].append('lui %s,%d' % (m.group(1), v >> 16))
                if v & 0xFFFF:
                    res[cur].append('ori %s,%s,%d' % (m.group(1), m.group(1), v & 0xFFFF))
            else:
                res[cur].append(n)
    return {k: fold_lui(v) for k, v in res.items()}


def score(a, t):
    """Differing instructions plus branches whose target does not correspond.
    Розбіжні інструкції плюс переходи, ціль яких не відповідає."""
    sm = difflib.SequenceMatcher(None, strip_labels(a), strip_labels(t), autojunk=False)
    n, fw, bw = 0, {}, {}
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op != 'equal':
            n += max(i2 - i1, j2 - j1)
            continue
        for k in range(i2 - i1):
            for x, y in zip(re.findall(r'LBL<([^>]+)>', a[i1 + k]), re.findall(r'LBL<([^>]+)>', t[j1 + k])):
                if fw.setdefault(x, y) != y or bw.setdefault(y, x) != x:
                    n += 1
    return n


def show_diff(a, t):
    a, t = strip_labels(a), strip_labels(t)
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, t, autojunk=False).get_opcodes():
        for i in range(max(i2 - i1, j2 - j1)):
            x = a[i1 + i] if i1 + i < i2 else ''
            y = t[j1 + i] if j1 + i < j2 else ''
            print('%s %-34s %s' % (' ' if op == 'equal' else '*', x, y))


def find_def(text, func):
    m = re.search(r'^[\w \t*]+\b' + func + r'\([^;{]*\)\s*\{', text, re.M)
    if not m:
        sys.exit('ERROR: definition of %s not found' % func)
    return m.start(), text.index('\n}\n', m.start()) + 3


def cmd_try(src, func, varfile, show):
    text = open(ROOT + src, encoding='utf-8').read()
    _, end = find_def(text, func)
    vs = [v.strip('\n') for v in open(varfile, encoding='utf-8').read().split('\n=====\n') if v.strip()]
    ins = ''.join('\n' + re.sub(r'\b' + func + r'\(', func + '__%d(' % k, v, count=1) + '\n' for k, v in enumerate(vs))
    asm, errs = compile_tu(src, text[:end] + ins + text[end:])
    if errs:
        print('\n'.join(errs[:10]))
    fs, t = functions(asm), target(func)
    print('draft:', score(fs.get(func, []), t))
    for k in range(len(vs)):
        a = fs.get(func + '__%d' % k)
        print(k, score(a, t) if a else 'ERR')
    if show is not None:
        show_diff(fs[func] if show < 0 else fs[func + '__%d' % show], t)


def cmd_rank(srcs):
    if not srcs:
        srcs = [os.path.relpath(p, ROOT) for p in sorted(glob.glob(ROOT + 'src/*.c') + glob.glob(ROOT + 'src/ovl_*/*.c'))]
    res = []
    for src in srcs:
        text = open(ROOT + src, encoding='utf-8').read()
        names = re.findall(r'#else\nINCLUDE_ASM\("[^"]+", (\w+)\);', text)
        if not names:
            continue
        asm, errs = compile_tu(src, text)
        if errs:
            print('ERROR', src, errs[:2])
        fs = functions(asm)
        for f in names:
            if asm_path(f):
                t = target(f)
                res.append((score(fs[f], t) if f in fs else 999, len(t), f, src))
    for r in sorted(res):
        print(*r)


def main():
    a = sys.argv[1:]
    if a[:1] == ['try'] and len(a) >= 4:
        cmd_try(a[1], a[2], a[3], int(a[a.index('-v') + 1]) if '-v' in a else None)
    elif a[:1] == ['rank']:
        cmd_rank(a[1:])
    elif a[:1] == ['extract'] and len(a) == 3:
        text = open(ROOT + a[1], encoding='utf-8').read()
        s, e = find_def(text, a[2])
        sys.stdout.write(text[s:e])
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
