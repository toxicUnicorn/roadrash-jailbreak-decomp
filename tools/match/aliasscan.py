"""aliasscan.py [MAXSCORE]: a scalar global may really be an array element or a struct field. GCC 2.8.1 lets a scalar
store or load pass an access through a pointer, but not an aggregate one, so the declaration changes the schedule.
Tries every scalar global of every draft as a struct field (alone, in pairs, all together), separately for loads and
stores, and replaces pointer casts `*(T*)(p + off)` by a struct access. Bodies go to local/dt/as/FUNC.c"""
import sys,os,re,itertools,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,vt
def seeds(f,src):
    S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); q=[('src',S[x:y])]
    for d in('keep','bo','rs','ps','ls','as'):
        for p in('local/dt/%s/%s.c'%(d,f),'local/dt/%s/%s.src.c'%(d,f)):
            if os.path.exists(p): q.append((d,open(p,encoding='utf-8').read()))
    return [(n,'\n'.join(l for l in b.split('\n') if not l.startswith('//'))) for n,b in q]
def wrap(b,pat):
    """`*(T*)(X)` -> `(*(struct { T v; }*)(X)).v`; casts that are already wrapped stay"""
    i=0
    while True:
        m=re.compile(pat).search(b,i)
        if not m: return b
        if 'struct' in m.group(1) or m.group(1)=='void': i=m.end(); continue
        j=m.end(); d=1
        while d and j<len(b): d+={'(':1,')':-1}.get(b[j],0); j+=1
        h='(*(struct { %s v; }*)('%m.group(1); b=b[:m.start()]+h+b[m.end():j]+').v'+b[j:]; i=m.start()+len(h)
def one(a):
    f,src=a; out=[]
    try:
        m=mini.Mini(src,f); m.prep(); G={}
        for d in re.finditer(r'^extern ([\w ]+?(?: ?\*)*) ?(?:P32 )?(\w+);',m.E,re.M): G[d.group(2)]=d.group(1)
        q=seeds(f,src); r=m.rate([b for _,b in q]); q=sorted(((z[0],n,b) for z,(n,b) in zip(r,q)),key=lambda z:z[0])[:3]; b0=q[0][0]; best=(b0,'','')
        for s0,nm,b in q:
            T=[]
            for g in sorted(set(re.findall(r'(?<![\w.>&])[A-Za-z_]\w*',b))):
                if g not in G or re.search(r'\b(s32|u32|s16|u16|u8|s8|int|short|char|long)\b|\*',G[g]) is None: continue
                w='(*(struct { %s v; }*)&%s).v'%(G[g],g); pat=r'(?<![\w.>&])%s\b(?!\s*[\[(])'%g
                st=lambda t,p=pat,w=w: re.sub(p+r'(?=\s*(?:[-+|&^*]|<<|>>)?=(?!=))',lambda _:w,t); al=lambda t,p=pat,w=w: re.sub(p,lambda _:w,t)
                T.append((g,al))
                if st(b)!=b and st(b)!=al(b): T.append((g+':w',st))
            for nm2,pat in (('casts',r'\*\(((?:\w+ )*\w+)\*\)\('),('castp',r'\*\(((?:\w+ )*\w+\* ?P32)\*\)\('),('casta',r'\*\(((?:\w+ )*\w+(?:\* ?P32)?)\*\)\(')):
                o=wrap(b,pat)
                if o!=b: T.append((nm2,lambda t,o=o:o))
            V=[(n,t(b)) for n,t in T if not n.startswith('cast')]+[(n,t(b)) for n,t in T if n.startswith('cast')]
            for (n1,t1),(n2,t2) in itertools.combinations([z for z in T if not z[0].startswith('cast')][:24],2): V.append((n1+' '+n2,t2(t1(b))))
            z=b
            for n,t in T:
                if ':' not in n and not n.startswith('cast'): z=t(z)
            V.append(('all',z)); V+=[('all '+k,wrap(z,p)) for k,p in (('casts',r'\*\(((?:\w+ )*\w+)\*\)\('),('casta',r'\*\(((?:\w+ )*\w+(?:\* ?P32)?)\*\)\('))]
            for (n,t),s in zip(V,m.rate([t for _,t in V])):
                if s[0]<best[0]: best=(s[0],nm+' '+n,t)
        if best[2]: os.makedirs('local/dt/as',exist_ok=True); open('local/dt/as/%s.c'%f,'w',encoding='utf-8').write('// %d %s\n'%best[:2]+best[2])
        out.append((b0,best[0],f,best[1]))
    except Exception as e: out.append((10**6,10**6,f,repr(e)[:150]))
    return out
if __name__=='__main__':
    mx=int(sys.argv[1]) if len(sys.argv)>1 else 10**9; L=[l.split() for l in open('local/rank_now.txt')]
    with mp.Pool(14) as p:
        for r in p.imap_unordered(one,[(l[2],l[3]) for l in L if int(l[0])<=mx]):
            for q in r: print(*q,flush=True)
