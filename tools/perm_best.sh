#!/usr/bin/env bash
# Shows the best permuter result for function $1: the score and the diff against the base code
# Показує найкращий результат permuter для функції $1: бал і diff відносно базового коду
cd "$HOME/rrdec-tools/decomp-permuter/nonmatchings/$1" || exit 1
best=$(ls -d output-* | sort -t- -k2 -n | head -1)
echo "best: $best"
cat "$best/diff.txt" 2>/dev/null | head -${2:-80}
