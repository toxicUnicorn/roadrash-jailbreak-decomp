#!/bin/bash
# Builds the PC port for Win32 in port/build-win32 (run in WSL): libgame.a (build_game.sh), PsyCross, rrj.exe
# Збирає ПК-порт під Win32 у port/build-win32 (запускати у WSL): libgame.a (build_game.sh), PsyCross, rrj.exe
set -e
cd "$(dirname "$0")"
. ./versions.env
bash ./build_game.sh
# extra CMake options from the environment, e.g. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
# додаткові параметри CMake із середовища, напр. CMAKE_ARGS=-DRRJ_DEBUG_WRAPS=ON
cmake -S . -B build-win32 -DCMAKE_TOOLCHAIN_FILE=cmake/mingw32.cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DLLVM_MINGW="$LLVM_MINGW" -DSDL2_VER="$SDL2_VER" $CMAKE_ARGS >/dev/null
cmake --build build-win32 -j"$(nproc)" "$@"
cp "third_party/SDL2-$SDL2_VER/i686-w64-mingw32/bin/SDL2.dll" build-win32/ # rrj.exe needs it next to it / rrj.exe потребує його поруч
