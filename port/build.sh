#!/bin/bash
# Builds the port (run in WSL): libgame.a (build_game.sh), PsyCross, the executable. RRJ_ARCH picks the target:
# i686 (default: port/build-win32/rrj.exe + SDL2.dll), x86_64 (port/build-win64).
# Збирає порт (запускати у WSL): libgame.a (build_game.sh), PsyCross, виконуваний файл. RRJ_ARCH обирає ціль:
# i686 (типово: port/build-win32/rrj.exe + SDL2.dll), x86_64 (port/build-win64).
set -e
cd "$(dirname "$0")"
. ./versions.env
export RRJ_ARCH=${RRJ_ARCH:-i686}
case $RRJ_ARCH in
  i686) B=build-win32 ;;
  x86_64) B=build-win64 ;;
  *) echo "unknown RRJ_ARCH=$RRJ_ARCH"; exit 1 ;;
esac
bash ./build_game.sh
# extra CMake options from the environment, e.g. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
# додаткові параметри CMake із середовища, напр. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
cmake -S . -B $B -DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DRRJ_ARCH=$RRJ_ARCH \
      -DLLVM_MINGW="$LLVM_MINGW" -DSDL2_VER="$SDL2_VER" $CMAKE_ARGS >/dev/null
cmake --build $B -j"$(nproc)" "$@"
cp "third_party/SDL2-$SDL2_VER/$RRJ_ARCH-w64-mingw32/bin/SDL2.dll" $B/ # the exe needs it next to it / exe потребує його поруч
