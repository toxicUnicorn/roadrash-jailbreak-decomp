#!/usr/bin/env bash
# Tries GCC flags and counts the mismatching instructions of function $1. The compiler is $2 (default
# 2.8.1-psx, any version from ~/rrdec-tools/gcc/; see tools/setup_wsl.sh for how to get the others).
# The trials are built in a temporary copy of build/ (the sources are symlinked), so the real build/ is
# left untouched. The TU of the function is found in src/; overlay files get -G0, as in the Makefile.
# Run in WSL: bash tools/try_flags.sh <function> [compiler]
# Перебирає прапорці GCC і рахує розбіжні інструкції функції $1. Компілятор — $2 (типово 2.8.1-psx,
# будь-яка версія з ~/rrdec-tools/gcc/; як дістати інші — див. tools/setup_wsl.sh).
# Пробні варіанти збираємо в тимчасовій копії build/ (вихідні файли підключено символьними посиланнями), тож
# справжній build/ лишається незмінним. TU функції шукаємо в src/; файли оверлеїв отримують -G0, як у Makefile.
# Запуск у WSL: bash tools/try_flags.sh <функція> [компілятор]
ROOT=$(cd "$(dirname "$0")/.." && pwd)
func=${1:-main}
v=${2:-2.8.1-psx}
mkvar() { make -s --no-print-directory -C "$ROOT" "print-$1"; }

src=$(grep -lE "^[^ #;][^;]*\\b$func\\([^;]*\\)[[:space:]]*\\{[[:space:]]*\$|INCLUDE_ASM\\(\"[^\"]*\", $func\\);" \
    "$ROOT"/src/*.c "$ROOT"/src/ovl_*/*.c 2>/dev/null | head -1)
[ -n "$src" ] || { echo "ERROR: $func is not in src/"; exit 1; }
src=${src#"$ROOT"/}
part=main
case $src in src/ovl_?/*) part=${src:8:1};; esac
base=$(mkvar CC_FLAGS)
# the same rule as OVL_OBJS in the Makefile
# те саме правило, що й OVL_OBJS у Makefile
case $src in src/ovl_*/ovl_*.c) base=${base//-G8/-G0};; esac

tmp=$(mktemp -d /tmp/try_flags.XXXXXX)
trap 'rm -rf "$tmp"' EXIT INT TERM HUP
shopt -s nullglob
for e in "$ROOT"/* "$ROOT"/.[!.]*; do
    case $(basename "$e") in build|tools) ;; *) ln -s "$e" "$tmp/" ;; esac
done
# tools/ is copied, not symlinked: diff_func.py works out the repository root from its own path (with symlinks
# resolved)
# tools/ копіюємо, а не підключаємо посиланням: diff_func.py визначає корінь репозиторію за власним шляхом
# (після розкриття символьних посилань)
cp -a "$ROOT/build" "$ROOT/tools" "$tmp/"
# first bring the copy up to date with the regular flags, so that only the trial object changes
# спершу оновлюємо копію зі звичайними прапорцями, щоб змінювався лише пробний об'єкт
make -C "$tmp" -j16 >/dev/null 2>&1

while IFS= read -r extra; do
    rm -f "$tmp/build/$src.o"
    make -C "$tmp" CC1="$HOME/rrdec-tools/gcc/$v/cc1" CC_FLAGS="$base $extra" -j16 >/dev/null 2>&1
    printf '%-50s %s\n' "$extra" "$(python3 -I "$tmp/tools/diff_func.py" "$func" "$part" 2>/dev/null | tail -1)"
done <<'FLAGS'

-fno-schedule-insns
-fno-schedule-insns2
-fno-schedule-insns -fno-schedule-insns2
FLAGS
