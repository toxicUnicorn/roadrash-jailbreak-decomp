#!/bin/bash
# build_game.sh — builds the game's C code for the PC port into port/build-win32/libgame.a (run in WSL). The
# per-TU rules are in port/game.mk (an incremental, parallel build); this script prepares the symbols and packs
# the library.
# build_game.sh — збирає C-код гри для ПК-порту в port/build-win32/libgame.a (запускати у WSL). Правила для
# кожного TU — у port/game.mk (інкрементна паралельна збірка); цей скрипт готує символи й пакує бібліотеку.
set -e
cd "$(dirname "$0")/.."
. port/versions.env
B=$LLVM_MINGW/bin
O=port/build-win32/game
mkdir -p $O port/gen
python3 port/gen_syms.py port/gen/syms.s port/gen/syms.txt
make -s -f port/game.mk -j"$(nproc)" LLVM_MINGW="$LLVM_MINGW"
$B/i686-w64-mingw32-gcc -c port/gen/syms.s -o $O/syms.o
# Some functions have the same name in several overlays (on the PS1 they sit at the same address in different
# overlay files). In each overlay such a function is renamed to _ovl_<x><name>. At present the only one is
# TexBlk_Upload; the EXE does not call it, so no dispatcher is needed
# Деякі функції мають однакову назву в кількох оверлеях (на PS1 вони лежать за тією самою адресою в різних
# файлах оверлеїв). У кожному оверлеї таку функцію перейменовуємо на _ovl_<x><назва>. Зараз вона одна —
# TexBlk_Upload; EXE її не викликає, тож диспетчер не потрібен
for x in f g i; do $B/llvm-nm --defined-only $O/ovl_$x.o | awk '$2 == "T" {print $3}'; done | sort | uniq -d > port/gen/ovl_dups.txt
objs=()
for f in src/*.c src/ovl_*/*.c; do
  n=$(basename "$f" .c)
  case $n in
    ovl_f|ovl_g|ovl_i)
      args=()
      while read -r s; do [ -n "$s" ] && args+=(--redefine-sym "$s=_ovl_${n#ovl_}${s}"); done < port/gen/ovl_dups.txt
      if [ ${#args[@]} -gt 0 ]; then $B/llvm-objcopy "${args[@]}" $O/$n.o $O/$n.ren.o; else cp $O/$n.o $O/$n.ren.o; fi
      objs+=($O/$n.ren.o) ;;
    *) objs+=($O/$n.o) ;;
  esac
done
rm -f port/build-win32/libgame.a
$B/llvm-ar rcs port/build-win32/libgame.a "${objs[@]}" $O/syms.o
echo "libgame.a: ${#objs[@]} TU"
