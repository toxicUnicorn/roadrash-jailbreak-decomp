# PC port of Road Rash: Jailbreak on PsyCross. Build: port/build.sh
# ПК-порт Road Rash: Jailbreak на PsyCross. Збірка: port/build.sh
cmake_minimum_required(VERSION 3.16)
project(rrj_pc C CXX RC)

set(TP ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(SDL2_VER "2.32.10" CACHE STRING "SDL2 version in third_party (port/versions.env)")
if(NOT RRJ_ARCH)
  set(RRJ_ARCH i686)
endif()
set(SDL2_DIR ${TP}/SDL2-${SDL2_VER}/${RRJ_ARCH}-w64-mingw32/lib/cmake/SDL2)
find_package(SDL2 REQUIRED CONFIG)
option(RRJ_DEBUG_WRAPS "Link the GPU/MDEC logging wrappers (RRJ_GPULOG, RRJ_MDECLOG)" OFF)

# PsyCross (a PsyQ replacement: GPU via OpenGL, GTE, pads via SDL2). Its SPU (OpenAL), libcd, libapi and CD streaming
# are replaced by the port's own code, so those files are not built
# PsyCross (заміна PsyQ: GPU через OpenGL, GTE, пади через SDL2). Його SPU (OpenAL), libcd, libapi і потокове
# читання CD замінено власним кодом порту, тож цих файлів не збираємо
file(GLOB_RECURSE PSYCROSS_SRCS ${TP}/PsyCross/src/*.c ${TP}/PsyCross/src/*.C ${TP}/PsyCross/src/*.cpp)
# PsyQ modules have the .C extension: under Linux CMake treats it as C++, so we set the language explicitly
# Модулі PsyQ мають розширення .C: під Linux CMake вважає його C++, тож мову задаємо явно
file(GLOB_RECURSE PSYCROSS_UPPER_C ${TP}/PsyCross/src/*.C)
set_source_files_properties(${PSYCROSS_UPPER_C} PROPERTIES LANGUAGE C COMPILE_OPTIONS "-xc")
# libcd is our own (port/src/cd_pc.c): PsyCross lacks CdSyncCallback, CdlReadN and CdSync(0), which the game's
# CD driver relies on
# libcd у нас власна (port/src/cd_pc.c): у PsyCross немає CdSyncCallback, CdlReadN і CdSync(0), на які
# спирається драйвер CD гри
list(FILTER PSYCROSS_SRCS EXCLUDE REGEX "/LIBCD\\.C$|/LIBAPI\\.C$|/LIBSPU\\.C$|/PsyX_CDStream\\.cpp$|/src/audio/")
add_library(psycross STATIC ${PSYCROSS_SRCS})
target_include_directories(psycross PUBLIC ${TP}/PsyCross/include ${TP}/PsyCross/include/psx)
target_link_libraries(psycross PUBLIC SDL2::SDL2 opengl32 winmm)
# PsyCross was written for MSVC: clang from llvm-mingw is stricter about narrowing and does not pull in
# windows.h/math.h by itself
# PsyCross писали під MSVC: clang з llvm-mingw суворіше ставиться до звужувальних перетворень і сам не підключає
# windows.h/math.h
target_compile_options(psycross PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wno-c++11-narrowing> -include math.h -w)
set_source_files_properties(${TP}/PsyCross/src/PsyX_main.cpp PROPERTIES COMPILE_OPTIONS "-include;windows.h")
# Primitives use 24-bit pointers, as on the PS1: the game builds the OT and the packets itself, in the RAM mapped
# at 0x80000000
# Примітиви мають 24-бітні покажчики, як на PS1: гра сама будує OT і пакети в RAM, відображеній на 0x80000000
target_compile_definitions(psycross PUBLIC USE_EXTENDED_PRIM_POINTERS=0 $<$<COMPILE_LANGUAGE:C>:static_assert=_Static_assert>)

# The game: libgame.a is built by port/build_game.sh (clang -S → asmfilter → object; the game's data are
# referenced at their absolute PS1 addresses)
# Гра: libgame.a збирає port/build_game.sh (clang -S → asmfilter → об'єкт; до даних гри код звертається за
# їхніми абсолютними адресами PS1)
add_executable(rrj rrj.rc src/main_pc.c src/boot.c src/psyq_extra.c src/cd_pc.c src/api_pc.c src/timer_pc.c src/gpu_pc.c src/spu_mix.c
  src/card_pc.c src/debug_pc.c src/plat_win32.c src/video_pc.c src/input_pc.c)
target_include_directories(rrj PRIVATE include)
target_compile_options(rrj PRIVATE -fno-omit-frame-pointer -g -Wall -Wextra -Wno-unused-parameter -fms-extensions) # -fms-extensions: __ptr32 for P32 / __ptr32 для P32
target_link_libraries(rrj PRIVATE ${CMAKE_BINARY_DIR}/libgame.a psycross winmm comdlg32 shell32)
# --wrap: VSync (delivers VSync "interrupts" to the game) and PutDispEnv (end of frame) are always wrapped; the
# logging wrappers are added only with -DRRJ_DEBUG_WRAPS=ON
# --wrap: VSync (доставляє грі «переривання» VSync) і PutDispEnv (кінець кадру) обгортаємо завжди; обгортки, що
# пишуть у журнал, додаємо лише з -DRRJ_DEBUG_WRAPS=ON
if(RRJ_ARCH STREQUAL "x86_64")
  # The game keeps 32-bit pointers (P32) to its own code and data, so the exe must lie below 4 GB: a fixed low image
  # base, no relocation, no high-entropy ASLR for the heaps and stacks either
  # Гра зберігає 32-бітні покажчики (P32) на власний код і дані, тож exe має лежати нижче 4 ГБ: стала низька база
  # образу, без переміщення і без ASLR з високою ентропією для куп і стеків
  target_link_options(rrj PRIVATE -Wl,--image-base=0x10000000 -Wl,--disable-high-entropy-va)
else()
  target_link_options(rrj PRIVATE -Wl,--large-address-aware)
endif()
target_link_options(rrj PRIVATE -Wl,--subsystem,windows -Wl,--error-limit=0 -Wl,--disable-dynamicbase -Wl,--wrap=VSync -Wl,--wrap=PutDispEnv)
if(RRJ_BOT)
  target_compile_definitions(rrj PRIVATE RRJ_BOT)
endif()
if(RRJ_DEBUG_WRAPS)
  target_compile_definitions(rrj PRIVATE RRJ_DEBUG_WRAPS)
  target_link_options(rrj PRIVATE -Wl,--wrap=LoadImage -Wl,--wrap=DrawOTag -Wl,--wrap=ClearImage -Wl,--wrap=PutDrawEnv -Wl,--wrap=DecDCTin -Wl,--wrap=DecDCTout -Wl,--wrap=DecDCToutCallback)
endif()
