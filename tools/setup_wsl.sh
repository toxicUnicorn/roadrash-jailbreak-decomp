#!/usr/bin/env bash
# Installs the decompilation tools without sudo: MIPS binutils, Python packages, the PsyQ compiler.
# Встановлює інструменти для декомпіляції без sudo: MIPS binutils, Python-пакети, компілятор PsyQ.
set -euo pipefail
TOOLS="$HOME/rrdec-tools"
mkdir -p "$TOOLS/debs" "$TOOLS/root"

# MIPS binutils (as, ld, objcopy) from the Ubuntu package, unpacked locally
# MIPS binutils (as, ld, objcopy) з пакета Ubuntu, розпаковані локально
if [ ! -x "$TOOLS/root/usr/bin/mips-linux-gnu-as" ]; then
    cd "$TOOLS/debs"
    apt-get download binutils-mips-linux-gnu
    for d in ./*.deb; do dpkg -x "$d" "$TOOLS/root"; done
fi
# Wrappers with LD_LIBRARY_PATH, because the libraries are not in the system path
# Обгортки з LD_LIBRARY_PATH, бо бібліотеки лежать не в системному шляху
mkdir -p "$TOOLS/bin"
for exe in "$TOOLS"/root/usr/bin/mips-linux-gnu-*; do
    name=$(basename "$exe")
    printf '#!/bin/sh\nLD_LIBRARY_PATH="%s/root/usr/lib/x86_64-linux-gnu" exec "%s" "$@"\n' "$TOOLS" "$exe" > "$TOOLS/bin/$name"
    chmod +x "$TOOLS/bin/$name"
done
"$TOOLS/bin/mips-linux-gnu-as" --version | head -1

# Python environment
# Python-середовище
if [ ! -d "$TOOLS/venv" ]; then
    python3 -m venv "$TOOLS/venv"
fi
"$TOOLS/venv/bin/pip" install -q --upgrade pip
"$TOOLS/venv/bin/pip" install -q "splat64[mips]==0.50.1" spimdisasm==1.42.4 rabbitizer==1.16.2 crunch64==0.6.2 pyyaml pycparser colorama ansiwrap watchdog python-Levenshtein cxxfilt n64img decomp-permuter 2>/dev/null \
    || "$TOOLS/venv/bin/pip" install -q "splat64[mips]==0.50.1" spimdisasm==1.42.4 rabbitizer==1.16.2 crunch64==0.6.2 pyyaml pycparser colorama watchdog python-Levenshtein cxxfilt
"$TOOLS/venv/bin/python" -c "import splat, spimdisasm; print('splat', splat.__version__, 'spimdisasm', spimdisasm.__version__)"

# maspsx: a wrapper over GNU as that reproduces the behaviour of ASPSX from PsyQ
# maspsx: обгортка над GNU as, яка відтворює поведінку ASPSX з PsyQ
# (it is cloned into a temporary folder first, so that an interrupted clone is never taken for a complete one)
# (спершу клонуємо в тимчасову теку, щоб перерваний клон не можна було сприйняти за повний)
if [ ! -d "$TOOLS/maspsx" ]; then
    rm -rf "$TOOLS/maspsx.tmp"
    git clone -q https://github.com/mkst/maspsx.git "$TOOLS/maspsx.tmp"
    git -C "$TOOLS/maspsx.tmp" checkout -q 4ffa8b5106f9780d5d4aa7609f184949433ddbbc # pinned commit: the build must stay byte-exact / зафіксований коміт: збірка має лишатися точною до байта
    mv "$TOOLS/maspsx.tmp" "$TOOLS/maspsx"
fi

# Old PsyQ GCCs built for Linux (decompals/old-gcc). The build uses only 2.8.1-psx; other versions
# (2.7.2-psx, 2.8.0-psx, 2.95.2-psx, 2.7.2-cdk… — for tools/try_flags.sh <function> <version>) can be added
# with GCC_VERSIONS="2.8.1-psx 2.7.2-psx" bash tools/setup_wsl.sh.
# A download goes to a .part file and is renamed only when complete, and a version is unpacked into a
# temporary folder first, so an interrupted run is not taken for an installed compiler.
# Старі GCC з PsyQ, зібрані під Linux (decompals/old-gcc). Збірка використовує лише 2.8.1-psx; інші версії
# (2.7.2-psx, 2.8.0-psx, 2.95.2-psx, 2.7.2-cdk… — для tools/try_flags.sh <функція> <версія>) можна додати
# так: GCC_VERSIONS="2.8.1-psx 2.7.2-psx" bash tools/setup_wsl.sh.
# Файл завантажуємо під назвою .part і перейменовуємо лише після завершення, а кожну версію спершу
# розпаковуємо в тимчасову теку, тож перерваний запуск не лишить нічого, що можна сприйняти за встановлений
# компілятор.
mkdir -p "$TOOLS/gcc"
for v in ${GCC_VERSIONS:-2.8.1-psx}; do
    if [ ! -x "$TOOLS/gcc/$v/cc1" ]; then
        f="$TOOLS/gcc/gcc-$v.tar.gz"
        if [ ! -f "$f" ]; then
            curl -sfL -o "$f.part" "https://github.com/decompals/old-gcc/releases/download/0.14/gcc-$v.tar.gz" \
                && mv "$f.part" "$f" \
                || { echo "no gcc-$v"; rm -f "$f.part"; continue; }
        fi
        rm -rf "$TOOLS/gcc/$v.tmp" && mkdir -p "$TOOLS/gcc/$v.tmp"
        if tar xzf "$f" -C "$TOOLS/gcc/$v.tmp"; then
            rm -rf "$TOOLS/gcc/$v" && mv "$TOOLS/gcc/$v.tmp" "$TOOLS/gcc/$v" && rm -f "$f"
        else
            echo "gcc-$v: broken archive, removed"; rm -rf "$TOOLS/gcc/$v.tmp" "$f"
        fi
    fi
done
ls "$TOOLS/gcc"
echo DONE
