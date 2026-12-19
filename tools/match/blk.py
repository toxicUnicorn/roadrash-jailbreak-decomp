"""blk.py GENFILE FUNC [KEY...]: scores every variant of an option generator block by block.

The target function is cut into basic blocks (branch targets and ends of branches, the delay slot stays with its
branch). For every block the tool prints the variants that improve it, even when the whole score got worse, and at the
end the options to try together. A row is counted as 2 when its structure differs and as 1 when only registers or
stack offsets differ.
Оцінює кожен варіант генератора поблоково: показує, які варіанти поліпшують окремий блок, навіть коли загальна оцінка
погіршилася, і наприкінці набір опцій, які варто поєднати."""
import sys,os,re,subprocess,difflib,ast,multiprocessing as mp
sys.path[:0]=['tools/match','tools']; import mini
REG=re.compile(r'\$\d+'); OFF=re.compile(r'-?\d+\(\$29\)'); BR=re.compile(r'^(b\w*|j|jr)\s'); AT=re.compile(r'@(\d+)>')
def skel(x): return REG.sub('$',OFF.sub('S($29)',mini.R2.sub('L',x)))
def blocks(t):
    cut={0,len(t)}
    for i,x in enumerate(t):
        for n in AT.findall(x): cut.add(min(int(n),len(t)))
        if BR.match(x): cut.add(min(i+2,len(t)))
    c=sorted(cut); return list(zip(c,c[1:]))
def score(t,a,bl):
    """per-block cost of asm a against target t"""
    where=[0]*(len(t)+1)
    for k,(x,y) in enumerate(bl):
        for i in range(x,y): where[i]=k
    where[len(t)]=len(bl)-1
    T=[skel(x) for x in t]; A=[skel(x) for x in a]; s=[0]*len(bl)
    for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,A,T,autojunk=False).get_opcodes():
        if op=='equal':
            for i,j in zip(range(i1,i2),range(j1,j2)):
                if mini.R2.sub('L',a[i])!=mini.R2.sub('L',t[j]): s[where[j]]+=1
        else:
            for j in range(j1,j2): s[where[j]]+=2
            s[where[j1]]+=2*max(0,(i2-i1)-(j2-j1))
    return s
def main():
    gen,F=sys.argv[1],sys.argv[2]; S={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[F]
    V=subprocess.run(['python3',gen]+sys.argv[3:],capture_output=True,text=True).stdout.split('\n=====\n')
    global m; m=mini.Mini(S,F); bl=blocks(m.t); m.prep()
    def one(c): return [(i,None if a is None else score(m.t,a,bl)) for (i,_),a in zip(c,m.asm([v for _,v in c]))]
    globals()['_one']=one
    L=list(enumerate(V)); C=[L[i:i+6] for i in range(0,len(L),6)]
    with mp.get_context('fork').Pool(os.cpu_count()) as p: R=dict(sum(p.map(_call,C),[]))
    nm=[v.split('\n',1)[0].lstrip('/') for v in V]; base=R[0]
    if base is None: sys.exit('base variant does not compile')
    good=[i for i in R if R[i] is not None]; tot=sorted((sum(R[i]),i) for i in good)
    print('variants %d, do not compile %d, blocks %d, differing blocks %d'%(len(V),len(V)-len(good),len(bl),sum(map(bool,base))))
    print('base',sum(base)); print('best whole:',' | '.join('%d %s'%(s,nm[i]) for s,i in tot[:3])); pick={}
    for k,(x,y) in enumerate(bl):
        if not base[k]: continue
        r=sorted((R[i][k],sum(R[i]),i) for i in good if R[i][k]<base[k])
        print('block %d-%d: %d'%(x,y,base[k]),'-> '+' | '.join('%d (whole %d) %s'%(a,b,nm[i]) for a,b,i in r[:3]) if r else '-> none')
        if r:
            for key,v in ast.literal_eval(nm[r[0][2]]).items(): pick.setdefault(key,{}); pick[key][v]=pick[key].get(v,0)+base[k]-r[0][0]
    print('try together:',{k:max(v,key=v.get) for k,v in pick.items()})
def _call(c): return _one(c)
if __name__=='__main__': main()
