#!/bin/bash
# Builds the port (run in WSL): libgame.a (build_game.sh), PsyCross, the executable. RRJ_ARCH picks the target:
# i686 (port/build-win32/rrj.exe + SDL2.dll), x86_64 (port/build-win64), aarch64 (the Switch:
# port/build-switch/rrj.nro). Without RRJ_ARCH every release target is built: the Windows exe and the Switch NRO.
# Збирає порт (запускати у WSL): libgame.a (build_game.sh), PsyCross, виконуваний файл. RRJ_ARCH обирає ціль:
# i686 (port/build-win32/rrj.exe + SDL2.dll), x86_64 (port/build-win64), aarch64 (Switch:
# port/build-switch/rrj.nro). Без RRJ_ARCH збираємо всі цілі релізу: exe для Windows і NRO для Switch.
# RRJ_BOT=1 makes a test build with the bot (RRJ_AUTOPILOT, RRJ_REMOTE, RRJ_BENCH) in a folder of its own, port/build-*-bot
# RRJ_BOT=1 робить тестову збірку з ботом (RRJ_AUTOPILOT, RRJ_REMOTE, RRJ_BENCH) у власній теці port/build-*-bot
set -e
cd "$(dirname "$0")"
. ./versions.env
if [ -z "$RRJ_ARCH" ]; then
  RRJ_ARCH=i686 bash ./build.sh "$@"
  RRJ_ARCH=aarch64 bash ./build.sh "$@"
  exit
fi
export RRJ_ARCH
case $RRJ_ARCH in
  i686) B=build-win32 ;;
  x86_64) B=build-win64 ;;
  aarch64) B=build-switch ;;
  *) echo "unknown RRJ_ARCH=$RRJ_ARCH"; exit 1 ;;
esac
if [ -n "$RRJ_BOT" ]; then
  B=$B-bot
  CMAKE_ARGS="$CMAKE_ARGS -DRRJ_BOT=1"
fi
bash ./build_game.sh
if [ $RRJ_ARCH = aarch64 ]; then
  export DEVKITPRO
  cmake -S switch -B $B -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        $CMAKE_ARGS >/dev/null
  cmake --build $B -j"$(nproc)" "$@"
  exit
fi
# extra CMake options from the environment, e.g. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
# додаткові параметри CMake із середовища, напр. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
cmake -S . -B $B -DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DRRJ_ARCH=$RRJ_ARCH \
      -DLLVM_MINGW="$LLVM_MINGW" -DSDL2_VER="$SDL2_VER" $CMAKE_ARGS >/dev/null
cmake --build $B -j"$(nproc)" "$@"
cp "third_party/SDL2-$SDL2_VER/$RRJ_ARCH-w64-mingw32/bin/SDL2.dll" $B/ # the exe needs it next to it / exe потребує його поруч
