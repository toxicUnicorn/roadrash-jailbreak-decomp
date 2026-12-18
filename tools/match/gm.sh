# gm.sh GEN FUNC [N] : generator (called with FUNC) -> /tmp/FUNC.v.c -> N best, diff of the best
python3 $1 $2 > /tmp/$2.v.c && python3 tools/match/mv.py /tmp/$2.v.c $2 ${3:-8} && [ -z "$D" ] || python3 tools/match/df.py /tmp/$2.best.c
