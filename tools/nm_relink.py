#!/usr/bin/env python3
"""Carries cross-module addresses over into the NON_MATCHING build so that it can be run.

In the NON_MATCHING build functions have different sizes, so symbols inside a module shift.
Modules (EXE, overlays F/G/I) are linked separately and refer to each other by fixed
addresses from build/*undefined_*_auto.txt, and data holds raw pointers (.word 0x8005C7A4).
Both kinds must be moved to the new addresses.

The «old address → new» mapping is built piecewise from the map files: for an address, the nearest symbol at or
below it in the original build is found, and the address's offset from that symbol is added to the symbol's new
address.

  nm_relink.py undef <orig_maps_dir> <nm_maps_dir>   — rewrites build/*undefined_*_auto.txt
  nm_relink.py ptrs  <orig_maps_dir> <nm_maps_dir>   — patches raw pointers in build/*.BIN and SLUS

Переносить міжмодульні адреси в NON_MATCHING-збірку, щоб її можна було запустити.

У NON_MATCHING-збірці функції мають інший розмір, тож символи всередині модуля зсуваються.
Модулі (EXE, оверлеї F/G/I) лінкуються окремо і звертаються один до одного за фіксованими
адресами з build/*undefined_*_auto.txt, а дані містять сирі покажчики (.word 0x8005C7A4).
Обидва види треба перенести на нові адреси.

Відображення «стара адреса → нова» будуємо за map-файлами частинами: для адреси беремо найближчий символ
оригінальної збірки, що лежить не вище за неї, і додаємо її зміщення від цього символу до його нової адреси.

  nm_relink.py undef <orig_maps_dir> <nm_maps_dir>   — переписує build/*undefined_*_auto.txt
  nm_relink.py ptrs  <orig_maps_dir> <nm_maps_dir>   — виправляє сирі покажчики в build/*.BIN і SLUS
"""
import bisect
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import EXE_BASE, MODULES, OVL_BASE, map_symbols, read_text, write_text  # noqa: E402

# module: (map, binary, image offset in the file, data asm)
# модуль: (map, двійковий файл, зміщення образу у файлі, asm даних)
DATA_ASM = {'exe': 'asm/data/data_main.data.s'} | {k: f'asm/ovl_{k}/data/ovl_{k}_data.data.s' for k in 'fgi'}
MODS = {k: (*MODULES['main' if k == 'exe' else k][:3], DATA_ASM[k]) for k in ('exe', 'f', 'g', 'i')}
END = re.compile(r'^\s+0x([0-9a-f]{8,16})\s+\w+_(?:DATA|BSS)_END = \.')


def load_map(p):
    syms, end = {}, 0
    for a, name in map_symbols(p):
        if a >= EXE_BASE:
            syms[name] = a
    for l in read_text_lines(p):
        m = END.match(l)
        if m:
            end = max(end, int(m.group(1), 16) & 0xFFFFFFFF)
    return syms, end


def read_text_lines(p):
    with open(p, encoding='utf-8', errors='replace') as f:
        yield from f


class Mod:
    def __init__(self, key, odir, ndir):
        self.key = key
        mp = MODS[key][0]
        self.osyms, self.oend = load_map(Path(odir) / mp)
        self.nsyms, self.nend = load_map(Path(ndir) / mp)
        self.start = EXE_BASE if key == 'exe' else OVL_BASE
        pairs = sorted({(a, self.nsyms[k]) for k, a in self.osyms.items() if k in self.nsyms})
        pairs.insert(0, (self.start, self.start))
        self.oa = [p[0] for p in pairs]
        self.na = [p[1] for p in pairs]

    def contains(self, a):
        return self.start <= a < self.oend

    def map(self, a):
        i = bisect.bisect_right(self.oa, a) - 1
        return self.na[i] + (a - self.oa[i])


def load_all(odir, ndir):
    return {k: Mod(k, odir, ndir) for k in MODS}


def target(mods, owner, name, a):
    """Module that address a, referenced from module owner, belongs to (None if outside the images).

    Модуль, до якого належить адреса a, на яку посилається модуль owner (None — поза образами)."""
    if mods['exe'].contains(a) and a < OVL_BASE:
        return mods['exe']
    if owner != 'exe':
        return mods[owner] if mods[owner].contains(a) else None
    # from the EXE into the overlay region: the overlay whose range contains the address; if there are several —
    # the one that has a symbol at this address; if there are still several — the EXE_OVL table
    # з EXE в регіон оверлеїв: оверлей, у діапазон якого потрапляє адреса; якщо таких кілька —
    # той, де за цією адресою є символ; якщо й так кілька — таблиця EXE_OVL
    cands = [k for k in 'fgi' if mods[k].contains(a)]
    if len(cands) > 1:
        cands = [k for k in cands if a in mods[k].osyms.values()] or cands
    if len(cands) > 1 and name in EXE_OVL:
        cands = [EXE_OVL[name]]
    if not cands:
        return None
    return mods[cands[0]] if len(cands) == 1 else '?'


# The EXE calls these addresses when a specific overlay is loaded
# EXE викликає ці адреси, коли завантажено конкретний оверлей
EXE_OVL = {
    # called from the race loop in main.c; it is the HUD frame function of G (in I another function lies at 0x8005E848)
    # викликають із циклу перегонів у main.c; це функція кадру HUD з G (в I за адресою 0x8005E848 лежить інша)
    'Hud_DrawFrame': 'g',
}


def cmd_undef(mods):
    files = {'exe': ['undefined_funcs_auto.txt', 'undefined_syms_auto.txt']}
    for k in 'fgi':
        files[k] = [f'ovl_{k}.undefined_funcs_auto.txt', f'ovl_{k}.undefined_syms_auto.txt']
    line = re.compile(r'^(\w+) = 0x([0-9A-Fa-f]+);')
    for owner, fl in files.items():
        changed = amb = 0
        for fn in fl:
            p = Path('build') / fn
            out = []
            for l in read_text(p).splitlines():
                m = line.match(l)
                if m:
                    name, a = m.group(1), int(m.group(2), 16)
                    t = target(mods, owner, name, a)
                    if t == '?':
                        amb += 1
                        print(f'  {owner}: {name} 0x{a:08X} — ambiguous overlay, leaving as is')
                    elif t is not None:
                        b = t.map(a)
                        if b != a:
                            l = f'{name} = 0x{b:08X};'
                            changed += 1
                out.append(l)
            write_text(p, '\n'.join(out) + '\n')
        print(f'{owner}: carried over {changed} addresses, ambiguous {amb}')


def cmd_ptrs(mods):
    word = re.compile(r'/\* [0-9A-F]+ ([0-9A-F]{8}) [0-9A-F]{8} \*/ \.word 0x([0-9A-Fa-f]{8})')
    for key, (mp, binf, hdr, asm) in MODS.items():
        m = mods[key]
        p = Path('build') / binf
        data = bytearray(p.read_bytes())
        n = 0
        for l in read_text(asm).splitlines():
            w = word.search(l)
            if not w:
                continue
            at, v = int(w.group(1), 16), int(w.group(2), 16)
            t = target(mods, key, '', v)
            if t is None or t == '?':
                continue
            nv, nat = t.map(v), m.map(at)
            off = nat - m.start + hdr
            old = int.from_bytes(data[off:off + 4], 'little')
            if old != v:
                sys.exit(f'{binf}: at 0x{nat:08X} expected 0x{v:08X}, found 0x{old:08X}')
            if nv != v:
                data[off:off + 4] = nv.to_bytes(4, 'little')
                n += 1
        if key == 'exe':
            # the PC0 entry point in the PS-X EXE header (offset 0x10) is hardcoded in asm/header.s — it is `start`
            # точку входу PC0 в заголовку PS-X EXE (зміщення 0x10) жорстко задано в asm/header.s — це `start`
            pc0 = int.from_bytes(data[0x10:0x14], 'little')
            npc0 = m.map(pc0)
            if npc0 != pc0:
                data[0x10:0x14] = npc0.to_bytes(4, 'little')
                print(f'{binf}: entry point 0x{pc0:08X} → 0x{npc0:08X}')
        p.write_bytes(data)
        print(f'{binf}: carried over {n} raw pointers')


def main():
    mode, odir, ndir = sys.argv[1:4]
    mods = load_all(odir, ndir)
    for k, m in mods.items():
        print(f'{k}: image 0x{m.start:08X}..0x{m.oend:08X} → ..0x{m.nend:08X}, pairs {len(m.oa)}')
    {'undef': cmd_undef, 'ptrs': cmd_ptrs}[mode](mods)


if __name__ == '__main__':
    main()
