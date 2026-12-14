#!/usr/bin/env python3
"""Finds the boundaries of the original source files (TUs) in the main EXE from $gp accesses.

ASPSX uses $gp only for small data defined in the same file. So functions that see
the same group of .sdata/.sbss variables through $gp belong to one TU, while a function
that reaches them via lui/%lo belongs to another.
Output: for each function, the gp symbols it uses and its lui accesses to small data.

Шукає межі оригінальних файлів (TU) у головному EXE за звертаннями через $gp.

ASPSX звертається через $gp лише до small data, визначених у тому самому файлі. Тож функції,
які через $gp бачать ту саму групу змінних .sdata/.sbss, належать одному TU, а функція,
що звертається до них через lui/%lo, — іншому.
Виводить для кожної функції gp-символи, які вона використовує, та її звертання до small data через lui.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ASM_ADDR, ROOT, asm_text_section, read_text, symbol_addrs  # noqa: E402

ASM = ROOT / 'asm/nonmatchings' # all TUs of the main EXE / усі TU головного EXE
GP = 0x8005AC8C
SDATA_LO, SDATA_HI = GP - 0x8000, GP + 0x8000

NONMATCH = re.compile(r'^nonmatching (\w+), 0x', re.M)
GPREL = re.compile(r'%gp_rel\((\w+)')
HILO = re.compile(r'%(?:hi|lo)\(((?:D|g)\w+)\)')


def sym_addr(name, syms):
    m = re.fullmatch(r'D_([0-9A-F]{8})', name)
    return int(m.group(1), 16) if m else syms.get(name)


def main_syms():
    # only symbol_addrs.txt (the EXE), not the overlay files
    # лише symbol_addrs.txt (EXE), без файлів оверлеїв
    return symbol_addrs('main')


def main():
    syms = main_syms()
    funcs = []
    for p in ASM.glob('*/*.s'):
        body = asm_text_section(read_text(p))
        m = NONMATCH.search(body)
        a = ASM_ADDR.search(body)
        if not m or not a:
            continue
        gp = sorted({s for s in GPREL.findall(body)})
        lui = sorted({s for s in HILO.findall(body)
                      if (sa := sym_addr(s, syms)) and SDATA_LO <= sa < SDATA_HI})
        funcs.append((int(a.group(1), 16), m.group(1), gp, lui))
    funcs.sort()
    lo = int(sys.argv[1], 16) if len(sys.argv) > 1 else 0
    hi = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0xFFFFFFFF
    for addr, name, gp, lui in funcs:
        if lo <= addr < hi and (gp or lui):
            print(f'{addr:08X} {name:28} gp: {" ".join(gp)}   lui: {" ".join(lui)}')



def clusters():
    """Groups functions into minimal TUs: ranges of functions that access the same variable via $gp
    are merged. For each cluster, shows its small data and conflicts (lui access to its own variable).

    Групує функції в мінімальні TU: проміжки функцій, які через $gp звертаються до однієї змінної,
    зливаються. Для кожного кластера показує його small data і конфлікти (звертання через lui до власної
    змінної)."""
    syms = main_syms()
    funcs = []
    for p in ASM.glob('*/*.s'):
        body = asm_text_section(read_text(p))
        m = NONMATCH.search(body)
        a = ASM_ADDR.search(body)
        if m and a:
            gp = {s for s in GPREL.findall(body)}
            lui = {s for s in HILO.findall(body) if (sa := sym_addr(s, syms)) and SDATA_LO <= sa < SDATA_HI}
            funcs.append([int(a.group(1), 16), m.group(1), gp, lui])
    funcs.sort()
    idx = {f[1]: i for i, f in enumerate(funcs)}
    span = {}
    for i, f in enumerate(funcs):
        for s in f[2]:
            lo, hi = span.get(s, (i, i))
            span[s] = (min(lo, i), max(hi, i))
    # merge the intervals that overlap
    # зливаємо проміжки, що перетинаються
    ivs = sorted(span.values())
    merged = []
    for lo, hi in ivs:
        if merged and lo <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], hi)
        else:
            merged.append([lo, hi])
    for lo, hi in merged:
        own = sorted({s for s, (a, b) in span.items() if lo <= a and b <= hi}, key=lambda s: sym_addr(s, syms))
        conflicts = [(funcs[i][1], s) for i in range(lo, hi + 1) for s in funcs[i][3] if s in own]
        addrs = [sym_addr(s, syms) for s in own]
        print(f'{funcs[lo][0]:08X}-{funcs[hi][0]:08X} ({hi - lo + 1:3} funcs)  sdata {min(addrs):08X}..{max(addrs):08X}  '
              f'{len(own)} variables' + (f'  CONFLICTS: {conflicts}' if conflicts else ''))


if __name__ == '__main__' and '--clusters' in sys.argv:
    clusters()
    sys.exit(0)


if __name__ == '__main__':
    main()
