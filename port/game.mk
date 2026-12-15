# The game's C code for the PC port → port/build-win32/libgame.a (called by port/build_game.sh, run from the repo
# root). Each TU: clang -S → asmfilter.py (data with a PS1 address become absolute symbols from gen/syms.s) →
# object. Header dependencies come from -MMD; when the flags change, everything is rebuilt.
# C-код гри для ПК-порту → port/build-win32/libgame.a (викликає port/build_game.sh, запуск з кореня репозиторію).
# Кожен TU: clang -S → asmfilter.py (дані з адресою PS1 стають абсолютними символами з gen/syms.s) → об'єкт.
# Залежності від заголовків дає -MMD; після зміни прапорців перезбираємо все.

O       := port/build-win32/game
CC      := $(LLVM_MINGW)/bin/i686-w64-mingw32-gcc
# -fno-delete-null-pointer-checks: on the PS1 reading through NULL (+ offset) is a valid kernel-RAM access, and the
# game checks a pointer for NULL after using it; without the flag clang removes such checks (43 functions) /
# на PS1 читання через NULL (+ зміщення) — звичайний доступ до RAM ядра, і гра перевіряє покажчик на NULL уже після
# використання; без прапорця clang такі перевірки прибирає (43 функції)
CFLAGS  := -w -std=gnu89 -O1 -g -fno-omit-frame-pointer -fcommon -fno-strict-aliasing -fno-builtin -fwrapv \
           -fno-delete-null-pointer-checks \
           -Wno-error=incompatible-pointer-types -Wno-error=int-conversion \
           -DNON_MATCHING -DPC_PORT -DM2CTX '-DINCLUDE_ASM(F,N)=' '-DINCLUDE_RODATA(F,N)=' \
           -Iport/include -Iinclude -Isrc -Isrc/ovl_f -Isrc/ovl_g -Isrc/ovl_i

SRCS    := $(wildcard src/*.c src/ovl_*/*.c)
OBJS    := $(addprefix $(O)/,$(notdir $(SRCS:.c=.o)))
vpath %.c src src/ovl_f src/ovl_g src/ovl_i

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

$(O)/%.o: %.c $(O)/flags.txt port/gen/syms.txt port/asmfilter.py
	$(CC) $(CFLAGS) $(EXTRA) -MMD -MP -MF $(O)/$*.d -MT $@ -S $< -o $(O)/$*.raw.s
	python3 port/asmfilter.py port/gen/syms.txt $(O)/$*.raw.s $(O)/$*.s
	$(CC) -c $(O)/$*.s -o $@

-include $(OBJS:.o=.d)

.PHONY: all
