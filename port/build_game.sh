#!/bin/bash
# build_game.sh — builds the game's C code for the port into <build dir>/libgame.a (run in WSL). The per-TU rules
# are in port/game.mk (an incremental, parallel build); this script prepares the symbols and packs the library.
# RRJ_ARCH picks the target: i686 (default, port/build-win32), x86_64 (port/build-win64), aarch64 (Switch,
# port/build-switch).
# build_game.sh — збирає C-код гри для порту в <тека збірки>/libgame.a (запускати у WSL). Правила для кожного TU —
# у port/game.mk (інкрементна паралельна збірка); цей скрипт готує символи й пакує бібліотеку. RRJ_ARCH обирає
# ціль: i686 (типово, port/build-win32), x86_64 (port/build-win64), aarch64 (Switch, port/build-switch).
set -e
cd "$(dirname "$0")/.."
. port/versions.env
ARCH=${RRJ_ARCH:-i686}
case $ARCH in
  i686) B=port/build-win32; PRE=_; AS="$LLVM_MINGW/bin/i686-w64-mingw32-gcc" ;;
  x86_64) B=port/build-win64; PRE=; AS="$LLVM_MINGW/bin/x86_64-w64-mingw32-gcc" ;;
  aarch64) B=port/build-switch; PRE=; AS="$LLVM_MINGW/bin/clang --target=aarch64-none-elf" ;;
  *) echo "unknown RRJ_ARCH=$ARCH"; exit 1 ;;
esac
[ -n "$RRJ_BOT" ] && B=$B-bot
T=$LLVM_MINGW/bin
O=$B/game
mkdir -p $O port/gen
python3 port/gen_syms.py port/gen/syms_$ARCH.s port/gen/syms.txt "$PRE"
make -s -f port/game.mk -j"$(nproc)" LLVM_MINGW="$LLVM_MINGW" DEVKITPRO="$DEVKITPRO" ARCH=$ARCH B=$B RRJ_BOT=$RRJ_BOT
$AS -c port/gen/syms_$ARCH.s -o $O/syms.o
# Some functions have the same name in several overlays (on the PS1 they sit at the same address in different
# overlay files). In each overlay such a function is renamed to <prefix>_ovl_<x><name>. At present the only one is
# TexBlk_Upload; the EXE does not call it, so no dispatcher is needed
# Деякі функції мають однакову назву в кількох оверлеях (на PS1 вони лежать за тією самою адресою в різних
# файлах оверлеїв). У кожному оверлеї таку функцію перейменовуємо на <префікс>_ovl_<x><назва>. Зараз вона одна —
# TexBlk_Upload; EXE її не викликає, тож диспетчер не потрібен
for x in f g i; do $T/llvm-nm --defined-only $O/ovl_$x.o | awk '$2 == "T" || $2 == "t" {print $3}'; done | sort | uniq -d > $B/ovl_dups.txt
objs=()
for f in src/*.c src/ovl_*/*.c; do
  n=$(basename "$f" .c)
  case $n in
    ovl_f|ovl_g|ovl_i)
      args=()
      while read -r s; do [ -n "$s" ] && args+=(--redefine-sym "$s=${PRE}_ovl_${n#ovl_}${s#$PRE}"); done < $B/ovl_dups.txt
      if [ ${#args[@]} -gt 0 ]; then $T/llvm-objcopy "${args[@]}" $O/$n.o $O/$n.ren.o; else cp $O/$n.o $O/$n.ren.o; fi
      objs+=($O/$n.ren.o) ;;
    *) objs+=($O/$n.o) ;;
  esac
done
rm -f $B/libgame.a
$T/llvm-ar rcs $B/libgame.a "${objs[@]}" $O/syms.o
echo "libgame.a ($ARCH): ${#objs[@]} TU"
