# confl.sh FILE PSEUDO: conflict list of a pseudo from the .greg dump
python3 - "$1" "$2" <<'P'
import sys,re
s=open('tools/match/prio.py').read().replace("print(q,N","pass;(q,N")
sys.argv=['x',sys.argv[1],]+sys.argv[2:]
exec(s.split("\nN=[")[0])
for p in sys.argv[2:]:
    for l in re.findall(r'^;; %s (?:conflicts|preferences):.*(?:\n;?\s+[\d ]+$)*'%p,G,re.M): print(l[:400])
P
