#!/usr/bin/env python3
"""check_p32.py — finds PS1-data variables of pointer type that lack P32 (64-bit port builds).

A variable that lives at its PS1 address (port/gen/syms.txt) is 4 bytes wide there; declared as a plain pointer it
would be read and written as 8 bytes in a 64-bit build and clobber its neighbour. The compiler only complains when
two declarations disagree, so this script reads clang's AST of every game TU (x86_64, -fms-extensions) and lists
every such variable whose type has a pointer without __ptr32. Run in WSL from the repository root.

Usage: check_p32.py [files...]   (default: src/*.c src/ovl_*/*.c)

check_p32.py — шукає змінні з даних PS1 типу «покажчик» без P32 (64-бітні збірки порту).

Змінна, що лежить на своїй адресі PS1 (port/gen/syms.txt), там завширшки 4 байти; оголошена звичайним
покажчиком, у 64-бітній збірці вона читалася б і писалася як 8 байтів і затирала б сусідню. Компілятор свариться
лише тоді, коли два оголошення не збігаються, тож скрипт читає AST clang для кожного TU гри (x86_64,
-fms-extensions) і перелічує всі такі змінні, у типі яких є покажчик без __ptr32. Запускати у WSL з кореня
репозиторію.
"""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
FLAGS = ["-fsyntax-only", "-w", "-std=gnu89", "-fms-extensions", "-fno-builtin", "-DNON_MATCHING", "-DPC_PORT",
         "-DM2CTX", "-DINCLUDE_ASM(F,N)=", "-DINCLUDE_RODATA(F,N)=", "-Iport/include", "-Iinclude", "-Isrc",
         "-Isrc/ovl_f", "-Isrc/ovl_g", "-Isrc/ovl_i", "-Wno-error=incompatible-pointer-types",
         "-Wno-error=int-conversion", "-Xclang", "-ast-dump", "-fno-color-diagnostics"]
TYPEDEF_RE = re.compile(r"TypedefDecl 0x[0-9a-f]+ <[^>]*> \S+ (?:referenced )?(\w+) '([^']*)'")
DECL_RE = re.compile(r"VarDecl 0x[0-9a-f]+ (?:prev 0x[0-9a-f]+ )?<[^>]*> \S+ (?:used |referenced )?(\w+) '([^']*)'(?::'([^']*)')?")


def bad_type(t):
    """True if some '*' in the type is not followed by __ptr32 (for a function pointer only its own '(*' counts:
    the return and parameter types are native) / Істина, якщо якийсь '*' у типі не має __ptr32 (для покажчика на
    функцію важить лише його власний '(*': типи результату й параметрів нативні)."""
    m = re.search(r"\((\*[^()]*)\)\s*\(", t)
    if m:
        t = m.group(1)
    return any(not t[m.end():].lstrip().startswith("__ptr32") for m in re.finditer(r"\*", t))


def main():
    os.chdir(ROOT)
    clang = os.path.join(os.environ.get("LLVM_MINGW", ""), "bin", "x86_64-w64-mingw32-clang")
    syms = set(open("port/gen/syms.txt").read().split())
    files = sys.argv[1:] or sorted(glob.glob("src/*.c") + glob.glob("src/ovl_*/*.c"))
    found = {}
    for f in files:
        out = subprocess.run([clang] + FLAGS + [f], capture_output=True, text=True, errors="replace").stdout
        ptr_typedefs = set()  # typedef names of pointer types / назви typedef для типів-покажчиків
        for line in out.splitlines():
            m = TYPEDEF_RE.search(line)
            if m and "*" in m.group(2).split("(")[0] + "".join(re.findall(r"\(\*[^)]*\)", m.group(2))):
                ptr_typedefs.add(m.group(1))
        for line in out.splitlines():
            m = DECL_RE.search(line)
            # a typedef can hide a pointer: then the desugared type (after ':') shows it; clang prints P32 there as a
            # prefix, so a desugared pointer type is checked only for having __ptr32 at all
            # typedef може сховати покажчик: тоді його видно в типі без цукру (після ':'); clang друкує там P32
            # префіксом, тож тип без цукру перевіряємо лише на наявність __ptr32
            if not m or m.group(1) not in syms:
                continue
            t, d = m.group(2), m.group(3) or ""
            hidden = any(re.search(r"\b%s\b" % n, t) for n in ptr_typedefs)
            if bad_type(t) or ("__ptr32" not in t + d and ("*" in d or hidden)):
                loc = re.search(r"<([^>]*)>", line).group(1).split(",")[0]
                found.setdefault((m.group(1), m.group(2)), set()).add(f if loc.startswith(("line", "col")) else loc)
    for (name, t), where in sorted(found.items()):
        print(f"{name}: '{t}'  {' '.join(sorted(where))}")
    print(f"{len(found)} variable(s) without P32", file=sys.stderr)
    sys.exit(1 if found else 0)


if __name__ == "__main__":
    main()
