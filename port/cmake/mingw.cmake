# Cross-compilation for Windows from WSL: llvm-mingw, without sudo. RRJ_ARCH: i686 (default) or x86_64.
# Toolchain path: the LLVM_MINGW variable or ~/rrdec-tools/llvm-mingw-*.
# Крос-компіляція під Windows з WSL: llvm-mingw, без sudo. RRJ_ARCH: i686 (типово) або x86_64.
# Шлях до тулчейну: змінна LLVM_MINGW або ~/rrdec-tools/llvm-mingw-*.
set(CMAKE_SYSTEM_NAME Windows)
if(NOT RRJ_ARCH)
  set(RRJ_ARCH i686)
endif()
set(CMAKE_SYSTEM_PROCESSOR ${RRJ_ARCH})
if(NOT LLVM_MINGW)
  file(GLOB _lm "$ENV{HOME}/rrdec-tools/llvm-mingw-*")
  list(GET _lm 0 LLVM_MINGW)
endif()
set(_t ${LLVM_MINGW}/bin/${RRJ_ARCH}-w64-mingw32)
set(CMAKE_C_COMPILER   ${_t}-gcc)
set(CMAKE_CXX_COMPILER ${_t}-g++)
set(CMAKE_RC_COMPILER  ${_t}-windres)
set(CMAKE_FIND_ROOT_PATH ${LLVM_MINGW}/${RRJ_ARCH}-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
