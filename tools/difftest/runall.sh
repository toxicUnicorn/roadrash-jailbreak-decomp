#!/bin/bash
# runall.sh <dump directory> <part> — runs difftest for each <function>.bin and prints a summary: how many
# functions matched and how many mismatched or failed to finish
# runall.sh <каталог дампів> <part> — запускає difftest для кожного <функція>.bin і друкує підсумок: скільки
# функцій збіглося, а скільки розійшлося або не завершилося
DIR=$1; PART=$2
PY=${PY:-python}
export PYTHONIOENCODING=utf-8
cd "$(dirname "$0")/../.."
ok=0; bad=0
for f in "$DIR"/*.bin; do
  n=$(basename "$f" .bin)
  out=$("$PY" tools/difftest/run.py "$f" "$n" "$PART" --show 6 2>&1)
  if [ $? = 0 ]; then ok=$((ok+1)); echo "OK   $n"; else bad=$((bad+1)); echo "DIFF $n"; echo "$out" | sed 's/^/     /'; fi
done
echo "match: $ok, mismatch or failure: $bad"
