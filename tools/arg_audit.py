#!/usr/bin/env python3
"""Finds calls that pass fewer arguments than the function reads (a hidden argument in a register).

How many arguments a function takes: from its C definition or (for asm) which of a0–a3 it reads before writing
(a linear pass that ignores branches). Calls are counted across all of src (including NON_MATCHING).
This is how func_800106DC in Ptx_PrepareDraw was found: a matrix in a2 that the original passed implicitly.

  python3 -I tools/arg_audit.py [name ...]     — without names, checks every function that has calls

Шукає виклики, що передають менше аргументів, ніж функція читає (прихований аргумент у регістрі).

Скільки аргументів функція бере: з її C-визначення або (для asm) — які з a0–a3 вона читає до запису
(лінійний прохід, без урахування гілок). Виклики рахуються в усьому src (зокрема в NON_MATCHING).
Так знайдено func_800106DC у Ptx_PrepareDraw: матриця в a2, яку оригінал передавав неявно.

  python3 -I tools/arg_audit.py [назва ...]     — без назв перевіряє всі функції, що мають виклики
"""
import re
import sys
from pathlib import Path

SRC = list(Path('src').glob('*.c')) + list(Path('src').glob('ovl_*/*.c'))
ASM = {p.stem: p for p in Path('asm/nonmatchings').rglob('*.s')}
for p in Path('asm').glob('*.s'):
    pass # gte_asm.s and others — parsed below by glabel / gte_asm.s та інші — розбираються нижче за glabel
REG = re.compile(r'\$(a[0-3])\b')


def asm_funcs():
    """Name → instruction lines from nonmatchings files and asm/*.s (by glabel).

    назва → рядки інструкцій з файлів nonmatchings і asm/*.s (за glabel)."""
    res = {}
    for name, p in ASM.items():
        res[name] = p.read_text(encoding='utf-8', errors='replace').splitlines()
    for p in Path('asm').glob('*.s'):
        cur = None
        for l in p.read_text(encoding='utf-8', errors='replace').splitlines():
            m = re.match(r'^glabel (\w+)', l)
            if m:
                cur = m.group(1); res.setdefault(cur, [])
            elif l.startswith('endlabel'):
                cur = None
            elif cur:
                res[cur].append(l)
    return res


def asm_args(lines):
    written, used = set(), set()
    for l in lines:
        m = re.search(r'\*/\s+(\w+)\s+(.*)$', l)
        if not m:
            continue
        op, ops = m.group(1), [o.strip() for o in m.group(2).split('/*')[0].split(',')]
        if not ops or not ops[0]:
            continue
        dst_first = op not in ('sw', 'sh', 'sb', 'swc2', 'beq', 'bne', 'bnez', 'beqz', 'bgez', 'bltz', 'blez',
                               'bgtz', 'jr', 'jalr', 'mult', 'multu', 'div', 'divu', 'mtc2', 'ctc2', 'mthi', 'mtlo', 'j', 'jal')
        srcs = ops[1:] if dst_first else ops
        for s in srcs:
            for r in REG.findall(s):
                if r not in written:
                    used.add(r)
        if dst_first:
            for r in REG.findall(ops[0]):
                written.add(r)
        if op in ('jal', 'jalr'):
            break # further a0–a3 are already arguments of another call / далі a0–a3 вже аргументи іншого виклику
    return max((int(r[1]) + 1 for r in used), default=0)


def c_defs():
    res = {}
    pat = re.compile(r'^[A-Za-z_][\w \*]*?\b(\w+)\(([^)]*)\)\s*\{')
    for p in SRC:
        for l in p.read_text(encoding='utf-8', errors='replace').splitlines():
            m = pat.match(l)
            if m:
                a = m.group(2).strip()
                res.setdefault(m.group(1), 0 if a in ('', 'void') else a.count(',') + 1)
    return res


_CACHE = {}


def strip_comments(text):
    """Comments and string literals → spaces (line breaks are kept, so line numbers stay the same).

    Коментарі й рядкові літерали → пробіли (переноси рядків лишаються, номери рядків ті самі)."""
    if text in _CACHE:
        return _CACHE[text]
    out = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"',
                 lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)
    _CACHE[text] = out
    return out


def calls(name):
    out = []
    pat = re.compile(r'\b' + name + r'\s*\(')
    for p in SRC:
        text = strip_comments(p.read_text(encoding='utf-8', errors='replace'))
        for m in pat.finditer(text):
            # skip definitions/prototypes: a type before the name at the start of the line
            # пропустити визначення/прототипи: перед назвою тип на початку рядка
            ls = text.rfind('\n', 0, m.start()) + 1
            before = text[ls:m.start()]
            if re.match(r'^[A-Za-z_][\w \*]*$', before) and not re.search(r'\b(return|if|while|else)\b', before) \
                    and not before.strip().endswith(('=', '(', ',')):
                continue
            i, depth, n, any_ = m.end(), 1, 0, False
            while i < len(text) and depth:
                ch = text[i]
                if ch in '([{':
                    depth += 1
                elif ch in ')]}':
                    depth -= 1
                elif ch == ',' and depth == 1:
                    n += 1
                elif not ch.isspace() and depth >= 1:
                    any_ = True
                i += 1
            out.append((p, text.count('\n', 0, m.start()) + 1, n + 1 if any_ else 0))
    return out


def main():
    af, cd = asm_funcs(), c_defs()
    names = sys.argv[1:] or sorted(set(af) | set(cd))
    bad = 0
    for name in names:
        need = cd.get(name)
        src = 'C'
        if need is None and name in af:
            need, src = asm_args(af[name]), 'asm'
        if need is None:
            continue
        for p, line, n in calls(name):
            if n < need:
                bad += 1
                print(f'{p}:{line}: {name} — passed {n}, the function takes {need} ({src})')
    print(f'suspicious calls: {bad}')


if __name__ == '__main__':
    main()
