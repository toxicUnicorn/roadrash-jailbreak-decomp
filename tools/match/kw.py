"""kw.py VARIANTS FUNC FROM TO [N]: like ks.py, but compares only instructions FROM..TO of the original (the closest
place in each variant is found by itself) and groups variants that give the same code there: shows which forms of one
statement change the code at all
Порівнює лише інструкції FROM..TO оригіналу й групує варіанти з однаковим кодом у цьому місці"""
import sys,multiprocessing as mp; sys.path[:0]=['tools/match','tools']; import mini,ks,difflib
def one(c):
    m=mini.Mini(S,F); T=[ks.mask(x) for x in m.t][A:B]; r=[]
    for i,a in zip([i for i,_ in c],m.asm([v for _,v in c])):
        if a is None: r.append((10**6,(),i)); continue
        M=[ks.mask(x) for x in a]; best=None
        for s in range(max(0,A-15),A+16):
            for n in range(B-A-4,B-A+5):
                d=sum(max(i2-i1,j2-j1) for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,M[s:s+n],T,autojunk=False).get_opcodes() if op!='equal')
                if best is None or d<best[0]: best=(d,tuple(a[s:s+n]))
        r.append((best[0],best[1],i))
    return r
if __name__=='__main__':
    F=sys.argv[2]; A,B=int(sys.argv[3]),int(sys.argv[4])+1; N=int(sys.argv[5]) if len(sys.argv)>5 else 6
    S={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[F]; V=open(sys.argv[1],encoding='utf-8').read().split('\n=====\n')
    L=list(enumerate(V)); C=[L[i:i+4] for i in range(0,len(L),4)]
    with mp.get_context('fork').Pool(24) as p: q=sum(p.map(one,C),[])
    G={}
    for d,a,i in q: G.setdefault((d,tuple(ks.mask(x) for x in a)),[]).append((i,a))
    for (d,_),g in sorted(G.items(),key=lambda z:z[0][0])[:N]:
        print('== %d, %d variants:'%(d,len(g)),'; '.join(V[i].split('\n',1)[0][2:] for i,_ in g[:4])); print('   '+'\n   '.join(g[0][1]))
