"""ks.py VARIANTS FUNC [N]: ranks variants (joined by =====, first line //tag) by structure only: register numbers and
labels are masked, so one wrong register choice does not hide progress elsewhere. Prints the N best and the structural
rows of the diff of the best one, which goes to local/dt/bo/FUNC.c"""
import sys,os,re,difflib,multiprocessing as mp; sys.path[:0]=['tools/match','tools']; import mini
R=re.compile(r'\$(\d+|sp|fp)\b')
def mask(x): return R.sub('$',mini.R2.sub('L',x)) if '($29)' not in x else re.sub(r'-?\d+\(\$29\)','N($29)',re.sub(r'^(\w+ )\$\d+',r'\1$',x))
def rows(a,t):
    A=[mask(x) for x in a]; T=[mask(x) for x in t]; o=[]
    for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,A,T,autojunk=False).get_opcodes():
        if op!='equal':
            for q in range(max(i2-i1,j2-j1)): o.append((j1+q,a[i1+q] if i1+q<i2 else '',t[j1+q] if j1+q<j2 else ''))
    return o
def one(c):
    m=mini.Mini(S,F); r=[]
    for i,a in zip([i for i,_ in c],m.asm([v for _,v in c])): r.append((10**6 if a is None else len(rows(a,m.t)),10**6 if a is None else m.fine(a),i))
    return r
if __name__=='__main__':
    F=sys.argv[2]; S={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[F]; V=open(sys.argv[1],encoding='utf-8').read().split('\n=====\n'); n=int(sys.argv[3]) if len(sys.argv)>3 else 10
    L=list(enumerate(V)); k=max(1,min(8,len(L)//24+1)); C=[L[i:i+k] for i in range(0,len(L),k)]
    with mp.get_context('fork').Pool(24) as p: q=sorted(sum(p.map(one,C),[]))
    for s,f,i in q[:n]: print(i,s,f,V[i].split('\n',1)[0])
    b=V[q[0][2]]; open('local/dt/bo/%s.c'%F,'w',encoding='utf-8',newline='\n').write(b); m=mini.Mini(S,F); last=None
    a=m.asm([b])[0]
    if a:
        for j,x,y in rows(a,m.t):
            if last is not None and j>last+1: print('   ..')
            print('%4d %-34s | %s'%(j,x,y)); last=j
