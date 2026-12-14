# Cross-compilation for Win32 from WSL: llvm-mingw (i686-w64-mingw32), without sudo.
# Toolchain path: the LLVM_MINGW variable or ~/rrdec-tools/llvm-mingw-*.
# Крос-компіляція під Win32 з WSL: llvm-mingw (i686-w64-mingw32), без sudo.
# Шлях до тулчейну: змінна LLVM_MINGW або ~/rrdec-tools/llvm-mingw-*.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
if(NOT LLVM_MINGW)
  file(GLOB _lm "$ENV{HOME}/rrdec-tools/llvm-mingw-*")
  list(GET _lm 0 LLVM_MINGW)
endif()
set(CMAKE_C_COMPILER   ${LLVM_MINGW}/bin/i686-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER ${LLVM_MINGW}/bin/i686-w64-mingw32-g++)
set(CMAKE_RC_COMPILER  ${LLVM_MINGW}/bin/i686-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH ${LLVM_MINGW}/i686-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
