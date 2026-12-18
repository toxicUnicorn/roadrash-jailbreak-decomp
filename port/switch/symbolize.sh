#!/bin/bash
# Turns the rrj_game+OFFSET addresses in a Switch rrj.log (or an Atmosphère crash report) into function names and
# source lines. Run in WSL: bash port/switch/symbolize.sh path/to/rrj.log [path/to/rrj_game.elf]. The .elf must come
# from the same build as the rrj.nro that wrote the log (port/build-switch/rrj_game.elf by default).
# Перетворює адреси rrj_game+ЗМІЩЕННЯ у rrj.log зі Switch (або у звіті Atmosphère про збій) на назви функцій і
# рядки коду. Запускати у WSL: bash port/switch/symbolize.sh шлях/до/rrj.log [шлях/до/rrj_game.elf]. .elf має бути
# з тієї самої збірки, що й rrj.nro, який записав журнал (типово port/build-switch/rrj_game.elf).
set -e
[ $# -ge 1 ] || { echo "usage: $0 rrj.log [rrj_game.elf]"; exit 1; }
LOG=$(realpath -m "$1")
ELF=$(realpath -m "${2:-$(dirname "$0")/../build-switch/rrj_game.elf}")
. "$(dirname "$0")/../versions.env"
[ -f "$LOG" ] || { echo "usage: $0 rrj.log [rrj_game.elf]"; exit 1; }
A2L=$DEVKITPRO/devkitA64/bin/aarch64-none-elf-addr2line
# each line as it is, followed by the function and line of every rrj_game+OFFSET in it
# кожен рядок як є, а після нього — функція й рядок для кожного rrj_game+ЗМІЩЕННЯ в ньому
while IFS= read -r line || [ -n "$line" ]; do
  printf '%s\n' "$line"
  for off in $(printf '%s\n' "$line" | grep -oE 'rrj_game ?\+ ?(0x)?[0-9A-Fa-f]+' | grep -oE '[0-9A-Fa-f]+$'); do
    printf '        = %s\n' "$("$A2L" -f -C -p -e "$ELF" "0x$off" | sed 's#/mnt/.*/roadrash-jailbreak-decomp/##')"
  done
done < "$LOG"
