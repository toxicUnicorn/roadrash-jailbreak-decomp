#!/bin/bash
# round.sh SECONDS SEED OUT MIN MAX PROCS : beam over drafts with vt score MIN..MAX, no artificial duplicate arms
awk -v a=$4 -v b=$5 '$1>=a&&$1<=b{print $4,$3}' local/rank_now.txt | xargs -P $6 -L 1 bash -c 'NODUP=1 NARROW=1 timeout $(( '$1' + 400 )) python3 tools/match/beam.py $0 $1 '$1' '$2 > $3 2>&1
echo DONE >> $3
