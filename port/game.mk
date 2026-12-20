# The game's C code for the port → $(B)/libgame.a (called by port/build_game.sh, run from the repo root). Each TU:
# clang → LLVM IR before optimization → irfilter.py (data with a PS1 address become external globals, resolved to
# the absolute symbols of gen/syms_<arch>.s) → clang $(GAME_OPT) → object. Header dependencies come from -MMD; when the
# flags change, everything is rebuilt. ARCH: i686 or x86_64 (Windows, llvm-mingw), aarch64 (Switch: clang from
# llvm-mingw with --target=aarch64-none-elf, objects linked by devkitA64).
# C-код гри для порту → $(B)/libgame.a (викликає port/build_game.sh, запуск з кореня репозиторію). Кожен TU:
# clang → LLVM IR до оптимізації → irfilter.py (дані з адресою PS1 стають зовнішніми глобальними змінними, які
# лінкер зв'язує з абсолютними символами gen/syms_<arch>.s) → clang $(GAME_OPT) → об'єкт. Залежності від заголовків дає
# -MMD; після зміни прапорців перезбираємо все. ARCH: i686 або x86_64 (Windows, llvm-mingw), aarch64 (Switch: clang
# з llvm-mingw з --target=aarch64-none-elf, об'єкти лінкує devkitA64).

ARCH    ?= i686
B       ?= port/build-win32
O       := $(B)/game
ifeq ($(ARCH),aarch64)
CC      := $(LLVM_MINGW)/bin/clang --target=aarch64-none-elf -mcpu=cortex-a57 -fPIC -ffunction-sections \
           -isystem $(DEVKITPRO)/devkitA64/aarch64-none-elf/include -isystem $(DEVKITPRO)/libnx/include \
           -D__SWITCH__ -fsigned-char
else
CC      := $(LLVM_MINGW)/bin/$(ARCH)-w64-mingw32-gcc
endif
# -fno-delete-null-pointer-checks: on the PS1 reading through NULL (+ offset) is a valid kernel-RAM access, and the
# game checks a pointer for NULL after using it; without the flag clang removes such checks (43 functions) /
# на PS1 читання через NULL (+ зміщення) — звичайний доступ до RAM ядра, і гра перевіряє покажчик на NULL уже після
# використання; без прапорця clang такі перевірки прибирає (43 функції)
# -fsigned-char (Switch): plain char is signed on the PS1 (MIPS) and on x86, but unsigned on AArch64; the game's code
# relies on the signed one / -fsigned-char (Switch): звичайний char знаковий на PS1 (MIPS) і x86, але беззнаковий на
# AArch64; код гри розраховує на знаковий
# -fms-extensions: __ptr32 for P32 in 64-bit builds / __ptr32 для P32 у 64-бітних збірках
# -O1, not -O2: several symbols of gen/syms_addr.txt are different names for overlapping memory (gTrafficPool[4..] is
# gTraffic), and LLVM takes distinct globals for distinct objects; with -O2's GVN and inlining a value written
# through one name could be forwarded stale past a write through the other
# -O1, не -O2: кілька символів gen/syms_addr.txt — різні назви однієї пам'яті (gTrafficPool[4..] — це gTraffic), а
# LLVM вважає різні глобальні змінні різними об'єктами; з GVN і вбудовуванням -O2 значення, записане через одну назву,
# могло б передатися застарілим повз запис через іншу
GAME_OPT := -O1
CFLAGS  := -w -std=gnu89 $(GAME_OPT) -g -fno-omit-frame-pointer -fcommon -fno-strict-aliasing -fno-builtin -fwrapv \
           -fno-delete-null-pointer-checks -fms-extensions \
           -Wno-error=incompatible-pointer-types -Wno-error=int-conversion \
           -DNON_MATCHING -DPC_PORT -DM2CTX '-DINCLUDE_ASM(F,N)=' '-DINCLUDE_RODATA(F,N)=' \
           -Iport/include -Iinclude -Isrc -Isrc/ovl_f -Isrc/ovl_g -Isrc/ovl_i

ifneq ($(RRJ_BOT),)
CFLAGS  += -DRRJ_BOT
endif

SRCS    := $(wildcard src/*.c src/ovl_*/*.c)
OBJS    := $(addprefix $(O)/,$(notdir $(SRCS:.c=.o)))
vpath %.c src src/ovl_f src/ovl_g src/ovl_i
SYMS    := port/gen/syms_addr.txt

# the game's main() is called by port/src/main_pc.c / main() гри викликає port/src/main_pc.c
EXTRA_MAIN := -Dmain=Game_Main

# the flags are stored in flags.txt, which is rewritten only when they change; every object depends on that file
# прапорці зберігаємо у flags.txt, який переписуємо лише тоді, коли вони змінюються; від цього файлу залежить
# кожен об'єкт
FLAGS_TXT := $(CC) $(CFLAGS) $(EXTRA_MAIN)
ifneq ($(FLAGS_TXT),$(file <$(O)/flags.txt))
$(shell mkdir -p $(O))
$(file >$(O)/flags.txt,$(FLAGS_TXT))
endif

all: $(OBJS)

$(O)/main.o: EXTRA := $(EXTRA_MAIN)

$(O)/%.o: %.c $(O)/flags.txt $(SYMS) port/irfilter.py
	$(CC) $(CFLAGS) $(EXTRA) -MMD -MP -MF $(O)/$*.d -MT $@ -S -emit-llvm -Xclang -disable-llvm-passes $< -o $(O)/$*.raw.ll
	python3 port/irfilter.py $(SYMS) $(O)/$*.raw.ll $(O)/$*.ll
	$(CC) $(GAME_OPT) -g -w -c $(O)/$*.ll -o $@

-include $(OBJS:.o=.d)

.PHONY: all
