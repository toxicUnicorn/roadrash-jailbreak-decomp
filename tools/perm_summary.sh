#!/usr/bin/env bash
# Shows the distinct changes that permuter found for function $1 (one per line, with a count)
# Показує різні зміни, які permuter знайшов для функції $1 (по одній на рядок, з кількістю)
cd "$HOME/rrdec-tools/decomp-permuter/nonmatchings/$1" || exit 1
for d in output-*; do
    [ -f "$d/diff.txt" ] || continue
    score=${d#output-}; score=${score%%-*}
    echo "$score | $(grep '^[-+]' "$d/diff.txt" | grep -v '^+++\|^---' | tr -s ' \t' ' ' | tr '\n' ' ')"
done | sort | uniq -c | sort -k2,2n -k1,1rn | head -${2:-15}
