"""Shared project layout for the tools: parts (EXE and overlays) and their C files.

Each part consists of several C files (TUs); for each one splat writes asm into
asm/.../nonmatchings/<tu>/. The TU list is taken from the splat yaml configs.
Also holds helpers that several tools need: UTF-8 text I/O and parsers for splat asm, GNU ld map files
and C function definitions.

Спільна розкладка проєкту для інструментів: частини (EXE й оверлеї) та їхні C-файли.

Кожна частина складається з кількох C-файлів (TU); для кожного splat пише asm у
asm/.../nonmatchings/<tu>/. Список TU береться з yaml-конфігів splat.
Тут-таки допоміжні функції, потрібні кільком інструментам: читання й запис тексту в UTF-8, розбір
asm від splat, map-файлів GNU ld і визначень функцій C.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

EXE_BASE = 0x80010000   # vram of the EXE body / vram тіла EXE
EXE_HEADER = 0x800      # PS-X EXE header size / розмір заголовка PS-X EXE
OVL_BASE = 0x8005B5E8   # overlay load address (gOverlayArea) / адреса завантаження оверлеїв (gOverlayArea)

# part: (yaml, nonmatchings asm root, src folder, original, build, vram->file base)
# частина: (yaml, asm-корінь nonmatchings, src-тека, оригінал, збірка, база vram->файл)
PARTS = {
    'main': ('splat.yaml', 'asm/nonmatchings', 'src', 'disc/SLUS_010.53', 'build/SLUS_010.53', EXE_BASE - EXE_HEADER),
    'f': ('ovl_f.yaml', 'asm/ovl_f/nonmatchings', 'src/ovl_f', 'disc/RASHCDF.BIN', 'build/RASHCDF.BIN', OVL_BASE),
    'g': ('ovl_g.yaml', 'asm/ovl_g/nonmatchings', 'src/ovl_g', 'disc/RASHCDG.BIN', 'build/RASHCDG.BIN', OVL_BASE),
    'i': ('ovl_i.yaml', 'asm/ovl_i/nonmatchings', 'src/ovl_i', 'disc/RASHCDI.BIN', 'build/RASHCDI.BIN', OVL_BASE),
}

# part: (linker map file name, binary file name, offset of the image in the binary, vram of the image)
# частина: (назва map-файлу лінкера, назва двійкового файлу, зміщення образу в цьому файлі, vram образу)
MODULES = {
    'main': ('slus_010.53.map', 'SLUS_010.53', EXE_HEADER, EXE_BASE),
    'f': ('ovl_f.map', 'RASHCDF.BIN', 0, OVL_BASE),
    'g': ('ovl_g.map', 'RASHCDG.BIN', 0, OVL_BASE),
    'i': ('ovl_i.map', 'RASHCDI.BIN', 0, OVL_BASE),
}


# --- text files / текстові файли ---

def read_text(path):
    """Reads a source/text file as UTF-8 (the platform default on Windows is not UTF-8).

    Читає вихідний чи текстовий файл як UTF-8 (типове кодування Windows — не UTF-8)."""
    with open(path, encoding='utf-8') as f:
        return f.read()


def write_text(path, s):
    """Writes UTF-8 with LF line endings, whatever the platform.

    Записує в UTF-8 із закінченнями рядків LF на будь-якій платформі."""
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(s)


# --- splat layout / розкладка splat ---

def tus(part):
    """List of (TU name, asm directory, C file) in yaml order.

    Список (ім'я TU, asm-тека, C-файл) у порядку з yaml."""
    yaml, asm_root, src_dir, *_ = PARTS[part]
    names = re.findall(r'^\s*- \[0x[0-9A-Fa-f]+, c, (\w+)\]', read_text(ROOT / yaml), re.M)
    return [(n, f'{asm_root}/{n}', f'{src_dir}/{n}.c') for n in names]


def all_asm_dirs(part):
    return [ROOT / d for _, d, _ in tus(part)]


def asm_files(part, name):
    """The splat .s files called <name>.s in any TU of the part.

    Файли .s від splat з ім'ям <name>.s у будь-якому TU частини."""
    return [p for d in all_asm_dirs(part) if (p := d / f'{name}.s').exists()]


def symbol_addrs(part=None):
    """Name → address. With part, only the shared file and this overlay's file (the same names in different
    overlays have different addresses, e.g. TexBlk_Upload in F and I).

    Ім'я → адреса. З part — лише спільний файл і файл цього оверлея (однакові імена в різних
    оверлеях мають різні адреси, напр. TexBlk_Upload у F та I)."""
    res = {}
    files = sorted(ROOT.glob('symbol_addrs*.txt'))
    if part is not None:
        files = [f for f in files if f.name in ('symbol_addrs.txt', f'symbol_addrs_ovl_{part}.txt')]
        files.sort(key=lambda f: f.name != 'symbol_addrs.txt')
    for f in files:
        for m in re.finditer(r'^(\w+) = 0x([0-9A-Fa-f]{8});', read_text(f), re.M):
            res[m.group(1)] = int(m.group(2), 16)
    return res


# --- splat asm / asm від splat ---

# `nonmatching NAME, 0xSIZE` before each function or data block
# `nonmatching ІМ'Я, 0xРОЗМІР` перед кожною функцією чи блоком даних
ASM_NONMATCHING = re.compile(r'^nonmatching (\w+), (0x[0-9A-F]+)\s*$', re.M)
# `/* OFFSET VRAM ` — the comment spimdisasm puts before each instruction or data word
# `/* ЗМІЩЕННЯ VRAM ` — коментар, який spimdisasm ставить перед кожною інструкцією чи словом даних
ASM_ADDR = re.compile(r'/\* [0-9A-F]+ ([0-9A-F]{8}) ')
# a whole instruction line: (vram, encoded word, instruction text)
# увесь рядок інструкції: (vram, закодоване слово, текст інструкції)
ASM_INSN = re.compile(r'\s*/\* [0-9A-F]+ ([0-9A-F]{8}) ([0-9A-F]{8}) \*/\s+(.*)')


def asm_entries(text):
    """Yields (name, size, address) for each `nonmatching` block of a splat .s file; the address is that
    of the first instruction or word after it (None if there is none).

    Видає (ім'я, розмір, адреса) для кожного блоку `nonmatching` у .s-файлі splat; адреса — це адреса
    першої інструкції чи слова після нього (None, якщо їх немає)."""
    for m in ASM_NONMATCHING.finditer(text):
        a = ASM_ADDR.search(text, m.end())
        yield m.group(1), int(m.group(2), 16), int(a.group(1), 16) if a else None


def asm_text_section(text):
    """The .text part of a splat .s file (rodata migrated into the file comes before it).

    Частина .text у .s-файлі splat (мігрована у файл rodata стоїть перед нею)."""
    return text.split('.section .text')[-1]


# --- GNU ld map files / map-файли GNU ld ---

MAP_SYMBOL = re.compile(r'^\s+0x([0-9a-f]+)\s+([A-Za-z_.$][\w.$]*)\s*$')


def map_symbols(path, plain=False):
    """Yields (address, name) for each symbol line of a GNU ld map file, in file order. The address is cut
    to 32 bits. With plain=True, only C identifiers (no `X.NON_MATCHING` aliases or other names with
    «.» or «$»).

    Видає (адреса, ім'я) для кожного рядка символу map-файлу GNU ld у порядку файлу. Адресу обрізано
    до 32 біт. З plain=True — лише ідентифікатори C (без псевдонімів `X.NON_MATCHING` та інших імен
    з «.» чи «$»)."""
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            m = MAP_SYMBOL.match(line)
            if m and not (plain and re.search(r'[.$]', m.group(2))):
                yield int(m.group(1), 16) & 0xFFFFFFFF, m.group(2)


# --- C function definitions / визначення функцій C ---

# A definition whose signature ends with «{» on the same line; the parameters may continue after a comma on the next
# line; group 1 is the name
# Визначення, сигнатура якого закінчується на «{» у тому самому рядку; параметри можуть переходити після коми на
# наступний рядок; група 1 — ім'я
C_DEF = re.compile(r'^[\w \t*]+?\b(\w+)\([^;{}\n]*(?:,\r?\n[^;{}\n]*)*\)[ \t]*\{[ \t]*$', re.M)


def c_def_re(name):
    """Regex of the definition line of function `name` (not a prototype, not a call inside a body:
    the line starts at column 0 with something other than «#»).

    Регулярний вираз рядка визначення функції `name` (не прототип і не виклик у тілі:
    рядок починається з першої колонки й не з «#»)."""
    return re.compile(r'^(?![\s#])[^\n;]*\b' + re.escape(name) + r'\([^;{}\n]*(?:,\r?\n[^;{}\n]*)*\)[ \t]*\{[ \t]*$', re.M)


def c_func_span(text, name, comments=False):
    """(start, end) of the definition of function `name`; end is just past the closing «}» at column 0.
    With comments=True, start includes the // comment lines right above the definition. None if not found.

    (початок, кінець) визначення функції `name`; кінець — одразу після закривної «}» у першій колонці.
    З comments=True початок охоплює рядки коментарів // одразу над визначенням. None, якщо не знайдено."""
    m = c_def_re(name).search(text)
    if not m:
        return None
    start = m.start()
    if comments:
        while start > 0:
            prev = text.rfind('\n', 0, start - 1) + 1
            if not text.startswith('//', prev):
                break
            start = prev
    return start, text.index('\n}', m.end()) + 2


# --- duckstation_mcp (tools/emu, tools/difftest) ---

def require_duckstation_mcp(*submodules):
    """Imports duckstation_mcp.<submodule> for each name and returns the modules. The package is an external,
    not yet public dependency: its `src` directory is taken from DSMCP_SRC (default ~/Tools/Duckstation_MCP/src).
    If it cannot be imported, exits with a message instead of a traceback.

    Імпортує duckstation_mcp.<підмодуль> для кожного імені й повертає модулі. Пакет — зовнішня залежність,
    поки не опублікована: його тека `src` береться з DSMCP_SRC (типово ~/Tools/Duckstation_MCP/src).
    Якщо імпорт не вдався, завершується з повідомленням замість трасування стека."""
    import importlib
    import os
    import sys
    src = os.environ.get('DSMCP_SRC', os.path.expanduser('~/Tools/Duckstation_MCP/src'))
    sys.path.insert(0, src)
    try:
        return [importlib.import_module(f'duckstation_mcp.{m}') for m in submodules]
    except ImportError as e:
        sys.exit(f'error: cannot import the duckstation_mcp package ({e}).\n'
                 f'It is an external dependency that is not public yet: set DSMCP_SRC to the `src` directory of a '
                 f'Duckstation_MCP checkout, the one that contains duckstation_mcp/__init__.py '
                 f'(now: {src}).')
