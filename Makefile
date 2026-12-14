# Road Rash: Jailbreak (SLUS_010.53) — matching build
# Run in WSL: make setup && make split && make
# Road Rash: Jailbreak (SLUS_010.53) — збірка, що байт у байт збігається з оригіналом
# Запуск у WSL: make setup && make split && make

# pipefail: a cc1 error in the middle of the cpp | cc1 | maspsx pipeline must stop the build
# pipefail: помилка cc1 посеред конвеєра cpp | cc1 | maspsx має зупиняти збірку
SHELL := /bin/bash -o pipefail

TOOLS    ?= $(HOME)/rrdec-tools
VENV     := $(TOOLS)/venv
PYTHON   := $(VENV)/bin/python
CROSS    := $(TOOLS)/bin/mips-linux-gnu-
AS       := $(CROSS)as
LD       := $(CROSS)ld
OBJCOPY  := $(CROSS)objcopy
CPP      := cpp
CC1      := $(TOOLS)/gcc/2.8.1-psx/cc1
MASPSX   := $(PYTHON) $(TOOLS)/maspsx/maspsx.py

BUILD    := build
OVERLAYS := f g i

AS_FLAGS  := -EL -march=r3000 -mtune=r3000 -no-pad-sections -G0 -Iinclude
CPP_FLAGS := -nostdinc -Iinclude -Isrc -undef -Wall -lang-c -fno-builtin -D_LANGUAGE_C -DPSX -DMIPSEL
CC_FLAGS  := -O2 -G8 -quiet -mcpu=3000 -fgnu-linker -mgas -gcoff
# -G0 from AS_FLAGS is not passed: maspsx would take it as its own -G and disable $gp
# -G0 з AS_FLAGS не передаємо: maspsx сприйняв би його як власний -G і вимкнув би $gp
MASPSX_FLAGS := --aspsx-version=2.81 -G8 --use-comm-section --run-assembler --gnu-as-path=$(AS) $(filter-out -G0,$(AS_FLAGS))
LD_FLAGS  := -EL --no-check-sections -nostdlib

# Each target's object files are taken from its linker script, which splat generates
# Об'єктні файли кожної цілі беремо з її лінкер-скрипту, який генерує splat
objs_of = $(shell grep -o 'build/[^()]*\.o' $(1) 2>/dev/null | sort -u)

MAIN_ELF := $(BUILD)/slus_010.53.elf
MAIN_BIN := $(BUILD)/SLUS_010.53
OVL_BINS := $(BUILD)/RASHCDF.BIN $(BUILD)/RASHCDG.BIN $(BUILD)/RASHCDI.BIN

.PHONY: all check split clean distclean setup

all: check

check: $(MAIN_BIN) $(OVL_BINS)
	@sha1sum -c slus_010.53.sha1 $(foreach o,$(OVERLAYS),ovl_$(o).sha1)

split:
	rm -rf asm/nonmatchings asm/data asm/ovl_f asm/ovl_g asm/ovl_i
	$(PYTHON) -m splat split splat.yaml
	$(foreach o,$(OVERLAYS),$(PYTHON) -m splat split ovl_$(o).yaml &&) true
	$(PYTHON) tools/fix_gte.py

setup:
	bash tools/setup_wsl.sh

# EXE: a header (0x800 bytes) followed by the body, which is linked to load at 0x80010000
# EXE: заголовок (0x800 байтів), а за ним тіло, злінковане для завантаження за адресою 0x80010000
$(MAIN_BIN): $(MAIN_ELF)
	$(OBJCOPY) -O binary -j .header $< $@.hdr
	$(OBJCOPY) -O binary -R .header $< $@.body
	cat $@.hdr $@.body > $@
	rm -f $@.hdr $@.body

$(MAIN_ELF): $(call objs_of,$(BUILD)/slus_010.53.ld) $(BUILD)/slus_010.53.ld symbol_addrs.txt
	$(LD) $(LD_FLAGS) -T $(BUILD)/slus_010.53.ld -T $(BUILD)/undefined_syms_auto.txt \
	    -T $(BUILD)/undefined_funcs_auto.txt -Map $(BUILD)/slus_010.53.map -o $@

define OVERLAY_RULES
$(BUILD)/ovl_$(1).elf: $$(call objs_of,$(BUILD)/ovl_$(1).ld) $(BUILD)/ovl_$(1).ld symbol_addrs.txt symbol_addrs_ovl_$(1).txt
	$$(LD) $$(LD_FLAGS) -T $(BUILD)/ovl_$(1).ld -T $(BUILD)/ovl_$(1).undefined_syms_auto.txt \
	    -T $(BUILD)/ovl_$(1).undefined_funcs_auto.txt -Map $(BUILD)/ovl_$(1).map -o $$@

$(BUILD)/RASHCD$(shell echo $(1) | tr a-z A-Z).BIN: $(BUILD)/ovl_$(1).elf
	$$(OBJCOPY) -O binary $$< $$@
endef
$(foreach o,$(OVERLAYS),$(eval $(call OVERLAY_RULES,$(o))))

$(BUILD)/%.s.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(AS_FLAGS) -o $@ $<

C_DEPS := $(wildcard include/*.h) $(shell find rodata asm_manual -name "*.s" 2>/dev/null) tools/expand_ulw.py

# Overlays are built with -G0: they have no $gp-relative accesses
# Оверлеї зібрано з -G0: у них немає звертань через $gp
OVL_OBJS := $(foreach o,$(OVERLAYS),$(BUILD)/src/ovl_$(o)/ovl_$(o).c.o)
$(OVL_OBJS): CC_FLAGS := $(subst -G8,-G0,$(CC_FLAGS))
$(OVL_OBJS): MASPSX_FLAGS := $(subst -G8,-G0,$(MASPSX_FLAGS))
# In overlay rodata the switch jump tables are aligned to 4 bytes, not 8 (see jtbl_8005C35C), as in file.c
# У rodata оверлеїв таблиці переходів switch вирівняно на 4 байти, а не на 8 (див. jtbl_8005C35C), як у file.c
$(OVL_OBJS): FILTER_FLAGS := --jtbl-align4

# the hw_psxfile library (file.c) was built differently from the game code: its jump tables are aligned to 4 bytes
# бібліотеку hw_psxfile (file.c) зібрано інакше, ніж код гри: її таблиці переходів вирівняно на 4 байти
$(BUILD)/src/file.c.o: FILTER_FLAGS := --jtbl-align4

ifdef PERMUTER
# permuter's import.py takes the compile command from make --dry-run and does not understand shell operators such
# as || and ;, so for it the rule is the bare pipeline, without the cc1 error check
# import.py з permuter бере команду компіляції з make --dry-run і не розуміє операторів shell на зразок || та ;,
# тож для нього правило — це лише конвеєр, без перевірки помилок cc1
$(BUILD)/%.c.o: %.c $(C_DEPS)
	$(CPP) $(CPP_FLAGS) $< | $(CC1) $(CC_FLAGS) | $(PYTHON) tools/expand_ulw.py $(FILTER_FLAGS) | $(MASPSX) $(MASPSX_FLAGS) -o $@
else
$(BUILD)/%.c.o: %.c $(C_DEPS)
	@mkdir -p $(dir $@)
	$(CPP) $(CPP_FLAGS) $< | $(CC1) $(CC_FLAGS) 2> $@.cc1 | $(PYTHON) tools/expand_ulw.py $(FILTER_FLAGS) | $(MASPSX) $(MASPSX_FLAGS) -o $@ || (cat $@.cc1 >&2; rm -f $@ $@.cc1; exit 1)
	@ # cc1 2.8.1 returns 0 even after errors: look for them in stderr (everything that is not a warning) / cc1 2.8.1 повертає 0 навіть після помилок: шукаємо їх у stderr (усе, що не warning)
	@cat $@.cc1 >&2; if grep -E '^[^ ]+:[0-9]+: ' $@.cc1 | grep -qv 'warning:'; then rm -f $@ $@.cc1; exit 1; fi; rm -f $@.cc1
endif

clean:
	rm -rf $(BUILD)/asm $(BUILD)/src $(BUILD)/*.elf $(BUILD)/*.map $(MAIN_BIN) $(OVL_BINS)

distclean:
	rm -rf $(BUILD) asm/nonmatchings asm/data asm/ovl_* asm/text_main.s asm/header.s

# Prints a variable for the scripts in tools/: make -s print-CPP_FLAGS
# (target-specific values, such as -G0 for the overlays, are not applied: the scripts work those out themselves)
# Друкує змінну для скриптів у tools/: make -s print-CPP_FLAGS
# (значень для окремих цілей, як-от -G0 для оверлеїв, тут не враховано: скрипти визначають їх самі)
print-%:
	@echo '$($*)'
