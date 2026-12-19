#!/usr/bin/env python3
"""List of functions with addresses, sizes, TU and state (C or asm).

Usage:
  list_funcs.py [main|f|g|i] [--from ADDR] [--to ADDR] [--todo]   — function table
  list_funcs.py --stats                                           — statistics for all parts

Список функцій з адресами, розмірами, TU й станом (C чи asm).

Використання:
  list_funcs.py [main|f|g|i] [--from ADDR] [--to ADDR] [--todo]   — таблиця функцій
  list_funcs.py --stats                                           — статистика для всіх частин
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import C_DEF, PARTS, ROOT, asm_entries, read_text, symbol_addrs, tus

PSYQ = (0x8004032C, 0x80052208) # crt0 and the PsyQ libraries in the main EXE (TU psyq, from `start`) / crt0 і бібліотеки PsyQ у головному EXE (TU psyq, від `start`)
INCASM = re.compile(r'^INCLUDE_ASM\("[^"]+", (\w+)\);', re.M)


def functions(part):
    """(address, size, name, decompiled, tu). splat emits no asm for functions already in C,
    so those are taken from the definitions in the C file, and their size runs up to the next function.

    (адреса, розмір, ім'я, декомпільована, tu). splat не видає asm для функцій, що вже є в C,
    тому їх беремо з визначень у C-файлі, а розмір рахуємо до наступної функції."""
    syms = symbol_addrs(part)
    res, known = [], set()
    for tu, asm_dir, c_file in tus(part):
        d = ROOT / asm_dir
        cp = ROOT / c_file
        # splat does not delete the .s of functions already rewritten in C: we count only those that are in INCLUDE_ASM
        # splat не видаляє .s функцій, які вже переписано на C: рахуємо лише ті, що є в INCLUDE_ASM
        included = set(INCASM.findall(read_text(cp))) if cp.exists() else set()
        for p in d.glob('*.s') if d.exists() else []:
            for name, size, addr in asm_entries(read_text(p)):
                if name.startswith(('D_', 'jtbl_')) or name not in included:
                    continue
                if addr is not None:
                    res.append((addr, size, name, False, tu))
                    known.add(name)
    for tu, asm_dir, c_file in tus(part):
        cp = ROOT / c_file
        if not cp.exists():
            continue
        for name in C_DEF.findall(read_text(cp)):
            if name in known:
                continue
            m = re.fullmatch(r'func_([0-9A-F]{8})', name)
            addr = int(m.group(1), 16) if m else syms.get(name)
            # an inline helper in an overlay that has the name of an EXE function (Fix_Mul64, Prim_AddF4…) is not
            # counted as an overlay function: its address is in the EXE and would add a fake «decompiled» range to
            # the overlay statistics
            # вбудовану допоміжну функцію в оверлеї, що має назву функції EXE (Fix_Mul64, Prim_AddF4…), не рахуємо
            # як функцію оверлею: її адреса лежить в EXE й додала б у статистику оверлею фіктивний
            # «декомпільований» діапазон
            if part != 'main' and addr is not None and addr < PARTS[part][5]:
                continue
            if addr is not None:
                res.append((addr, 0, name, True, tu))
                known.add(name) # a name is counted once even if the file defines it twice / назву рахуємо раз, навіть якщо файл визначає її двічі
    res.sort()
    for i, (addr, size, name, done, tu) in enumerate(res):
        if done and i + 1 < len(res):
            res[i] = (addr, res[i + 1][0] - addr, name, done, tu)
    return res


def main():
    args = sys.argv[1:]
    if '--stats' in args:
        for part in PARTS:
            fs = functions(part)
            if part == 'main':
                fs = [f for f in fs if not PSYQ[0] <= f[0] < PSYQ[1] and f[0] >= 0x800116B8]
            done = [f for f in fs if f[3]]
            size = sum(f[1] for f in fs)
            dsize = sum(f[1] for f in done)
            print(f'{part:5} functions {len(done):4}/{len(fs):4}   bytes {dsize:7}/{size:7} ({100 * dsize / max(size, 1):.1f}%)')
        return
    part = args[0] if args and not args[0].startswith('--') else 'main'
    lo = int(args[args.index('--from') + 1], 16) if '--from' in args else 0
    hi = int(args[args.index('--to') + 1], 16) if '--to' in args else 0xFFFFFFFF
    for addr, size, name, done, tu in functions(part):
        if lo <= addr < hi and not ('--todo' in args and done):
            print(f'{addr:08X} {size:6X} {"C  " if done else "asm"} {tu:10} {name}')


if __name__ == '__main__':
    main()
