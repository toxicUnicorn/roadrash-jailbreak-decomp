#!/usr/bin/env python3
"""webs.py FUNC [SECONDS] [BODY]: searches how the author shared local variables. From a body with the right structure it
splits variables at their assignments and merges pairs of variables (beam search over both), ranked by structural rows
first, then by register words. Result: local/dt/webs/FUNC.c (first line: score and path)."""
import sys,re,os,time,random,hashlib; sys.path[:0]=['tools/match','tools']; import mini,mut,ks
import multiprocessing as mp
DECL=re.compile(r'(?m)^([ \t]*)((?:s32|u32|s16|u16|s8|u8))\s+(\w+)( = [^;]*)?;[ \t]*$')
ID=lambda v:re.compile(r'(?<![\w.])(?<!->)%s\b'%re.escape(v))
def head(x):
    i=x.rindex('\n}') if x.rstrip().endswith('}') else len(x); j=[m for m in re.finditer(r'(?m)^(?!if\b|while\b|for\b|switch\b|else\b|return\b)\w[^\n;]*\([^;]*?\)\s*\{',x)][-1]; return j.start(),j.end()
def block_end(x,p):
    d=0
    for i in range(p,len(x)):
        if x[i]=='{': d+=1
        elif x[i]=='}':
            d-=1
            if d<0: return i
    return len(x)
def cands(x):
    h0,h=head(x); L=[(m.start(),m.end(),m.group(2),m.group(3),m.group(4)) for m in DECL.finditer(x,h)]; names=[l[3] for l in L]
    pr=set(re.findall(r'(\w+)\s*[,)]',x[h0:h]))
    for a in L:
        if names.count(a[3])>1: continue
        r=ID(a[3]); P=[m.start() for m in r.finditer(x,h) if not a[0]<=m.start()<a[1]]
        if re.search(r'&%s\b'%a[3],x[h:]): continue
        if not P: yield 'rm:'+a[3],x[:a[0]]+x[a[1]+1:]; continue
        # splits
        k=1
        while re.search(r'\bw%d_\b'%k,x): k+=1
        nw='w%d_'%k
        for p in P:
            m=re.compile(re.escape(a[3])+r' = ([^;]*);').match(x,p)
            if not m or (p==P[0] and not a[4]) : continue
            if r.search(m.group(1)): p1=m.end(); continue
            E={block_end(x,p),len(x)}
            lp=x.rfind('\n',0,p); fo=re.match(r'\n\s*for \($',x[lp:p])
            if fo:
                q=x.find('{',p); E.add(block_end(x,q+1))
            for e in sorted(E): yield 'sp:%s@%d-%d'%(a[3],x.count('\n',0,p),x.count('\n',0,e)),x[:a[1]]+'\n    %s %s;'%(a[2],nw)+x[a[1]:p]+r.sub(nw,x[p:e])+x[e:]
        # merges
        for b in L:
            if b[3]==a[3] or names.count(b[3])>1 or a[4] and b[4]: continue
            if a[2]!=b[2] and not {a[2],b[2]}<={'s32','u32'}: continue
            if a[4]: continue
            if re.search(r'&%s\b'%b[3],x[h:]): continue
            yield 'mg:%s>%s'%(a[3],b[3]),x[:h]+r.sub(b[3],(x[:a[0]]+x[a[1]+1:])[h:])
def uniq(i,v):
    # names of types and helpers above the function must differ between variants of one batch
    h=head(v)[0]
    for n in re.findall(r'(?m)^\} (\w+);|^static inline [^(\n]*?(\w+)\(',v[:h]): n=n[0] or n[1]; v=re.sub(r'\b%s\b'%n,'%s_%d'%(n,i),v)
    return v
def score(c):
    m=mini.Mini(S,F); r=[]
    for (i,_),a in zip(c,m.asm([uniq(i,v) for i,v in c])): r.append((10**6,10**6,'',i) if a is None else (len(ks.rows(a,m.t)),m.fine(a),hashlib.md5('\n'.join(a).encode()).hexdigest(),i))
    return r
if __name__=='__main__':
    F=sys.argv[1]; T=float(sys.argv[2]) if len(sys.argv)>2 else 300; S={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[F]
    src=sys.argv[3] if len(sys.argv)>3 else 'local/dt/bo/%s.c'%F; N=int(os.environ.get('J','26')); BW=int(os.environ.get('BW','6'))
    x=re.sub(r'^//[^\n]*\n','',open(src,encoding='utf-8').read()).strip('\n')+'\n'; x=mut.clean(x); t0=time.time()
    with mp.get_context('fork').Pool(N) as P:
        s=P.map(score,[[(0,x)]])[0][0]; best=(s[0],s[1],x,''); st=best; B=[best]; seen={hashlib.md5(x.encode()).digest()}; asmseen={}
        stale=0; done=set()
        Q=[best]
        while time.time()-t0<T and best[:2]!=(0,0) and Q:
            Q.sort(key=lambda q:(q[0]*8+q[1]+random.random()*3)); cur=Q[:BW]; Q=Q[BW:][:300]; C=[]
            for s0,s1,b,p in cur:
                for n,v in cands(b):
                    k=hashlib.md5(v.encode()).digest()
                    if k in seen: continue
                    seen.add(k); C.append((v,p+' '+n))
            if not C: continue
            ch=max(4,min(24,len(C)//(N*3)+1)); J=[[(i,C[i][0]) for i in range(j,min(j+ch,len(C)))] for j in range(0,len(C),ch)]
            for r in P.imap_unordered(score,J):
                for a,f,hsh,i in r:
                    if a>=10**6 or a>best[0]+3: continue
                    z=asmseen.get(hsh,0); asmseen[hsh]=z+1
                    if z>=6: continue
                    q=(a,f+z*1.5,C[i][0],C[i][1]); Q.append(q)
                    if (a,f)<best[:2]: best=(a,f,C[i][0],C[i][1])
    print(F,st[:2],'->',best[:2],'%.0fs n=%d'%(time.time()-t0,len(seen)),best[3][:200],flush=True)
    if best[:2]<st[:2]: os.makedirs('local/dt/webs',exist_ok=True); open('local/dt/webs/%s.c'%F,'w',encoding='utf-8',newline='\n').write('// %d %d%s\n'%(best[0],best[1],best[3])+best[2])
