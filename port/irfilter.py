#!/usr/bin/env python3
"""irfilter.py — turns the game's data with a PS1 address into external globals in clang's LLVM IR.

Input is a game TU compiled with `-S -emit-llvm -Xclang -disable-llvm-passes` (IR before optimization). Every
global listed in port/gen/syms_addr.txt (name and PS1 address, from gen_syms.py) becomes `external global <type>`:
its definition and initializer go away, so references resolve to the absolute symbol from syms_<arch>.s, i.e. to
the data in PS1 RAM loaded from the original files. Its alignment is set to what its PS1 address really has (at
most 8): clang would otherwise assume the ABI alignment of the type (16 for arrays on x86-64) and use aligned SSE
moves on data that the PS1 placed only 4-aligned. For the same reason the alignment of loads, stores and
memcpy/memset operands is capped at 4: on x86-64 clang marks every access to an array of 16 bytes or more as
16-aligned by the ABI rule, even for an external one. The optimization pipeline then runs on the filtered IR.

Usage: irfilter.py <syms_addr.txt> <in.ll> <out.ll>

irfilter.py — перетворює дані гри з адресою PS1 на зовнішні глобальні змінні в LLVM IR від clang.

Вхід — TU гри, скомпільований з `-S -emit-llvm -Xclang -disable-llvm-passes` (IR до оптимізації). Кожна глобальна
змінна з port/gen/syms_addr.txt (назва й адреса PS1, від gen_syms.py) стає `external global <тип>`: її означення й
ініціалізатор зникають, тож звертання йдуть на абсолютний символ із syms_<arch>.s, тобто на дані в RAM PS1,
завантажені з оригінальних файлів. Вирівнювання ставимо таке, яке справді має її адреса PS1 (не більше 8): інакше
clang брав би вирівнювання типу з ABI (16 для масивів на x86-64) і вживав би вирівняні SSE-пересилання для даних,
які PS1 розмістила з вирівнюванням лише на 4. З тієї ж причини вирівнювання завантажень, записів і операндів
memcpy/memset обмежуємо до 4: на x86-64 clang за правилом ABI позначає кожне звертання до масиву від 16 байтів як
вирівняне на 16, навіть до зовнішнього. Оптимізація потім іде вже по відфільтрованому IR.

Використання: irfilter.py <syms_addr.txt> <in.ll> <out.ll>
"""
import re
import sys

GLOBAL_RE = re.compile(r'^@("?)([\w.$]+)\1 = (.*)$')
KEYWORDS = re.compile(r"\b(global|constant)\b")
ACCESS_RE = re.compile(r"^\s+(?:%[\w.]+ = )?(?:load|store)\b")
ALIGN_RE = re.compile(r", align (\d+)")
PTR_ALIGN_RE = re.compile(r"\bptr align (\d+)")


def cap(m):
    return m.group(0) if int(m.group(1)) <= 4 else m.group(0).replace(m.group(1), "4")


def parse_type(s, i):
    """Returns the end index of the LLVM type that starts at s[i] / Повертає кінець типу LLVM, що починається з s[i]."""
    if s[i] in "[{<":
        depth = 0
        for j in range(i, len(s)):
            if s[j] in "[{<(":
                depth += 1
            elif s[j] in "]}>)":
                depth -= 1
                if depth == 0:
                    return j + 1
        raise ValueError("unbalanced type: " + s[i:i + 80])
    m = re.match(r'ptr(?: addrspace\(\d+\))?|%"[^"]*"|%[\w.$]+|[\w]+', s[i:])
    return i + m.end()


def main():
    addrs = {}
    for line in open(sys.argv[1]):
        name, addr = line.split()
        addrs[name] = int(addr, 16)
    out = []
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        m = GLOBAL_RE.match(line)
        if m and m.group(2) in addrs:
            rest = m.group(3)
            k = KEYWORDS.search(rest)
            if k is None:  # an alias or ifunc: leave it / псевдонім чи ifunc: не чіпаємо
                out.append(line)
                continue
            t0 = k.end() + 1
            ty = rest[t0:parse_type(rest, t0)]
            a = addrs[m.group(2)]
            align = min(a & -a, 8) if a else 8
            out.append(f"@{m.group(1)}{m.group(2)}{m.group(1)} = external global {ty}, align {align}\n")
            continue
        if ACCESS_RE.match(line):
            line = ALIGN_RE.sub(cap, line)
        elif "@llvm.mem" in line:
            line = PTR_ALIGN_RE.sub(cap, line)
        out.append(line)
    open(sys.argv[3], "w", encoding="utf-8", newline="\n").writelines(out)


if __name__ == "__main__":
    main()
