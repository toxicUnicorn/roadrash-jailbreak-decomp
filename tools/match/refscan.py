"""refscan.py MAXSCORE [SECONDS]: changes the number of references of a variable without changing the instructions
(`v = A - B;` -> `v = -B; v += A;`, `v = A op B;` -> `v = A; v op= B;`, `v = (E)` -> `v = E1; v = v op …`), alone, in pairs
and together with merges of variables. Global-alloc orders pseudos by floor(log2(refs))*refs/len, and the references are
counted before combine, so this swaps two registers. Prints improvements; bodies go to local/dt/rs/FUNC.c"""
import sys,os,re,time,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,mut,vt
BIN=re.compile(r'^( *)(\w+) = ([^;{}]*);$',re.M)
def split2(e):
    """(left, operator, right) at the last top-level + - | & ^ * >> << of e, else None"""
    d=0; best=None; i=0
    while i<len(e):
        c=e[i]
        if c in '([': d+=1
        elif c in ')]': d-=1
        elif d==0:
            if c in '?,' or e[i:i+2] in('&&','||','==','!=','<=','>='): return None
            if e[i:i+3] in(' + ',' - ',' | ',' & ',' ^ ',' * ',' / '): best=(i,e[i+1],3)
            elif e[i:i+4] in(' >> ',' << ') : best=best if best and best[1] in '+-|&^' else (i,e[i+1:i+3],4)
            elif e[i:i+3] in(' < ',' > '): return None
        i+=1
    return best and (e[:best[0]],best[1],e[best[0]+best[2]:])
def splits(b):
    for m in BIN.finditer(b):
        q=split2(m.group(3))
        if not q: continue
        ind,v,(A,o,B)=m.group(1),m.group(2),q; n=b.count('\n',0,m.start())
        w=re.compile(r'\b%s\b'%v); cand=[]
        if not w.search(B): cand.append(('a','%s = %s;\n%s%s %s= %s;'%(v,A,ind,v,o,B)))
        if o=='-' and not w.search(A): cand.append(('n','%s = -(%s);\n%s%s += %s;'%(v,B,ind,v,A)) ); 
        if o in('+','|','&','^','*') and not w.search(A): cand.append(('b','%s = %s;\n%s%s %s= %s;'%(v,B,ind,v,o,A)))
        # the statement may be the single body of an if without braces: drafts always have braces
        for k,t in cand: yield 'sp%s%d:%s'%(k,n,v),b[:m.start()]+ind+t+b[m.end():]
def one(a):
    f,src,secs=a; out=[]; t0=time.time()
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('keep','bo'):
            p='local/dt/%s/%s.c'%(d,f)
            if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        for nm,b in seeds:
            b='\n'.join(l for l in b.split('\n') if not l.startswith('//')); b0=m.fine(m.scores([b])[0]); cur=[(b0,'',b)]
            for dep in range(3):
                vs=[]
                for _,h,c in cur:
                    vs+=[(h+' '+k,t) for k,t in splits(c)]+[(h+' '+k,t) for k,t in mut.mutations(c) if k.startswith('merge')]
                if not vs or time.time()-t0>secs: break
                vs=vs[:900]; r=m.scores([t for _,t in vs]); o=sorted(((m.fine(q),h,t) for q,(h,t) in zip(r,vs)),key=lambda z:z[0]); cur=o[:8]
                if o[0][0]<b0:
                    out.append((b0,o[0][0],f,nm,o[0][1])); os.makedirs('local/dt/rs',exist_ok=True); open('local/dt/rs/%s.%s.c'%(f,nm),'w',encoding='utf-8').write('// %d %s\n'%o[0][:2]+o[0][2])
    except Exception as e: out.append((10**6,10**6,f,'ERR',repr(e)[:120]))
    return out
if __name__=='__main__':
    L=[l.split() for l in open('local/rank_now.txt')]; mx=int(sys.argv[1]); s=int(sys.argv[2]) if len(sys.argv)>2 else 60
    with mp.Pool(12) as p:
        for r in p.imap_unordered(one,[(l[2],l[3],s) for l in L if int(l[0])<=mx]):
            for q in r: print(*q,flush=True)
