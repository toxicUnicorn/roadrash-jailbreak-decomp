#!/usr/bin/env python3
"""Temporarily keeps asm instead of NON_MATCHING drafts, to bisect semantic errors in the image.

  nm_select.py apply <backup_dir> [--files F ...] [--funcs NAME ...]
      --files: in these files all NON_MATCHING blocks are disabled (#if 0), #ifndef NON_MATCHING becomes #if 1
      --funcs: disables the NON_MATCHING block in which the function is defined
      Changed files are copied to backup_dir.
  nm_select.py restore <backup_dir>

tools/nm_image.sh calls this itself based on the NM_ASM_FILES / NM_ASM_FUNCS variables.

Тимчасово лишає asm замість NON_MATCHING-чернеток — для бісекції змістових помилок в образі.

  nm_select.py apply <backup_dir> [--files F ...] [--funcs NAME ...]
      --files: у цих файлах усі блоки NON_MATCHING вимикаються (#if 0), #ifndef NON_MATCHING — #if 1
      --funcs: вимикається блок NON_MATCHING, у якому визначено функцію
      Змінені файли копіюються в backup_dir.
  nm_select.py restore <backup_dir>

tools/nm_image.sh викликає це сам за змінними NM_ASM_FILES / NM_ASM_FUNCS.
"""
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import read_text, write_text  # noqa: E402

OPEN = re.compile(r'^#\s*(ifdef\s+NON_MATCHING\b|if\s+.*\bNON_MATCHING\b)')
NOPEN = re.compile(r'^#\s*ifndef\s+NON_MATCHING\b')


def backup(p, bdir):
    dst = bdir / str(p).replace('/', '__')
    if not dst.exists():
        shutil.copy2(p, dst)


def files_off(paths, bdir):
    for f in paths:
        p = Path(f)
        backup(p, bdir)
        out = []
        for l in read_text(p).splitlines(keepends=True):
            if OPEN.match(l):
                l = '#if 0 /* nm_select */\n'
            elif NOPEN.match(l):
                l = '#if 1 /* nm_select */\n'
            out.append(l)
        write_text(p, ''.join(out))
        print(f'{f}: all drafts are asm')


def funcs_off(names, bdir):
    srcs = list(Path('src').glob('*.c')) + list(Path('src').glob('ovl_*/*.c'))
    left = set(names)
    for p in srcs:
        lines = read_text(p).splitlines(keepends=True)
        changed = False
        opener = None
        for i, l in enumerate(lines):
            if OPEN.match(l):
                opener = i
            elif l.startswith(('#else', '#endif')):
                opener = None
            elif opener is not None:
                m = re.match(r'^[A-Za-z_][\w \*]*?\b(\w+)\([^;]*$', l)
                if m and m.group(1) in left:
                    lines[opener] = '#if 0 /* nm_select */\n'
                    left.discard(m.group(1))
                    changed = True
                    print(f'{p}: {m.group(1)} — asm')
        if changed:
            backup(p, bdir)
            write_text(p, ''.join(lines))
    for n in sorted(left):
        print(f'WARNING: NON_MATCHING block for {n} not found')


def restore(bdir):
    for b in bdir.iterdir():
        shutil.copy2(b, b.name.replace('__', '/'))
        b.unlink()


if __name__ == '__main__':
    cmd, bdir = sys.argv[1], Path(sys.argv[2])
    bdir.mkdir(parents=True, exist_ok=True)
    if cmd == 'restore':
        restore(bdir)
        sys.exit()
    args = sys.argv[3:]
    files, funcs, cur = [], [], None
    for a in args:
        if a in ('--files', '--funcs'):
            cur = files if a == '--files' else funcs
        else:
            cur.append(a)
    if files:
        files_off(files, bdir)
    if funcs:
        funcs_off(funcs, bdir)
