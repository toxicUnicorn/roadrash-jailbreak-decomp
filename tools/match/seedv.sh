# seedv.sh FUNC SECONDS N : searches that start only from /tmp/FUNC.n.c (not from bo/draft); results in /tmp/bo_FUNC
export ND=$ND; s=$(awk -v f=$1 '$3==f{print $4}' local/rank_now.txt); grep -v '^//' /tmp/$1.n.c > /tmp/$1.seedv.c
for i in $(seq 1 $3); do NARROW=$((i%2)) NODUP=$ND ONLY=/tmp/$1.seedv.c python3 tools/match/beam.py $s $1 $2 $((90+i)) & done; wait
