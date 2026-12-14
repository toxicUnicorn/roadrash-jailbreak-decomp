#!/usr/bin/env bash
# Sizes of .text/.rodata/.data of each C file object (hex)
# Розміри .text/.rodata/.data кожного об'єкта C-файлів (hex)
for o in $(find build/src -name '*.c.o' | sort); do
    "$HOME/rrdec-tools/bin/mips-linux-gnu-objdump" -h "$o" | awk -v f="$o" '$2 ~ /^\.(text|rodata|data|sdata|sbss|bss)$/ {printf "%-28s %-8s %s\n", f, $2, $3}'
done
