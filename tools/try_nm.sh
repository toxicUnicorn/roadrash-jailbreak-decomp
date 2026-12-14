#!/bin/bash
# try_nm.sh SRC FUNC PART [VARIANT_FILE] — enables the C version of FUNC (the #ifdef NON_MATCHING before it
# becomes #if 1), optionally replaces the body from the line with "FUNC(" up to "#else" with the contents of
# VARIANT_FILE, then builds and prints the mismatches.
# Example (WSL, from the repository root): bash tools/try_nm.sh src/ovl_i/ovl_i.c func_800619A0 i variant.c
# Set N=200 to see more diff lines.
# Do not run it in parallel with another build in the same directory: the src file is modified temporarily.
# The src file is always restored. If the function is not found or the build fails, the script prints ERROR
# and compares nothing (otherwise the comparison would use the old binary and report a false 0).
# try_nm.sh SRC FUNC PART [VARIANT_FILE] — вмикає C-версію FUNC (#ifdef NON_MATCHING перед нею → #if 1),
# за потреби замінює тіло від рядка з "FUNC(" до "#else" вмістом VARIANT_FILE, збирає і друкує розбіжності.
# Приклад (WSL, з кореня репозиторію): bash tools/try_nm.sh src/ovl_i/ovl_i.c func_800619A0 i варіант.c
# Щоб побачити більше рядків diff, задайте N=200.
# Не запускати паралельно з іншою збіркою в тому самому каталозі: файл src тимчасово змінюється.
# Файл src завжди відновлюється. Якщо функцію не знайдено або збірка не вдалася, скрипт друкує ERROR і нічого
# не порівнює (інакше порівняння йшло б зі старим двійковим файлом і давало б хибний 0).
cd "$(dirname "$0")/.."
BK=$(mktemp /tmp/try_nm.XXXXXX)
SRC=$1; FUNC=$2; PART=$3; VAR=$4
cp "$SRC" "$BK"
restore() { [ -f "$BK" ] && cp "$BK" "$SRC"; rm -f "$BK"; }
# src is restored even when the script is interrupted (timeout, Ctrl+C): otherwise `#if 1` with the trial body
# would stay in src
# відновлюємо src і тоді, коли скрипт перервано (timeout, Ctrl+C): інакше в src лишився б `#if 1` з пробним
# тілом
trap restore EXIT INT TERM HUP
if ! python3 - "$SRC" "$FUNC" "$VAR" <<'EOF'
import sys, re
src, func, var = sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else ''
L = open(src, encoding='utf-8').read().split('\n')
# how the definition is recognized: a line with a type and «FUNC(» but no «;», with «{» on the same line or on
# one of the next 5 lines (a multi-line signature)
# як розпізнаємо визначення: рядок із типом і «FUNC(», але без «;», а «{» стоїть у цьому ж рядку або в одному
# з наступних 5 (багаторядкова сигнатура)
defi = None
for i, l in enumerate(L):
    if re.match(r'^[\w \t*]+\b' + func + r'\(', l) and ';' not in l:
        if any(re.search(r'\)\s*\{\s*$', L[j]) for j in range(i, min(i + 6, len(L)))):
            defi = i
            break
if defi is None:
    sys.exit(f'ERROR: definition of {func} not found in {src}')
ifds = [i for i in range(defi) if L[i].startswith('#ifdef NON_MATCHING')]
if not ifds:
    sys.exit(f'ERROR: no #ifdef NON_MATCHING above {func}')
ifd = ifds[-1]
els = next(i for i in range(defi, len(L)) if L[i].startswith('#else'))
if var:
    L[defi:els] = open(var, encoding='utf-8').read().rstrip('\n').split('\n')
L[ifd] = '#if 1'
open(src, 'w', encoding='utf-8', newline='\n').write('\n'.join(L))
EOF
then
    restore; exit 1
fi
out=$(make 2>&1)
if [ "$(grep -cE ': (OK|FAILED)$' <<< "$out")" != 4 ]; then
    echo "ERROR: build failed"; grep -E 'error|rror:|undefined' <<< "$out" | head -8
    restore; exit 1
fi
grep -E ': (OK|FAILED)$' <<< "$out"
bash tools/diff_count.sh -p "$PART" -v "$FUNC" | head -${N:-40}
restore
