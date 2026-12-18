#!/bin/bash
# build.sh: optimised GCC 2.8.1 cc1 for the variant search only (the project itself is built with the original binary).
# Needs gcc-2.8.1.tar.gz (ftp.gnu.org) as $1. Patches: github.com/decompals/old-gcc. The 64-bit host build keeps
# HOST_WIDE_INT at 32 bits, so constants fold as in the 32-bit original. Prove the result with tools/match/cccmp.py.
# build.sh: оптимізований cc1 з GCC 2.8.1 лише для пошуку варіантів (сам проєкт збирає оригінальний файл).
# Потрібен gcc-2.8.1.tar.gz (ftp.gnu.org) як $1. Патчі: github.com/decompals/old-gcc. У 64-бітній збірці HOST_WIDE_INT
# лишається 32-бітним, тож константи згортаються, як у 32-бітному оригіналі. Перевірка результату: tools/match/cccmp.py.
set -e
TAR=$(realpath "$1"); P=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$P/../../.." && pwd); D=~/rrdec-tools/gcc/2.8.1-psx-fast; W=$(mktemp -d)
cd "$W"; tar xzf "$TAR"; cd gcc-2.8.1
sed -i -- 's/include <varargs.h>/include <stdarg.h>/g' *.c
for f in obstack-2.8.1.h mips psx; do tr -d '\r' < "$P/$f.patch" > "$W/$f.patch"; done
patch -u -p1 obstack.h -i "$W/obstack-2.8.1.h.patch"; patch -u -p1 config/mips/mips.h -i "$W/mips.patch"; patch -su -p1 < "$W/psx.patch"
sed -i 's/#define HOST_BITS_PER_LONG 32/#define HOST_BITS_PER_LONG 64\n#define HOST_BITS_PER_WIDE_INT 32\n#define HOST_WIDE_INT int/' config/i386/xm-i386.h
./configure --target=mips-sony-psx --with-endian-little --with-gnu-as --host=i386-pc-linux --build=i386-pc-linux > conf.log 2>&1
touch insn-config.h
B="-std=gnu89 -O2 -march=native -fno-strict-aliasing -fwrapv -fcommon -fno-pie -w"
make -j"$(nproc)" cc1 CFLAGS="$B -fprofile-generate -fprofile-update=single" LDFLAGS="-static -no-pie -fprofile-generate" > gen.log 2>&1
(cd "$ROOT" && python3 tools/match/cccmp.py "$W/gcc-2.8.1/cc1")
rm -f *.o cc1
make -j"$(nproc)" cc1 CFLAGS="$B -fprofile-use -fprofile-correction -Wno-missing-profile" LDFLAGS="-static -no-pie" > use.log 2>&1
mkdir -p "$D"; cp cc1 "$D/cc1"; rm -rf "$W"
cd "$ROOT" && python3 tools/match/cccmp.py "$D/cc1"
