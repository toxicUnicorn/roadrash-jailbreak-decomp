#!/bin/bash
# Builds the NON_MATCHING version of the game (all C drafts instead of asm) into a disc image for the emulator.
# Result: build_nm/${NM_OUT:-rrj_nm}.bin + .cue. Afterwards the regular build is restored (4×OK).
# Run from WSL in the repository root: bash tools/nm_image.sh
# Збирає NON_MATCHING-версію гри (усі чернетки C замість asm) в образ диска для емулятора.
# Результат: build_nm/${NM_OUT:-rrj_nm}.bin + .cue. Після роботи звичайна збірка відновлюється (4×OK).
# Запуск з WSL у корені репозиторію: bash tools/nm_image.sh
cd "$(dirname "$0")/.."
ORIG_BIN="Road Rash - Jailbreak (USA)/Road Rash - Jailbreak (USA).bin"
BINS="SLUS_010.53 RASHCDF.BIN RASHCDG.BIN RASHCDI.BIN"
F=$(make -s --no-print-directory print-CPP_FLAGS)
mkdir -p build_nm/orig

restore() {
    [ -d build_nm/sel ] && python3 tools/nm_select.py restore build_nm/sel
    cp build_nm/orig/*undefined_*_auto.txt build_nm/orig/slus_010.53.ld build/ 2>/dev/null
    rm -f build/*.elf
    touch src/*.c src/ovl_*/*.c
    echo "regular build: $(make 2>&1 | grep -cE ': OK$')/4 OK"
}

echo "== 0. regular build (original map files)"
ok=$(make 2>&1 | grep -cE ': OK$')
[ "$ok" = 4 ] || { echo "ERROR: regular build is not 4×OK ($ok)"; exit 1; }
cp build/*.map build/*undefined_*_auto.txt build/slus_010.53.ld build_nm/orig/
trap restore EXIT INT TERM HUP

# The EXE data stays at the original address: it holds variables accessed at a fixed address,
# and D_8005B5E8 — the overlay load address (gOverlayArea). Only the code shifts. If the code
# of the NM version is longer than the original, ld stops with «cannot move location counter backwards».
# Дані EXE лишаються на оригінальній адресі: у них змінні, до яких звертаються за сталою адресою,
# і D_8005B5E8 — адреса завантаження оверлеїв (gOverlayArea). Зсувається лише код. Якщо код
# NM-версії довший за оригінал, ld зупиниться з «cannot move location counter backwards».
DATA0=$(grep -E '^\s+0x[0-9a-f]+\s+main_DATA_START = \.' build_nm/orig/slus_010.53.map | awk '{print $1}')
# inside a section ld counts «.» from its start, so we subtract the .main base
# усередині секції ld рахує «.» від її початку, тож віднімаємо базу .main
MAIN0=$(grep -oE '^\s*\.main 0x[0-9A-Fa-f]+' build/slus_010.53.ld | awk '{print $2}')
sed -i "s/^\(\s*\)main_DATA_START = \.;/\1. = $DATA0 - $MAIN0;\n\1main_DATA_START = .;/" build/slus_010.53.ld
grep -q "^\s*\. = $DATA0 - 0x" build/slus_010.53.ld || { echo "ERROR: could not pin the EXE data"; exit 1; }
F="$F -DNON_MATCHING -DNM_KEEP_HANDASM"

# For bisection: NM_ASM_FILES="src/ovl_g/ovl_g.c" or NM_ASM_FUNCS="Road_DrawFaces …" keep the original asm for
# the listed files or functions instead of their C drafts
# Для бісекції: NM_ASM_FILES="src/ovl_g/ovl_g.c" або NM_ASM_FUNCS="Road_DrawFaces …" лишають для вказаних файлів
# чи функцій оригінальний asm замість чернеток на C
if [ -n "$NM_ASM_FILES$NM_ASM_FUNCS" ]; then
    python3 tools/nm_select.py apply build_nm/sel ${NM_ASM_FILES:+--files $NM_ASM_FILES} ${NM_ASM_FUNCS:+--funcs $NM_ASM_FUNCS} || exit 1
fi

echo "== 1. NON_MATCHING, pass 1"
touch src/*.c src/ovl_*/*.c
rm -f build/*.elf; for b in $BINS; do rm -f build/$b; done
make -k CPP_FLAGS="$F" > build_nm/pass1.log 2>&1
for b in $BINS; do [ -f build/$b ] || { echo "ERROR: no build/$b, see build_nm/pass1.log"; exit 1; }; done
cp build/*.map build_nm/
te=$(grep -E '^\s+0x[0-9a-f]+\s+main_TEXT_END = \.' build_nm/slus_010.53.map | awk '{print $1}')
[ $((te)) -le $((DATA0)) ] || { echo "ERROR: EXE code ends at $te, past the data start $DATA0 — keep asm for one more draft (NM_KEEP_HANDASM)"; exit 1; }
echo "EXE code up to $te, data from $DATA0"

echo "== 2. carrying over cross-module addresses"
python3 tools/nm_relink.py undef build_nm/orig build_nm || exit 1
rm -f build/*.elf; for b in $BINS; do rm -f build/$b; done
make -k CPP_FLAGS="$F" > build_nm/pass2.log 2>&1
for b in $BINS; do [ -f build/$b ] || { echo "ERROR: no build/$b, see build_nm/pass2.log"; exit 1; }; done
layout() { grep -E '^\s+0x[0-9a-f]+\s+[A-Za-z_]\w*\s*$|^ \.(text|data|rodata|bss)\s' "$1"; }
for m in build_nm/*.map; do
    cmp -s <(layout "$m") <(layout build/$(basename "$m")) \
        || echo "WARNING: the layout of $(basename "$m") changed between passes"
done
python3 tools/nm_relink.py ptrs build_nm/orig build_nm || exit 1
for b in $BINS; do cp build/$b build_nm/; done
mkdir -p build_nm/${NM_OUT:-rrj_nm}.maps && cp build/*.map build_nm/${NM_OUT:-rrj_nm}.maps/

echo "== 3. disc image"
args=""
for b in $BINS; do args="$args $b=build_nm/$b"; done
python3 tools/patch_iso.py "$ORIG_BIN" build_nm/${NM_OUT:-rrj_nm}.bin $args || { echo "ERROR: image not built"; rm -f build_nm/${NM_OUT:-rrj_nm}.bin; exit 1; }
d=$(grep -E '^\s+0x[0-9a-f]+\s+main_DATA_START = \.' build_nm/slus_010.53.map | awk '{print $1}')
[ "$d" = "$DATA0" ] || { echo "ERROR: EXE data at $d, not at $DATA0"; exit 1; }

echo "== 4. jal check (the numbers must match the original build)"
python3 tools/nm_jalcheck.py build_nm | grep -v '^   '
