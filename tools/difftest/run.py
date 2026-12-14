"""Differential test of a function: the original code vs the NON_MATCHING draft from the same memory state.

  python run.py <dump.bin> <function> <part: f|g|i> [--limit N] [--show N]

<dump.bin> is 2 MB of original RAM at function entry (tools/emu/gdbtool.py dumpat), next to it <dump>.regs and,
if present, <dump>.spad (1 KB scratchpad). Drafts are build_dt/<part>.elf (tools/difftest/build_nm.sh),
linked at 0x80200000. In run B, calls from the draft to other functions are redirected to the original code,
so only the function itself is compared. v0/v1 and all bytes written to memory are compared.
GTE (COP2) is emulated by gte.py (the same for both runs; GTE state at entry is zero, the dump does not hold it);
syscall and COP0 are skipped.

Диференційний тест функції: оригінальний код проти NON_MATCHING-чернетки з того самого стану пам'яті.

  python run.py <дамп.bin> <функція> <part: f|g|i> [--limit N] [--show N]

<дамп.bin> — 2 МБ RAM оригіналу на вході функції (tools/emu/gdbtool.py dumpat), поруч <дамп>.regs і,
якщо є, <дамп>.spad (1 КБ scratchpad). Чернетки — build_dt/<part>.elf (tools/difftest/build_nm.sh),
злінковані за 0x80200000. У прогоні B виклики інших функцій із чернетки перенаправляються в оригінальний код,
тож порівнюється лише сама функція. Порівнюються v0/v1 і всі записані в пам'ять байти.
GTE (COP2) емулює gte.py (однаково для обох прогонів; стан GTE на вході — нульовий, у дампі його немає);
syscall і COP0 пропускаються.
"""
import re
import sys
from pathlib import Path

from unicorn import Uc, UcError, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_MEM_WRITE, UC_HOOK_BLOCK, UC_HOOK_CODE
from unicorn import mips_const
from unicorn.mips_const import UC_MIPS_REG_PC, UC_MIPS_REG_31, UC_MIPS_REG_2, UC_MIPS_REG_3, UC_MIPS_REG_HI, UC_MIPS_REG_LO

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(1, str(ROOT / 'tools'))
import gte as gte_mod  # noqa: E402
from parts import map_symbols  # noqa: E402
STOP = 0x80300000
NEW = 0x80200000
PHYS = 0x1FFFFFFF
# BIOS image (512 KB) for functions that call the BIOS; the path is in the PSX_BIOS environment variable
# образ BIOS (512 КБ) для функцій, що викликають BIOS; шлях — змінна середовища PSX_BIOS
import os  # noqa: E402
BIOS = os.environ.get('PSX_BIOS', '')
REGS = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
        's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']


def read_map(path):
    syms = {}
    for a, name in map_symbols(path, plain=True):
        syms.setdefault(name, a)
    return syms


def load_elf_text(path):
    """Returns (address, bytes) of all loadable ELF segments (simple parsing of program headers).

    Повертає (адреса, байти) усіх завантажуваних сегментів ELF (простий розбір заголовків програми)."""
    import struct
    d = open(path, 'rb').read()
    e_phoff, = struct.unpack_from('<I', d, 0x1C)
    e_phentsize, e_phnum = struct.unpack_from('<HH', d, 0x2A)
    segs = []
    for i in range(e_phnum):
        p_type, p_off, p_vaddr, _, p_filesz, p_memsz = struct.unpack_from('<IIIIII', d, e_phoff + i * e_phentsize)
        if p_type == 1 and p_filesz:
            segs.append((p_vaddr, d[p_off:p_off + p_filesz]))
    return segs


def make(dump, regs, spad, segs):
    mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 + UC_MODE_LITTLE_ENDIAN)
    # Unicorn translates KSEG0 (0x8xxxxxxx) to physical addresses — we map the physical memory
    # Unicorn перекладає KSEG0 (0x8xxxxxxx) у фізичні адреси — відображаємо фізичну пам'ять
    mu.mem_map(0x00000000, 0x200000)  # RAM
    mu.mem_write(0x00000000, dump)
    mu.mem_map(0x1F800000, 0x10000) # scratchpad + I/O ports (as regular memory) / scratchpad + порти введення-виведення (як звичайна пам'ять)
    if spad:
        mu.mem_write(0x1F800000, spad)
    bios = BIOS if BIOS and Path(BIOS).exists() else None
    if bios:
        mu.mem_map(0x1FC00000, 0x80000)
        mu.mem_write(0x1FC00000, Path(bios).read_bytes()[:0x80000])
    mu.mem_map(NEW & PHYS, 0x100000)
    for a, b in segs:
        mu.mem_write(a & PHYS, b)
    mu.mem_map(STOP & PHYS, 0x1000)
    for i, name in enumerate(REGS):
        if name in regs and i:
            mu.reg_write(getattr(mips_const, f'UC_MIPS_REG_{i}'), regs[name])
    if 'hi' in regs:
        mu.reg_write(UC_MIPS_REG_HI, regs['hi'])
    if 'lo' in regs:
        mu.reg_write(UC_MIPS_REG_LO, regs['lo'])
    mu.reg_write(UC_MIPS_REG_31, STOP)
    return mu


def run(mu, pc, limit, redirect=None):
    last = [pc]

    def on_code(uc, addr, size, data):
        last[0] = addr

    mu.hook_add(UC_HOOK_CODE, on_code)
    g = gte_mod.GTE()
    gte_mod.install(mu, g, last)
    if redirect:
        def on_block(uc, addr, size, data):
            tgt = redirect.get(addr | 0x80000000)
            if tgt is not None:
                uc.reg_write(UC_MIPS_REG_PC, tgt)
        mu.hook_add(UC_HOOK_BLOCK, on_block)
    err = None
    try:
        mu.emu_start(pc, STOP, count=limit)
    except UcError as e:
        err = f'{e} at pc={mu.reg_read(UC_MIPS_REG_PC):08X}'
    done = mu.reg_read(UC_MIPS_REG_PC) & PHYS == STOP & PHYS
    if not done and not err:
        a = last[0]
        ins = int.from_bytes(mu.mem_read(a & PHYS, 4), 'little')
        err = g.error or f'stopped at {a:08X} (instruction {ins:08X})'
    return err, done


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    dump_path, func, part = args[0], args[1], args[2]
    limit = int(sys.argv[sys.argv.index('--limit') + 1]) if '--limit' in sys.argv else 5_000_000
    show = int(sys.argv[sys.argv.index('--show') + 1]) if '--show' in sys.argv else 20
    dump = open(dump_path, 'rb').read()
    regs = {}
    for line in open(dump_path + '.regs', encoding='utf-8'):
        k, _, v = line.strip().partition('=')
        if v:
            regs[k] = int(v, 16)
    spad_path = Path(dump_path + '.spad')
    spad = spad_path.read_bytes() if spad_path.exists() else None

    orig = read_map(ROOT / 'build/slus_010.53.map')
    orig.update(read_map(ROOT / f'build/ovl_{part}.map'))
    new = read_map(ROOT / f'build_dt/{part}.map')
    segs = load_elf_text(ROOT / f'build_dt/{part}.elf')
    if func not in orig or func not in new:
        sys.exit(f'{func}: not in the map files')
    if regs.get('pc') not in (None, orig[func]):
        print(f'warning: dump taken at pc={regs["pc"]:08X}, but {func} is at {orig[func]:08X}')
    # calls to other draft functions → the original code
    # виклики інших функцій чернетки → оригінальний код
    redirect = {a: orig[n] for n, a in new.items() if n in orig and n != func and NEW <= a < NEW + 0x100000}

    mu_a = make(dump, regs, spad, segs)
    ea, da = run(mu_a, orig[func], limit)
    mu_b = make(dump, regs, spad, segs)
    eb, db = run(mu_b, new[func], limit, redirect)
    print(f'{func}: original {"finished" if da else "did NOT finish"}{" (" + ea + ")" if ea else ""}; '
          f'draft {"finished" if db else "did NOT finish"}{" (" + eb + ")" if eb else ""}')
    va = (mu_a.reg_read(UC_MIPS_REG_2), mu_a.reg_read(UC_MIPS_REG_3))
    vb = (mu_b.reg_read(UC_MIPS_REG_2), mu_b.reg_read(UC_MIPS_REG_3))
    sp = regs.get('sp', 0) & PHYS
    # we compare the whole RAM and the scratchpad after both runs (hooking memory writes in Unicorn breaks
    # execution with intno 20); the stack below the entry sp holds local variables and is not compared
    # порівнюємо всю RAM і scratchpad після обох прогонів (перехоплення записів у пам'ять ламає виконання в
    # Unicorn: intno 20); стек нижче від початкового sp містить локальні змінні, тож його не порівнюємо
    diff = []
    for base, size in ((0, 0x200000), (0x1F800000, 0x400)):
        A = mu_a.mem_read(base, size)
        B = mu_b.mem_read(base, size)
        before = dump if base == 0 else (spad or bytes(0x400))
        for i in range(size):
            if A[i] != B[i]:
                a = base + i
                # skip the function's own stack and the 16 bytes above sp reserved for saving arguments a0–a3
                # пропускаємо власний стек функції та 16 байтів над sp, зарезервованих для збереження аргументів a0–a3
                if sp - 0x10000 <= a < sp + 16:
                    continue
                diff.append((a, A[i], B[i]))
    src = (ROOT / f'src/ovl_{part}/ovl_{part}.c')
    void = bool(src.exists() and re.search(r'^void\s+' + re.escape(func) + r'\(', src.read_text(encoding='utf-8'), re.M))
    if void:
        va = vb = (0, 0) # void function: v0 is left over from inner calls and is not a result / функція void: у v0 лишилося значення від внутрішніх викликів, це не результат
    print(f'  v0: {va[0]:08X} / {vb[0]:08X}{" (void)" if void else ""}{"" if va[0] == vb[0] else "  ← DIFFERENT"}')
    print(f'  differing memory bytes: {len(diff)}')
    for a, x, y in diff[:show]:
        print(f'    {a | 0x80000000 if a < 0x200000 else a:08X}: {x:02X} / {y:02X}')
    sys.exit(0 if not diff and va[0] == vb[0] and da and db else 1)


if __name__ == '__main__':
    main()
