#!/usr/bin/env python3
"""Splits a TU C file by function addresses.

Usage: split_tu.py <src.c> <header.h> <address> <new.c> [<address> <new.c> ...]

Functions (and INCLUDE_ASM/INCLUDE_RODATA) with address >= the given address move to the corresponding new.c.
All declarations (typedef, extern, prototypes, #define, static inline) from src.c are appended
to header.h in source order, and src.c and the new files include it.
Variable definitions (tentative definitions for $gp) stay where they are: in the
file their region ended up in. Addresses come from build/slus_010.53.map and the asm files.

Розрізає C-файл TU за адресами функцій.

Використання: split_tu.py <src.c> <header.h> <адреса> <new.c> [<адреса> <new.c> ...]

Функції (і INCLUDE_ASM/INCLUDE_RODATA) з адресою >= адреси переходять у відповідний new.c.
Усі оголошення (typedef, extern, прототипи, #define, static inline) з src.c дописуються
в header.h у тому самому порядку, що й у src.c, а src.c і нові файли його підключають.
Визначення змінних (tentative definitions для $gp) лишаються на своєму місці: у тому
файлі, куди потрапила їхня ділянка. Адреси беруться з build/slus_010.53.map і asm-файлів.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import ASM_ADDR, C_DEF, ROOT, asm_text_section, read_text  # noqa: E402

INC = re.compile(r'^INCLUDE_(ASM|RODATA)\("([^"]+)", (\w+)\);')
# a function definition line, except static ones (static inline goes to the header as a declaration)
# рядок визначення функції, крім static (static inline іде в заголовок як оголошення)
DEF = re.compile(r'^(?!typedef|static|extern)(?=[A-Za-z_])' + C_DEF.pattern.removeprefix('^'), C_DEF.flags)


def map_addrs():
    # the addresses are not taken from the .map: after a failed split it describes a build with shifted addresses
    # адреси беремо не з .map: після невдалого розрізання він описує збірку зі зсунутими адресами
    addrs = {}
    for line in (ROOT / 'symbol_addrs.txt').read_text(encoding='utf-8').splitlines():
        m = re.match(r'^(\w+)\s*=\s*0x([0-9A-Fa-f]{8});', line)
        if m:
            addrs.setdefault(m.group(1), int(m.group(2), 16))
    return addrs


def chunks(lines):
    """Splits a file into top-level chunks: (kind, name, lines). A comment before a chunk belongs to it.

    Ділить файл на верхньорівневі шматки: (вид, ім'я, рядки). Коментар перед шматком належить йому."""
    out, pending, i = [], [], 0
    while i < len(lines):
        line = lines[i]
        if line.startswith('//'):
            pending.append(line)
            i += 1
            continue
        if not line.strip():
            if not pending:
                out.append(('blank', None, ['']))
            i += 1
            continue
        m, d = INC.match(line), DEF.match(line)
        if m:
            kind, name, body = 'func', m.group(3), [line]
            i += 1
        elif d or line.startswith('static inline'):
            j = lines.index('}', i)
            kind, name, body = ('func', d.group(1), lines[i:j + 1]) if d else ('decl', None, lines[i:j + 1])
            i = j + 1
        elif re.match(r'^(typedef )?(struct|union|enum)\b.*\{\s*$', line):
            j = i
            while not lines[j].startswith('}'):
                j += 1
            kind, name, body = 'decl', None, lines[i:j + 1]
            i = j + 1
        elif line.startswith('#include'):
            kind, name, body = 'include', None, [line]
            i += 1
        elif line.startswith(('#', 'extern', 'typedef')) or (
                re.search(r'\w\s*\(', line) and '(*' not in line):
            kind, name, body = 'decl', None, [line]
            i += 1
        else:
            kind, name, body = 'var', None, [line]
            i += 1
        out.append((kind, name, pending + body))
        pending = []
    return out


def main():
    src, header = Path(sys.argv[1]), Path(sys.argv[2])
    cuts = [(int(a, 16), Path(f)) for a, f in zip(sys.argv[3::2], sys.argv[4::2])]
    cuts.sort()
    addrs = map_addrs()
    asm_dir = None
    lines = src.read_text(encoding='utf-8').split('\n')
    parts = {f: [] for _, f in cuts}
    parts[src] = []
    decls, includes = [], []
    cur = src
    for kind, name, body in chunks(lines):
        if kind == 'func' and any(l.startswith('INCLUDE_RODATA') for l in body):
            # rodata stays next to its function
            # rodata лишається поруч зі своєю функцією
            parts[cur].append(body)
        elif kind == 'func':
            a = None
            for l in body:
                mm = INC.match(l)
                if mm:
                    asm_dir = mm.group(2)
                    p = ROOT / mm.group(2) / f'{mm.group(3)}.s'
                    t = ASM_ADDR.search(asm_text_section(read_text(p))) if p.exists() else None
                    a = int(t.group(1), 16) if t else None
            if a is None:
                m = re.match(r'func_([0-9A-F]{8})$', name)
                a = int(m.group(1), 16) if m else addrs.get(name)
            assert a is not None, name
            cur = src
            for ca, f in cuts:
                if a >= ca:
                    cur = f
            parts[cur].append(body)
        elif kind == 'include':
            includes.append(body[0])
        elif kind == 'decl':
            decls.append(body)
        else:
            parts[cur].append(body)

    guard = header.stem.upper() + '_H'
    htext = header.read_text(encoding='utf-8') if header.exists() else ''
    hbody = '\n\n'.join('\n'.join(b) for b in decls)
    # prototypes of all C functions: other TUs call them without implicit declarations
    # (except those that some .c declares itself, sometimes with a different type, like Fix_Mul64 in vecmath.c)
    # прототипи всіх C-функцій: інші TU викликають їх без неявних оголошень
    # (крім тих, що якийсь .c оголошує сам, іноді з іншим типом, як Fix_Mul64 у vecmath.c)
    own_decls = ''.join(p.read_text(encoding='utf-8') for p in (ROOT / 'src').glob('*.c')
                        if p not in parts)
    protos = [l.rstrip(' {') + ';' for b in sum(parts.values(), []) for l in b
              if DEF.match(l) and not re.search(r'^[^\n]*\b' + DEF.match(l).group(1) + r'\([^\n]*\);',
                                                own_decls, re.M)]
    # and those that the header already declares (repeated split)
    # і тих, що їх заголовок уже оголошує (повторне розрізання)
    protos = [d for d in protos if not re.search(r'\b' + DEF.match(d[:-1] + ' {').group(1) + r'\(', htext)]
    if protos:
        hbody += '\n\n' + '\n'.join(protos)
    if htext:
        htext = htext.replace(f'#endif // {guard}\n', hbody + f'\n\n#endif // {guard}\n')
    else:
        htext = (f'#ifndef {guard}\n#define {guard}\n\n' + '\n'.join(includes) + '\n\n'
                 + hbody + f'\n\n#endif // {guard}\n')
    header.write_text(re.sub(r'\n{3,}', '\n\n', htext), encoding='utf-8', newline='\n')
    # $gp variables (tentative definitions) in the mega-TU were visible to all functions via $gp, so
    # each TU that uses them also gets a definition (.comm, the linker merges them).
    # Змінні з $gp (tentative definitions) у мега-TU бачили всі функції через $gp, тож
    # кожен TU, що їх використовує, теж отримує визначення (.comm, лінкер їх зливає).
    for f, items in parts.items():
        own = '\n'.join('\n'.join(b) for b in items)
        extra = []
        for g, gitems in parts.items():
            if g == f:
                continue
            for b in gitems:
                code = [l for l in b if not l.startswith('//')]
                if len(code) != 1 or not re.sub(r'\s*//.*$', '', code[0]).endswith(';') \
                        or code[0].startswith('INCLUDE'):
                    continue
                m = re.search(r'\(\*(\w+)\)', code[0]) or re.search(r'(\w+)\s*(\[[^]]*\])*\s*;', code[0])
                if m and re.search(r'\b' + m.group(1) + r'\b', own) and code[0] not in own:
                    extra.append(code[0])
                    own += '\n' + code[0]
        if extra:
            items.insert(0, extra + [''])
    hinc = f'#include "{header.name}"'
    for f, items in parts.items():
        incs = includes + ([hinc] if hinc not in includes else [])
        if f != src and f.exists():
            sys.exit(f'{f} already exists')
        text = '\n'.join(incs) + '\n\n' + '\n'.join('\n'.join(b) for b in items)
        text = re.sub(r'\n{3,}', '\n\n', text).strip('\n') + '\n'
        if f != src:
            text = text.replace(f'"{asm_dir}"', f'"asm/nonmatchings/{f.stem}"')
        f.write_text(text, encoding='utf-8', newline='\n')
        print(f, sum(1 for b in items if any(INC.match(l) or DEF.match(l) for l in b)))


if __name__ == '__main__':
    main()
