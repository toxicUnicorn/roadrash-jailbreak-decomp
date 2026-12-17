# Switch port of Road Rash: Jailbreak on PsyCross (devkitA64 + libnx, SDL2 and OpenGL through mesa).
# Build: RRJ_ARCH=aarch64 bash port/build.sh (or bash port/build.sh, which builds every target).
# Two NROs: rrj_game.nro — the game (PsyCross, the port, libgame.a), and rrj.nro — the loader that carries it and maps
# it below 4 GB (loader.c). Only rrj.nro is shipped.
# Порт Road Rash: Jailbreak на Switch на PsyCross (devkitA64 + libnx, SDL2 та OpenGL через mesa).
# Збірка: RRJ_ARCH=aarch64 bash port/build.sh (або bash port/build.sh, що збирає всі цілі).
# Два NRO: rrj_game.nro — гра (PsyCross, порт, libgame.a), і rrj.nro — завантажувач, що несе її в собі й розміщує
# нижче 4 ГБ (loader.c). Постачаємо лише rrj.nro.
cmake_minimum_required(VERSION 3.16)
project(rrj_switch C CXX ASM)

set(PORT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(TP ${PORT}/third_party)
include(${PORT}/cmake/version.cmake)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

# PsyCross, the same files as on Windows / PsyCross, ті самі файли, що й на Windows
file(GLOB_RECURSE PSYCROSS_SRCS ${TP}/PsyCross/src/*.c ${TP}/PsyCross/src/*.C ${TP}/PsyCross/src/*.cpp)
file(GLOB_RECURSE PSYCROSS_UPPER_C ${TP}/PsyCross/src/*.C)
set_source_files_properties(${PSYCROSS_UPPER_C} PROPERTIES LANGUAGE C COMPILE_OPTIONS "-xc")
list(FILTER PSYCROSS_SRCS EXCLUDE REGEX "/LIBCD\\.C$|/LIBAPI\\.C$|/LIBSPU\\.C$|/PsyX_CDStream\\.cpp$|/src/audio/")
add_library(psycross STATIC ${PSYCROSS_SRCS})
target_include_directories(psycross PUBLIC ${TP}/PsyCross/include ${TP}/PsyCross/include/psx)
target_link_libraries(psycross PUBLIC PkgConfig::SDL2)
target_compile_options(psycross PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wno-narrowing> -include math.h -w)
target_compile_definitions(psycross PUBLIC USE_EXTENDED_PRIM_POINTERS=0 $<$<COMPILE_LANGUAGE:C>:static_assert=_Static_assert>)
target_compile_definitions(psycross PRIVATE _GNU_SOURCE) # strcasecmp and other POSIX names in newlib / strcasecmp та інші назви POSIX у newlib

# The game's NRO / NRO гри
add_executable(rrj_game ${PORT}/src/main_switch.c ${PORT}/src/exc_switch.c ${PORT}/src/switch_asm.S ${PORT}/src/boot.c
  ${PORT}/src/psyq_extra.c ${PORT}/src/cd_pc.c ${PORT}/src/api_pc.c ${PORT}/src/timer_pc.c ${PORT}/src/gpu_pc.c
  ${PORT}/src/spu_mix.c ${PORT}/src/card_pc.c ${PORT}/src/debug_pc.c ${PORT}/src/plat_switch.c ${PORT}/src/video_pc.c
  ${PORT}/src/input_pc.c)
target_include_directories(rrj_game PRIVATE ${PORT}/include)
target_compile_definitions(rrj_game PRIVATE _GNU_SOURCE)
target_compile_options(rrj_game PRIVATE $<$<COMPILE_LANGUAGE:C>:-fno-omit-frame-pointer -Wall -Wno-unused-parameter>)
# the exception handler must not touch the faulting code's SIMD registers, nor call memcpy for its byte loops
# обробник винятків не має чіпати SIMD-регістри коду зі збоєм і кликати memcpy для своїх побайтових циклів
set_source_files_properties(${PORT}/src/exc_switch.c PROPERTIES COMPILE_OPTIONS
  "-mgeneral-regs-only;-fno-tree-loop-distribute-patterns;-fno-builtin")
target_link_libraries(rrj_game PRIVATE ${CMAKE_BINARY_DIR}/libgame.a psycross PkgConfig::SDL2)
target_link_options(rrj_game PRIVATE -Wl,--wrap=VSync -Wl,--wrap=PutDispEnv)
nx_create_nro(rrj_game NOICON NONACP)

# The loader with the game inside / Завантажувач з грою всередині
add_executable(rrj_loader loader.c loader_s.S)
target_compile_definitions(rrj_loader PRIVATE GAME_NRO="${CMAKE_CURRENT_BINARY_DIR}/rrj_game.nro")
set_source_files_properties(loader_s.S PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/rrj_game.nro)
add_dependencies(rrj_loader rrj_game_nro)
target_link_libraries(rrj_loader PRIVATE nx)
target_link_options(rrj_loader PRIVATE -Wl,--wrap=__libnx_init)
nx_generate_nacp(rrj.nacp NAME "Road Rash: Jailbreak" AUTHOR "RRJ decomp port" VERSION "${RRJ_VERSION}")
nx_create_nro(rrj_loader OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/rrj.nro NACP rrj.nacp ICON ${PORT}/switch/icon.jpg)
