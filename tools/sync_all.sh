#!/usr/bin/env bash
# Syncs INCLUDE_ASM in all C files with the current splat output
# Узгоджує INCLUDE_ASM у всіх C-файлах із поточним виходом splat
python3 -I "$(dirname "$0")/sync_includes.py" "$@"
