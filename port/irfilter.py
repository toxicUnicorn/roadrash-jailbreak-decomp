#!/usr/bin/env python3
"""irfilter.py — turns the game's data with a PS1 address into external globals in clang's LLVM IR.

Input is a game TU compiled with `-S -emit-llvm -Xclang -disable-llvm-passes` (IR before optimization). Every
global listed in port/gen/syms_addr.txt (name and PS1 address, from gen_syms.py) becomes `external global <type>`:
its definition and initializer go away, so references resolve to the absolute symbol from syms_<arch>.s, i.e. to
the data in PS1 RAM loaded from the original files. Its alignment is set to what its PS1 address really has (at
most 8): clang would otherwise assume the ABI alignment of the type (16 for arrays on x86-64) and use aligned SSE
moves on data that the PS1 placed only 4-aligned. For the same reason the alignment of loads, stores and
memcpy/memset operands is capped at 4: on x86-64 clang marks every access to an array of 16 bytes or more as
16-aligned by the ABI rule, even for an external one. On AArch64 (the Switch) every load and store through a 32-bit
pointer (P32, ptr addrspace(270/271)) goes through an addrspacecast to an ordinary pointer: the AArch64 backend
writes a value truncated to 8 or 16 bits through such a pointer with a full 32-bit store (clang 23: p->s8field =
int_expr becomes str w), which overwrote the neighbouring bytes. In 64-bit builds a signed 32-bit number turned into a
pointer (`(u8*)s32_var`) is zero-extended instead of sign-extended: PS1 addresses start at 0x80000000, so as signed
numbers they are negative and the pointer would become 0xFFFFFFFF80... The optimization pipeline then runs on the
filtered IR.

Usage: irfilter.py <syms_addr.txt> <in.ll> <out.ll>

irfilter.py — перетворює дані гри з адресою PS1 на зовнішні глобальні змінні в LLVM IR від clang.

Вхід — TU гри, скомпільований з `-S -emit-llvm -Xclang -disable-llvm-passes` (IR до оптимізації). Кожна глобальна
змінна з port/gen/syms_addr.txt (назва й адреса PS1, від gen_syms.py) стає `external global <тип>`: її означення й
ініціалізатор зникають, тож звертання йдуть на абсолютний символ із syms_<arch>.s, тобто на дані в RAM PS1,
завантажені з оригінальних файлів. Вирівнювання ставимо таке, яке справді має її адреса PS1 (не більше 8): інакше
clang брав би вирівнювання типу з ABI (16 для масивів на x86-64) і вживав би вирівняні SSE-пересилання для даних,
які PS1 розмістила з вирівнюванням лише на 4. З тієї ж причини вирівнювання завантажень, записів і операндів
memcpy/memset обмежуємо до 4: на x86-64 clang за правилом ABI позначає кожне звертання до масиву від 16 байтів як
вирівняне на 16, навіть до зовнішнього. На AArch64 (Switch) кожне завантаження й запис через 32-бітний вказівник (P32,
ptr addrspace(270/271)) іде через addrspacecast у звичайний вказівник: бекенд AArch64 значення, урізане до 8 чи
16 біт, пише через такий вказівник повним 32-бітним записом (clang 23: p->s8поле = int_вираз стає str w), і це
затирало сусідні байти. У 64-бітних збірках знакове 32-бітне число, перетворене на вказівник (`(u8*)s32_змінна`),
розширюємо нулями, а не знаком: адреси PS1 починаються з 0x80000000, тож як знакові числа вони від'ємні, і вказівник
став би 0xFFFFFFFF80... Оптимізація потім іде вже по відфільтрованому IR.

Використання: irfilter.py <syms_addr.txt> <in.ll> <out.ll>
"""
import re
import sys

GLOBAL_RE = re.compile(r'^@("?)([\w.$]+)\1 = (.*)$')
KEYWORDS = re.compile(r"\b(global|constant)\b")
ACCESS_RE = re.compile(r"^\s+(?:%[\w.]+ = )?(?:load|store)\b")
ALIGN_RE = re.compile(r", align (\d+)")
PTR_ALIGN_RE = re.compile(r"\bptr align (\d+)")
# a memcpy/memmove/memset whose destination is a 32-bit pointer: the backend miscompiles it the same way (a struct
# copy through P32 writes its 1- and 2-byte pieces with 32-bit stores), so the destination is cast too and the call
# goes to the .p0 form of the intrinsic (group 1 — the name up to the destination's address space). A P32 source is
# cast as well (P32_MEMSRC_RE): a copy LLVM turns into a library call cannot take one at all
# memcpy/memmove/memset, у яких призначення — 32-бітний вказівник: бекенд хибно компілює і їх (копія структури через
# P32 пише свої 1- і 2-байтові частини 32-бітними записами), тож призначення теж приводимо, а виклик іде до форми .p0
# цього intrinsic (група 1 — назва до адресного простору призначення). Джерело P32 так само приводимо
# (P32_MEMSRC_RE): копію, яку LLVM перетворює на виклик бібліотеки, з таким джерелом не скомпілювати взагалі
P32_MEM_RE = re.compile(r"(@llvm\.mem(?:cpy|move|set)(?:\.inline)?\.)p27[01]((?:\.p\d+)?\.i\d+)\(ptr addrspace\((27[01])\) ((?:align \d+ )?)(%[\w.$]+)")
P32_MEMSRC_RE = re.compile(r"(@llvm\.mem(?:cpy|move)(?:\.inline)?\.p0\.)p27[01](\.i\d+\(ptr (?:align \d+ )?%[\w.$]+, )ptr addrspace\((27[01])\) ((?:align \d+ )?)(%[\w.$]+)")
# the address operand of a load/store through a 32-bit pointer: the last pointer before ", align" or the end
# операнд-адреса завантаження/запису через 32-бітний вказівник: останній вказівник перед ", align" або кінцем
P32_ADDR_RE = re.compile(r"ptr addrspace\((27[01])\) (%[\w.$]+|%\"[^\"]*\")(?=, align|, !|\s*$)")

# a sign extension and its use as an address: %a = sext i32 %x to i64 / %p = inttoptr i64 %a to ptr
# розширення знаком і його вживання як адреси
SEXT_RE = re.compile(r"^\s+(%[\w.]+) = sext i32 (\S+) to i64")
INTTOPTR_RE = re.compile(r"(\binttoptr i64 )(%[\w.]+)( to ptr)")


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
    aarch64 = False
    ncast = 0
    sext = {}  # i64 value -> its signed 32-bit source, in the current function / значення i64 -> його 32-бітне джерело
    need_decl = set()  # intrinsics the rewritten calls use / intrinsic, які вживають переписані виклики
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        if line.startswith("target triple") and '"aarch64' in line:
            aarch64 = True
        if line.startswith("define "):
            sext.clear()
        m = SEXT_RE.match(line)
        if m:
            sext[m.group(1)] = m.group(2)
        m = INTTOPTR_RE.search(line)
        if m and m.group(2) in sext:
            tmp = f"%ptrzext.{ncast}"
            ncast += 1
            out.append(f"  {tmp} = zext i32 {sext[m.group(2)]} to i64\n")
            line = line[:m.start()] + m.group(1) + tmp + m.group(3) + line[m.end():]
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
            m = P32_ADDR_RE.search(line) if aarch64 else None
            if m:
                tmp = f"%p32cast.{ncast}"
                ncast += 1
                indent = line[:len(line) - len(line.lstrip())]
                out.append(f"{indent}{tmp} = addrspacecast ptr addrspace({m.group(1)}) {m.group(2)} to ptr\n")
                line = line[:m.start()] + "ptr " + tmp + line[m.end():]
        elif "@llvm.mem" in line:
            line = PTR_ALIGN_RE.sub(cap, line)
            m = P32_MEM_RE.search(line) if aarch64 and not line.startswith("declare") else None
            if m:
                tmp = f"%p32cast.{ncast}"
                ncast += 1
                indent = line[:len(line) - len(line.lstrip())]
                out.append(f"{indent}{tmp} = addrspacecast ptr addrspace({m.group(3)}) {m.group(5)} to ptr\n")
                fn = f"{m.group(1)}p0{m.group(2)}"
                line = line[:m.start()] + f"{fn}(ptr {m.group(4)}{tmp}" + line[m.end():]
                need_decl.add(fn)
            m = P32_MEMSRC_RE.search(line) if aarch64 and not line.startswith("declare") else None
            if m:
                tmp = f"%p32cast.{ncast}"
                ncast += 1
                indent = line[:len(line) - len(line.lstrip())]
                out.append(f"{indent}{tmp} = addrspacecast ptr addrspace({m.group(3)}) {m.group(5)} to ptr\n")
                fn = f"{m.group(1)}p0{m.group(2).split('(')[0]}"
                line = line[:m.start()] + f"{m.group(1)}p0{m.group(2)}ptr {m.group(4)}{tmp}" + line[m.end():]
                need_decl.add(fn)
        out.append(line)
    # declarations of the .p0 intrinsics that the module did not declare itself
    # оголошення intrinsic .p0, яких модуль сам не оголосив
    text = "".join(out)
    for fn in sorted(need_decl):
        if f"declare void {fn}(" not in text:
            n = fn.rsplit(".i", 1)[1]
            srcs = fn.split(".")[3:-1]  # the source's address space for memcpy/memmove / адресний простір джерела
            if "memset" in fn:
                args = f"ptr, i8, i{n}, i1"
            else:
                src = "ptr" if srcs[-1] == "p0" else f"ptr addrspace({srcs[-1][1:]})"
                args = f"ptr, {src}, i{n}, i1"
            out.append(f"declare void {fn}({args})\n")
    open(sys.argv[3], "w", encoding="utf-8", newline="\n").writelines(out)


if __name__ == "__main__":
    main()
