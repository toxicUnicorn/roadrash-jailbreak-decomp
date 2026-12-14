#!/bin/bash
# build_nm.sh <src.c> <part: f|g|i> — compiles the NON_MATCHING version of the file into build_dt/<part>.o and
# links it at 0x80200000. Undefined symbols are resolved to their addresses in the original (taken from the map
# files of the regular build: EXE + overlay). Result: build_dt/<part>.elf and .map
# build_nm.sh <src.c> <part: f|g|i> — компілює NON_MATCHING-версію файлу в build_dt/<part>.o і лінкує її за
# адресою 0x80200000. Невизначені символи отримують свої адреси з оригіналу (з map-файлів звичайної збірки:
# EXE + оверлей). Результат: build_dt/<part>.elf і .map
cd "$(dirname "$0")/../.."
SRC=$1; PART=$2
T=~/rrdec-tools
mkdir -p build_dt
# the compiler pipeline and its flags are the Makefile's, with -G0 as for the overlay objects
# конвеєр компілятора і його прапорці — з Makefile, з -G0, як для об'єктів оверлеїв
mkvar() { make -s --no-print-directory "print-$1"; }
CPP_FLAGS=$(mkvar CPP_FLAGS)
CC_FLAGS=$(mkvar CC_FLAGS); CC_FLAGS=${CC_FLAGS//-G8/-G0}
MASPSX_FLAGS=$(mkvar MASPSX_FLAGS); MASPSX_FLAGS=${MASPSX_FLAGS//-G8/-G0}
cpp $CPP_FLAGS -DNON_MATCHING -DNM_KEEP_HANDASM "$SRC" \
  | "$(mkvar CC1)" $CC_FLAGS 2>build_dt/$PART.cc1 \
  | "$(mkvar PYTHON)" tools/expand_ulw.py --jtbl-align4 \
  | $(mkvar MASPSX) $MASPSX_FLAGS -o build_dt/$PART.o \
  || { echo "ERROR: compilation failed"; grep -v warning build_dt/$PART.cc1 | head; exit 1; }
$T/bin/mips-linux-gnu-nm -u build_dt/$PART.o | awk '{print $2}' | sort -u > build_dt/$PART.undef
cat build/slus_010.53.map build/ovl_$PART.map | awk '/^ +0x[0-9a-f]+ +[A-Za-z_][A-Za-z_0-9.]*$/{print $2, $1}' | sort -u -k1,1 > build_dt/syms.txt
join build_dt/$PART.undef build_dt/syms.txt | awk '{print $1 " = " $2 ";"}' > build_dt/$PART.syms.ld
comm -23 build_dt/$PART.undef <(awk "{print \$1}" build_dt/syms.txt) > build_dt/$PART.missing0
cat build/*undefined_syms*.txt undefined_syms*.txt 2>/dev/null | sed -nE "s/^ *([A-Za-z_][A-Za-z_0-9]*) *= *(0x[0-9A-Fa-f]+).*/\1 \2/p" | sort -u -k1,1 > build_dt/usyms.txt
join build_dt/$PART.missing0 build_dt/usyms.txt | awk "{print \$1 \" = \" \$2 \";\"}" >> build_dt/$PART.syms.ld
comm -23 build_dt/$PART.missing0 <(awk "{print \$1}" build_dt/usyms.txt) > build_dt/$PART.missing1
grep -E "^[A-Za-z]+_[0-9A-F]{8}$" build_dt/$PART.missing1 | sed -E "s/^(.*_)([0-9A-F]{8})$/\1\2 = 0x\2;/" >> build_dt/$PART.syms.ld
grep -vE "^[A-Za-z]+_[0-9A-F]{8}$" build_dt/$PART.missing1 > build_dt/$PART.missing
cat > build_dt/$PART.ld <<LD
SECTIONS {
  . = 0x80200000;
  .text : { *(.text) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) *(.sdata*) }
  .bss : { *(.bss*) *(.sbss*) *(COMMON) }
  /DISCARD/ : { *(.reginfo) *(.MIPS.abiflags) *(.pdr) *(.comment) *(.gnu.attributes) *(.mdebug*) }
}
INCLUDE build_dt/$PART.syms.ld
LD
$T/bin/mips-linux-gnu-ld -EL -T build_dt/$PART.ld -Map build_dt/$PART.map --no-check-sections -o build_dt/$PART.elf build_dt/$PART.o 2>&1 | head -5
echo "undefined without an address: $(wc -l < build_dt/$PART.missing)"; head -5 build_dt/$PART.missing
$T/bin/mips-linux-gnu-size build_dt/$PART.elf
