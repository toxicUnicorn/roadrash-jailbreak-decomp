#!/usr/bin/env python3
"""asmfilter.py — strips from clang assembly the data definitions that have a PS1 address.

Input is `clang -S -fcommon` output for a game TU. For names listed by gen_syms.py: the `.comm _x,...` line is
removed, and in initialized data `.globl _x` and the `_x:` label are dropped (the bytes stay, unnamed). Then all
references, including those from this TU, go to the absolute symbol from syms.s, i.e. to the data in PS1 RAM
loaded from the original files.

Usage: asmfilter.py <names.txt> <in.s> <out.s>

asmfilter.py — прибирає з асемблера clang означення даних, що мають адресу PS1.

Вхід — `clang -S -fcommon` для TU гри. Для назв зі списку gen_syms.py: рядок `.comm _x,...` видаляємо,
а в ініціалізованих даних прибираємо `.globl _x` і мітку `_x:` (байти лишаються без назви). Тоді всі звертання,
зокрема й з цього TU, ідуть на абсолютний символ із syms.s, тобто на дані в RAM PS1, завантажені з оригінальних
файлів.

Використання: asmfilter.py <names.txt> <in.s> <out.s>
"""
import re
import sys


def main():
    names = set(open(sys.argv[1]).read().split())
    out = []
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        s = line.strip()
        m = re.match(r"\.comm\s+_(\w+),", s)
        if m and m.group(1) in names:
            continue
        m = re.match(r"\.globl\s+_(\w+)$", s)
        if m and m.group(1) in names:
            continue
        m = re.match(r"_(\w+):", s)
        if m and m.group(1) in names and not s.startswith("_" + m.group(1) + ":#") :
            out.append("# (PS1 address) " + line)
            continue
        out.append(line)
    open(sys.argv[3], "w", encoding="utf-8", newline="\n").writelines(out)


if __name__ == "__main__":
    main()
