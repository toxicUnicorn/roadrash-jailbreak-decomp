# keepsearch.sh SEC N FUNC... : searches from local/dt/keep/FUNC.c (clean bodies), natural mutations only
S=$1; N=$2; shift 2
for f in "$@"; do cp local/dt/keep/$f.c /tmp/$f.n.c; (ND=1 bash tools/match/seedv.sh $f $S $N | sort -t'>' -k2 -n | head -1 | cut -c1-260) & done; wait
