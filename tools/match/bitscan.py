"""bitscan.py OUT [SECONDS] [FUNC...]: flag words that are really bit fields. Rewrites mask operations (`x &= ~M;`,
`x |= M;`, `x = (x & ~M) | (v << s);`, `x & M`, `(x >> s) & m`) of the best body of each unmatched function as bit field
accesses, greedily, and prints improvements; bodies go to local/dt/bf/FUNC.c (GCC expands a field store as and, then
the constant, so the schedule differs).
Маски, що насправді є бітовими полями: жадібно замінює операції з масками на звертання до полів."""
import sys,os,re,time,multiprocessing as mp; sys.path[:0]=['local/dt','tools/match','tools']
import mini,mut,ks
LV=r'(\*\([us]32\*\)(?:0x[0-9A-F]+|\w+|\((?:[^()]|\([^()]*\))*\))|\w+(?:(?:->|\.)\w+(?:\[\w+\])?)+)'
NUM=r'(0x[0-9A-Fa-f]+|\d+)'
def bits(m):
    m&=0xFFFFFFFF
    if not m: return None
    s=(m&-m).bit_length()-1; w=m>>s
    return (s,w.bit_length()) if w&(w+1)==0 and w.bit_length()<32 else None
def acc(x,s,w,sg='u'): return '((%sBf_%d_%d*)&%s)->f'%('' if sg=='u' else 'S',s,w,x)
def ty(b):
    r=''
    for S,s,w in sorted(set(re.findall(r'\((S?)Bf_(\d+)_(\d+)\*\)',b))):
        s=int(s);w=int(w); r+='typedef struct {%s %s32 f : %d;%s } %sBf_%d_%d;\n'%(' u32 a : %d;'%s if s else '','s' if S else 'u',w,' u32 b : %d;'%(32-s-w) if s+w<32 else '',S,s,w)
    return r
def sites(b):
    R=[]
    def add(m,t): R.append((m.start(),m.end(),t))
    for m in re.finditer(LV+r' &= ~'+NUM+';',b):
        z=bits(int(m.group(2),0)); z and add(m,acc(m.group(1),*z)+' = 0;')
    for m in re.finditer(LV+r' &= '+NUM+';',b):
        z=bits(~int(m.group(2),0)); z and add(m,acc(m.group(1),*z)+' = 0;')
    for m in re.finditer(LV+r' \|= '+NUM+';',b):
        v=int(m.group(2),0); z=bits(v); z and add(m,acc(m.group(1),*z)+' = %d;'%((1<<z[1])-1) )
    for m in re.finditer(LV+r' = \(?'+LV+r' & (~?)'+NUM+r'\)? \| ([^;]+);',b):
        x,y,n,k,v=m.groups()
        if x!=y: continue
        k=int(k,0); z=bits(k if n else ~k)
        if not z: continue
        s,w=z; q=re.match(r'^\(?(.*) << (\d+)\)?$',v)
        if q and int(q.group(2))==s: add(m,acc(x,s,w)+' = %s;'%(q.group(1)+(')' if q.group(1).count('(')>q.group(1).count(')') else '')))
        elif re.fullmatch(NUM,v): add(m,acc(x,s,w)+' = %d;'%(int(v,0)>>s))
    for m in re.finditer(r'\(?'+LV+r' >> (\d+)\)? & '+NUM,b):
        z=bits(int(m.group(3),0)); s=int(m.group(2))
        if z and z[0]==0 and s+z[1]<=32: add(m,(')' if 0 else '')+acc(m.group(1),s,z[1]) if m.group(0).count('(')==m.group(0).count(')') else m.group(0))
    for m in re.finditer(LV+r' & '+NUM+r'(?=\)| \?| &&| \|\|)',b):
        z=bits(int(m.group(2),0)); z and z[1]==1 and add(m,acc(m.group(1),*z))
    for m in re.finditer(LV+r' >> (\d+)(?!\d|\)? &)',b):
        s=int(m.group(2)); add(m,acc(m.group(1),s,32-s)) if 0<s<32 else None
    for m in re.finditer(r'\(s32\)'+LV+r' < 0',b): add(m,acc(m.group(1),31,1))
    return [r for r in R if b[r[0]:r[1]]!=r[2]]
def one(a):
    f,s=a; t0=time.time()
    try:
        m=mini.Mini(s,f); B=[]
        for d in ('src','bo','ts','out','keep','cur'):
            p='local/dt/%s/%s.c'%(d,f)
            if d=='src': x=m.draft
            elif os.path.exists(p): x=open(p,encoding='utf-8').read()
            else: continue
            x=mut.clean(re.sub(r'^//.*\n','',x)).strip('\n'); q=m.asm([x])[0]
            if q is not None: B.append((len(ks.rows(q,m.t)),m.fine(q),x))
        if not B: return f,None
        b0=b=min(B)
        ap=lambda x,S: __import__('functools').reduce(lambda y,r:y[:r[0]]+r[2]+y[r[1]:],sorted(S,reverse=True),x)
        while time.time()-t0<T:
            S=sites(b[2]); V=[ap(b[2],[r]) for r in S]
            if not V: break
            N=[]; 
            for r in sorted(S):
                if not N or r[0]>=N[-1][1]: N.append(r)
            V.append(ap(b[2],N)); 
            for k in {r[2].split(')')[0] for r in N}: V.append(ap(b[2],[r for r in N if r[2].split(')')[0]==k]))
            R=[]
            for k in range(0,len(V),12):
                for v,q in zip(V[k:k+12],m.asm([ty(v)+v for v in V[k:k+12]])):
                    if q is not None: R.append((len(ks.rows(q,m.t)),m.fine(q),v))
            if not R or min(R)[:2]>=b[:2]: break
            b=min(R)
        if b is not b0: os.makedirs('local/dt/bf',exist_ok=True); open('local/dt/bf/%s.c'%f,'w',encoding='utf-8',newline='\n').write(ty(b[2])+b[2])
        return f,(b0[:2],b[:2],len(sites(b0[2])))
    except Exception as e: return f,repr(e)[:90]
if __name__=='__main__':
    T=float(sys.argv[2]) if len(sys.argv)>2 else 300
    J=[l.split()[2:4] for l in open('local/rank_now.txt')]; W=sys.argv[3:]
    J=[(f,s) for f,s in J if (not W or f in W) and re.search(r'INCLUDE_ASM\("[^"]*", %s\);'%f,open(s,encoding='utf-8').read())]
    o=open(sys.argv[1],'w',encoding='utf-8')
    with mp.get_context('fork').Pool(26) as p:
        for f,r in p.imap_unordered(one,J): print(f,r if isinstance(r,str) or r is None else '%d %d -> %d %d (%d sites)%s'%(*r[0],*r[1],r[2],' *' if r[1]<r[0] else ''),file=o,flush=True)
