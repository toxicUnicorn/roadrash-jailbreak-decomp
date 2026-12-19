#!/usr/bin/env python3
"""Fast checks of C variants against the original asm: one cpp | cc1 run per TU, no linking.

Usage (WSL, from any directory):
  vt.py try SRC FUNC VARFILE [-v N]  variants from VARFILE (full definitions of FUNC separated by lines '=====')
                                     are compiled next to the draft; prints the mismatch count of each one,
                                     -v N shows the diff of variant N (-v -1: the draft itself)
  vt.py rank [SRC...]                mismatch counts of every NON_MATCHING draft (all TUs by default)
  vt.py extract SRC FUNC             prints the C definition of FUNC (handy as the first variant)

The count compares normalized instructions: registers by number, pseudo-instructions (move, li, negu, ...),
symbols turned into addresses via symbol_addrs*.txt, branch targets checked for consistent label mapping (not their
positions); a variant that fails to compile prints ERR. 0 means the code
is the same; the final word is still `make` (4×OK).

Швидка перевірка варіантів C проти оригінального asm: одна компіляція cpp | cc1 на TU, без лінкування.

Використання (WSL, з будь-якого каталогу):
  vt.py try SRC FUNC VARFILE [-v N]  варіанти з VARFILE (повні визначення FUNC, розділені рядками '=====')
                                     компілюються поруч із чернеткою; друкує кількість розбіжностей кожного,
                                     -v N показує різницю варіанта N (-v -1 — самої чернетки)
  vt.py rank [SRC...]                кількість розбіжностей усіх NON_MATCHING-чернеток (типово — усіх TU)
  vt.py extract SRC FUNC             друкує C-визначення FUNC (зручно як перший варіант)

Порівнюються нормалізовані інструкції: регістри за номером, псевдоінструкції (move, li, negu, ...), символи
перетворено на адреси за symbol_addrs*.txt, для цілей переходів перевіряється узгодженість відповідності міток (не
їхні позиції); варіант, що не компілюється, друкує ERR. 0 означає той самий
код; останнє слово все одно за `make` (4×OK).
"""
import difflib
import functools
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
    n, off = m.group(1), int(m.group(2) or 0)
    if re.match(r'^(D|func)_[0-9A-F]{8}$', n):
        a = int(n.split('_')[1], 16)
    elif n in SYMS:
        a = SYMS[n]
    else:
        return m.group(0)
    return '@%X' % (a + off)


@functools.lru_cache(maxsize=1 << 18)
def nrm(x):
    """One instruction in canonical form (or None). / Одна інструкція в канонічному вигляді (або None)."""
    x = re.sub(r'/\*.*?\*/', '', x)
    x = re.sub(r'\s+', ' ', x.split('#')[0]).strip()
    # GTE commands and moves are `.word` in the macros of inline_c.h, so cc1 output does not show them: left to `make`
    # Команди й пересилання GTE в макросах inline_c.h записано як `.word`, у виводі cc1 їх не видно: їх перевіряє `make`
    if not x or x == 'nop' or re.match(r'(ctc2|cfc2|mtc2|mfc2|mvmva|op|sqr|rtp[st]|nclip|avsz[34]) ', x + ' '):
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
    args = re.sub(r'%(?:hi|lo)\(\$(LC\d+)([+-]\d+)?\)', r'LBL<\1>\2', args)
    args = re.sub(r'\$(LC\d+)', r'LBL<\1>', args)
    args = re.sub(r'%(hi|lo)\((jtbl_[0-9A-F]+|\$L\d+)\)', 'JTBL', args)
    args = re.sub(r'\bjtbl_[0-9A-F]+\b', 'JTBL', args)
    args = re.sub(r'\.?L[0-9A-F]{8}\b|\$L\d+', lambda m: 'LBL<' + m.group(0).lstrip('.') + '>', args)
    args = re.sub(r'%lo\(([\w+-]+)\)\(\$1\)', r'\1', args)
    args = re.sub(r'%(hi|lo)\(([\w+-]+)\)', r'\2', args)
    args = re.sub(r'\b([A-Za-z_]\w*)([+-]\d+)?\b', symaddr, args)
    return op + ' ' + args


def signed_lo(v):
    """Low 16 bits of v as a signed offset. / Молодші 16 бітів v як знаковий зсув."""
    v &= 0xFFFF
    return v - 0x10000 if v >= 0x8000 else v


def strip_labels(lst):
    """Branch targets → `L` for the sequence diff. / Цілі переходів → `L` для порівняння послідовностей."""
    return [re.sub(r'LBL<[^>]+>', 'L', x) for x in lst]


def asm_path(func):
    """Path of the original .s of FUNC or None. / Шлях до оригінального .s функції FUNC або None."""
    p = glob.glob(ROOT + 'asm/nonmatchings/**/' + func + '.s', recursive=True) + \
        glob.glob(ROOT + 'asm/ovl_*/nonmatchings/**/' + func + '.s', recursive=True)
    return p[0] if p else None


MEM = re.compile(r'^(\w+) (\$\d+),([^,()]+)\((\$\d+)\)$')
NUM = re.compile(r'-?\d+')


def fold_lui(out):
    """cc1 prints `lw $2,sym` as one macro, or as lui + lw: fold `lui rX,sym` + `lw rX,sym(rX)` on both sides.
    cc1 друкує `lw $2,sym` то одним макросом, то як lui + lw: згортаємо `lui rX,sym` + `lw rX,sym(rX)` з обох боків."""
    res, i = [], 0
    while i < len(out):
        x = out[i]
        if not x.startswith('lui '):
            res.append(x)
            i += 1
            continue
        nx = out[i + 1] if i + 1 < len(out) else ''
        m = MEM.match(nx)
        if x.startswith('lui ') and m:
            r, sym = x[4:].split(',')
            op, rt, off, base = m.groups()
            loads = op.startswith('l') and op != 'li'
            # `lui rX,sym` + `lw rX,sym(rX)` (or a store through the assembler's $1) -> `lw rX,sym`
            # `lui rX,sym` + `lw rX,sym(rX)` (або запис через $1 асемблера) -> `lw rX,sym`
            if off == sym and base == r and (rt == r and loads or r == '$1'):
                res.append('%s %s,%s' % (op, rt, sym))
                i += 2
                continue
            # Absolute address (e.g. the scratchpad 0x1F800000): `lui rX,N` + `lw rX,M(rX)` -> `lw rX,ADDR`
            # Абсолютна адреса (напр. scratchpad 0x1F800000): `lui rX,N` + `lw rX,M(rX)` -> `lw rX,ADDR`
            if NUM.fullmatch(sym) and NUM.fullmatch(off) and base == r and (rt == r and loads or r == '$1'):
                res.append('%s %s,%d' % (op, rt, ((int(sym) << 16) + int(off)) & 0xFFFFFFFF))
                i += 2
                continue
        # An address: `lui rX,S` + `addiu rX,rX,S` ↔ the `la` macro (gas picks lui/addiu or $gp by symbol size)
        # Адреса: `lui rX,S` + `addiu rX,rX,S` ↔ макрос `la` (gas обирає lui/addiu чи $gp за розміром символу)
        if x.startswith('lui ') and nx == 'addiu %s,%s,%s' % (x[4:].split(',')[0], x[4:].split(',')[0], x[4:].split(',')[1]):
            res.append('la ' + x[4:])
            i += 2
            continue
        # Indexed symbol in the original: `lui $1,sym` + `addu $1,$1,$r` + `lw rt,lo($1)` -> `lw rt,sym($r)`
        # Індексований символ в оригіналі: `lui $1,sym` + `addu $1,$1,$r` + `lw rt,lo($1)` -> `lw rt,sym($r)`
        m2 = re.match(r'addu \$1,\$1,(\$\d+)$', nx)
        m3 = MEM.match(out[i + 2]) if i + 2 < len(out) else None
        if x.startswith('lui $1,') and m2 and m3 and m3.group(4) == '$1':
            sym = x[7:]
            res.append('%s %s,%s(%s)' % (m3.group(1), m3.group(2), sym, m2.group(1)))
            i += 3
            continue
        res.append(x)
        i += 1
    # A %lo(sym) offset left after a shared lui: `@ADDR($r)` ↔ the number `lo($r)` in the original
    # Зсув %lo(sym) після спільного lui: `@ADDR($r)` ↔ число `lo($r)` в оригіналі
    res = [re.sub(r'@([0-9A-F]+)\((\$\d+)\)', lambda m: '%d(%s)' % (signed_lo(int(m.group(1), 16)), m.group(2)), x)
           if '@' in x else x for x in res]
    # Unfolded `lui $1` of assembler macros is dropped / Незгорнутий `lui $1` макросів асемблера відкидаємо
    # cc1 writes `jal $31,$N`, the disassembler `jalr $N` / cc1 пише `jal $31,$N`, дизасемблер — `jalr $N`
    res = [re.sub(r'^jal \$31,', 'jalr ', x) for x in res]
    return [x for x in res if not x.startswith('lui $1,')]


# A branch or jump whose delay slot holds a nop ends with " !" on both sides, so an unfilled slot is a difference too
# Перехід, у слоті затримки якого стоїть nop, закінчується на " !" з обох боків, тож порожній слот — теж розбіжність
BRANCH = re.compile(r'^(b\w+|j|jal|jr|jalr) ')


def place_labels(lst):
    """Remove the `LABEL x` marks and write the position of each label into its users: LBL<x> -> LBL<x@N>.
    Прибирає позначки `LABEL x` і пише позицію кожної мітки туди, де її вжито: LBL<x> -> LBL<x@N>."""
    pos, out = {}, []
    for x in lst:
        if x.startswith('LABEL '):
            pos[x[6:]] = len(out)
        else:
            out.append(x)
    return [re.sub(r'LBL<([^>]+)>', lambda m: 'LBL<%s@%s>' % (m.group(1), pos.get(m.group(1), '')), x) if 'LBL<' in x else x
            for x in out]


def target(func):
    """Original instructions of FUNC. / Інструкції FUNC з оригіналу."""
    path = asm_path(func)
    if not path:
        sys.exit('ERROR: no original .s for %s' % func)
    out, slot = [], False
    # strings of the function (rodata in the same file) are $LCn in cc1 output; both become labels, so score() checks
    # that they correspond one to one
    # рядки функції (rodata в тому ж файлі) у виводі cc1 — $LCn; обидва стають мітками, тож score() перевіряє їхню
    # взаємну однозначність
    own = re.findall(r'^dlabel (D_[0-9A-F]{8})', open(path, encoding='utf-8').read(), re.M)
    own = re.compile(r'%%(?:hi|lo)\((%s)([+-]\w+)?\)' % '|'.join(own)) if own else None
    for line in open(path, encoding='utf-8'):
        m = re.match(r'\s*\.(L[0-9A-F]{8}):', line)
        if m:
            out.append('LABEL ' + m.group(1))
            continue
        m = re.match(r'\s*/\*.*?\*/\s+(.*)', line)
        if m and m.group(1).strip() == 'nop' and out and BRANCH.match(out[-1]) and not slot:
            out[-1] += ' !'
            slot = True
            continue
        if m:
            slot = bool(out) and BRANCH.match(out[-1]) is not None and not slot
            n = nrm(own.sub(lambda x: 'LBL<S%s>%s' % (x.group(1)[2:], x.group(2) or ''), m.group(1)) if own else m.group(1))
            if n and not n.startswith('.'):
                out.append(n)
    return place_labels(fold_lui(out))


FLAGS = None


def compile_tu(src, text):
    """cc1 output for TU text (src gives the include dir and -G). / Вихід cc1 для тексту TU (src дає теку й -G)."""
    global FLAGS
    if FLAGS is None:
        FLAGS = subprocess.run(['make', '-s', 'print-CC_FLAGS'], cwd=ROOT, capture_output=True, text=True).stdout.split()
    flags = FLAGS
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


def merge_labels(asm):
    """Give labels that stand at the same address one name. / Мітки за однією адресою дістають одну назву."""
    # local labels of insn templates (abs: `bgez $3,1f ... 1:`) become ordinary unique ones
    # локальні мітки шаблонів інструкцій (abs: `bgez $3,1f ... 1:`) стають звичайними унікальними
    out, nloc = [], 0
    for line in asm.split('\n'):
        if '1f' in line:
            line = re.sub(r'\b1f\b', '$L%d' % (900000 + nloc), line)
        if '1:' in line and re.match(r'^\s*1:', line):
            line = '$L%d:' % (900000 + nloc)
            nloc += 1
        out.append(line)
    asm = '\n'.join(out)
    alias, prev = {}, []
    for line in asm.split('\n'):
        m = re.match(r'^(\$L\d+):', line) if line.startswith('$L') else None
        if m:
            prev.append(m.group(1))
        elif prev and line.startswith('\t') and re.match(r'#nop|[a-z]', line.strip()):
            for x in prev[1:]:
                alias[x] = prev[0]
            prev = []
    if not alias:
        return asm
    return re.sub(r'\$L\d+\b(?!:)', lambda m: alias.get(m.group(0), m.group(0)), asm)


@functools.lru_cache(maxsize=1 << 18)
def expand(line, noreorder):
    """Normalized instructions of one line of cc1 output. / Нормалізовані інструкції одного рядка виводу cc1."""
    if line.strip().startswith('.'):
        return ()
    n = nrm(line)
    if not n:
        return ()
    if BRANCH.match(n) and not noreorder:
        n += ' !'
    # gas macros of cc1 output: 3-operand div, shifts by a register
    # макроси gas у виводі cc1: div на 3 операнди, зсуви на регістр
    m = re.match(r'^(divu?) (\$\d+),(\$\d+),(\$\d+)$', n)
    if m:
        return '%s $0,%s,%s' % (m.group(1), m.group(3), m.group(4)), 'mflo ' + m.group(2)
    m = re.match(r'^rem(u?) (\$\d+),(\$\d+),(\$\d+)$', n)
    if m:
        return 'div%s $0,%s,%s' % (m.group(1), m.group(3), m.group(4)), 'mfhi ' + m.group(2)
    n = re.sub(r'^(sll|srl|sra) (\$\d+,\$\d+,\$\d+)$', r'\1v \2', n)
    m = re.match(r'^li (\$\d+),(-?\d+)$', n)
    if m and not -0x8000 <= int(m.group(2)) <= 0xFFFF:
        v = int(m.group(2)) & 0xFFFFFFFF
        hi = 'lui %s,%d' % (m.group(1), v >> 16)
        return (hi, 'ori %s,%s,%d' % (m.group(1), m.group(1), v & 0xFFFF)) if v & 0xFFFF else (hi,)
    return (n,)


def functions(asm):
    """Normalized instructions of every function in cc1 output. / Нормалізовані інструкції кожної функції."""
    res, cur, noreorder = {}, None, False
    for line in merge_labels(asm).split('\n'):
        if line.startswith('\t'):
            if 'set\tnoreorder' in line or 'set\treorder' in line:
                noreorder = 'noreorder' in line
            if cur:
                res[cur] += expand(line, noreorder)
        elif line.startswith('$L'):
            m = re.match(r'^(\$L\d+):', line)
            if cur and m:
                res[cur].append('LABEL ' + m.group(1))
        else:
            m = re.match(r'^(\w+):', line)
            if m and not re.match(r'^(LM|LBB|LBE|Le|Lb)\d', line):
                cur = m.group(1)
                res[cur] = []
    return {k: place_labels(fold_lui(v)) for k, v in res.items()}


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
    if n == 0:  # same instructions: the labels must also stand at the same places
        for x, y in zip(a, t):
            for u, v in zip(re.findall(r'LBL<[^>]+@(\d+)>', x), re.findall(r'LBL<[^>]+@(\d+)>', y)):
                n += u != v
    return n


def show_diff(a, t):
    """Side-by-side diff (ours | original). / Порівняння поруч (наше | оригінал)."""
    a, t = strip_labels(a), strip_labels(t)
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, t, autojunk=False).get_opcodes():
        for i in range(max(i2 - i1, j2 - j1)):
            x = a[i1 + i] if i1 + i < i2 else ''
            y = t[j1 + i] if j1 + i < j2 else ''
            print('%s %-34s %s' % (' ' if op == 'equal' else '*', x, y))


def find_def(text, func):
    """Start and end of the C definition of FUNC. / Початок і кінець C-визначення FUNC."""
    m = re.search(r'^[\w \t*]+\b' + func + r'\([^;{]*\)\s*\{', text, re.M)
    if not m:
        sys.exit('ERROR: definition of %s not found' % func)
    e = text.find('\n}\n', m.start())
    if e < 0:
        sys.exit('ERROR: end of %s not found' % func)
    return m.start(), e + 3


def cmd_try(src, func, varfile, show):
    """Compile the variants next to the draft and score them. / Компілює варіанти поруч із чернеткою й оцінює їх."""
    text = open(ROOT + src, encoding='utf-8').read()
    _, end = find_def(text, func)
    vs = [v.strip('\n') for v in open(varfile, encoding='utf-8').read().split('\n=====\n') if v.strip()]
    ins, ranges, line = '', [], text[:end].count('\n') + 1
    for k, v in enumerate(vs):
        s, _ = find_def(v + '\n', func)
        v = v[:s] + re.sub(r'\b' + func + r'\(', func + '__%d(' % k, v[s:], count=1)
        ranges.append((line + 1, line + v.count('\n') + 1))
        ins += '\n' + v + '\n'
        line += v.count('\n') + 2
    asm, errs = compile_tu(src, text[:end] + ins + text[end:])
    # Errors are attributed to variants by line; a variant with an error is not scored
    # Помилки приписуємо варіантам за рядком; варіант із помилкою не оцінюємо
    bad = set()
    for e in errs:
        ln = int(re.match(r'^[^ :]+:(\d+):', e).group(1))
        k = next((k for k, (a, b) in enumerate(ranges) if a <= ln <= b), None)
        if k is not None:
            bad.add(k)
        print('[%s] %s' % ('draft/TU' if k is None else 'variant %d' % k, e.split(':', 2)[2].strip()))
    fs, t = functions(asm), target(func)
    print('draft:', score(fs[func], t) if func in fs else 'ERR')
    for k in range(len(vs)):
        a = fs.get(func + '__%d' % k)
        print(k, score(a, t) if a and k not in bad else 'ERR')
    if show is not None:
        key = func if show < 0 else func + '__%d' % show
        if key not in fs:
            sys.exit('ERROR: no variant %d' % show)
        show_diff(fs[key], t)


def cmd_rank(srcs):
    """Scores of all NON_MATCHING drafts. / Оцінки всіх NON_MATCHING-чернеток."""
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
        v = a[a.index('-v') + 1] if '-v' in a and a.index('-v') + 1 < len(a) else None
        if '-v' in a and not (v and NUM.fullmatch(v)):
            sys.exit('ERROR: -v needs a variant number')
        cmd_try(a[1], a[2], a[3], int(v) if v else None)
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
