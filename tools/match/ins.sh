# ins.sh CMFILE: CMFILE = blocks "@FUNC\n// comment...\n"; inserts local/dt/hw/FUNC.c with that comment, then make
set -e
python3 - "$1" <<'PY'
import sys,re,subprocess
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}
for b in re.split(r'^@',open(sys.argv[1],encoding='utf-8').read(),flags=re.M)[1:]:
    f,c=b.split('\n',1); f=f.strip(); open('/tmp/cm.txt','w',encoding='utf-8').write(c)
    r=subprocess.run(['python3','tools/match/put.py',src[f],f,'local/dt/hw/%s.c'%f,'/tmp/cm.txt'],capture_output=True,text=True); print(f,r.stdout.strip())
    if r.returncode: print(r.stderr[-800:]); sys.exit('NOT INSERTED: '+f)
PY
make 2>&1 | tail -6
