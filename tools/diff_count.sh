#!/usr/bin/env bash
# Number of differing lines (!!) for each function: diff_count.sh [-p main|f|g|i] [-v] function...
# -v — also print the differing lines themselves
# Кількість розбіжних рядків (!!) для кожної з функцій: diff_count.sh [-p main|f|g|i] [-v] функція...
# -v — вивести й самі розбіжні рядки
part=main
verbose=0
while [ $# -gt 0 ]; do
    case "$1" in
        -p) part=$2; shift 2 ;;
        -v) verbose=1; shift ;;
        *) break ;;
    esac
done
cd "$(dirname "$0")/.."
for f in "$@"; do
    out=$(python3 tools/diff_func.py "$f" "$part")
    printf '%-16s %s\n' "$f" "$(grep -c '^!!' <<< "$out")"
    if [ "$verbose" = 1 ]; then
        grep '^!!' <<< "$out"
    fi
done
