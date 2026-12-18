"""frag.py build            : index of all matched functions (asm of cc1 -g with C line numbers) -> local/dt/frag.pkl
frag.py FUNC [BODYFILE] [N]: for each mismatch of the draft, matched functions that contain the ORIGINAL fragment, with their C lines"""
import sys,os,re,glob,subprocess,pickle,collections; sys.path[:0]=['tools','tools/match']; import vt
K=6; REG=re.compile(r'\$\d+')
def tok(x):
    """(opcode with immediates, registers); None for instructions that depend on how gas macros are folded"""
    x=x.replace(' !',''); op,_,a=x.partition(' ')
    if op in('lui','la','LABEL') or x.startswith('move $0'): return None
    regs=REG.findall(a); b=REG.sub('R',a)
    b=re.sub(r'LBL<[^>]*>','L',b); b=re.sub(r'@[0-9A-F]+(\+\d+)?','@',b); b=re.sub(r'\b[A-Za-z_]\w{3,}([+-]\d+)?','@',b)
    b=re.sub(r'R,-?\d+\(R\)$','R,n(R)' if '$29' not in a else 'R,sp',b); b=re.sub(r'R,@\(R\)$','R,n(R)',b)
    if op in('jal',): b='@'
    if 'sp' in b or '$29' in a: return (op+' '+b if 'sp' in b else op+' SP',tuple(regs[:1]))
    return (op+' '+b,tuple(regs))
def canon(ts):
    m={}; o=[]
    for t,r in ts:
        o.append(t+'|'+''.join('z' if q=='$0' else chr(97+m.setdefault(q,len(m))) for q in r))
    return tuple(o)
def compile_g(p):
    i=subprocess.run(['cpp','-nostdinc','-Iinclude','-Isrc','-I'+os.path.dirname(p),'-undef','-lang-c','-fno-builtin','-D_LANGUAGE_C','-DPSX','-DMIPSEL',p],capture_output=True,text=True).stdout
    F=subprocess.run(['make','-s','print-CC_FLAGS'],capture_output=True,text=True).stdout.split()
    if 'ovl_' in p: F=['-G0' if x=='-G8' else x for x in F]
    return subprocess.run([vt.CC1]+F+['-g'],input=i,capture_output=True,text=True).stdout
def build():
    D={}
    for p in sorted(glob.glob('src/*.c')+glob.glob('src/*/*.c')):
        asm=vt.merge_labels(compile_g(p)); cur=None; ln=0; nr=False; own=True
        for l in asm.split('\n'):
            m=re.match(r'\s*\.loc\s+\d+\s+(\d+)',l)
            if m: ln=int(m.group(1)); continue
            if l.startswith('\t'):
                if 'set\tnoreorder' in l or 'set\treorder' in l: nr='noreorder' in l
                if cur:
                    for x in vt.expand(l,nr):
                        t=tok(x)
                        if t: D[cur][1].append((t,ln))
            else:
                m=re.match(r'^(\w+):',l)
                if m and not re.match(r'^(LM|LBB|LBE|Le|Lb)\d',l): cur=m.group(1); D[cur]=(p,[])
    I=collections.defaultdict(list)
    for f,(p,L) in D.items():
        for i in range(len(L)-K+1): I[canon([t for t,_ in L[i:i+K]])].append((f,i))
    pickle.dump((D,dict(I)),open('local/dt/frag.pkl','wb')); print(len(D),'functions',sum(len(v[1]) for v in D.values()),'instructions',len(I),'windows')
def ext(A,i,L,j):
    """longest common run through A[i:i+K] ~ L[j:j+K] with one register bijection"""
    f={};g={}
    def ok(x,y):
        if x[0]!=y[0] or len(x[1])!=len(y[1]): return False
        nf=dict(f);ng=dict(g)
        for a,b in zip(x[1],y[1]):
            if nf.setdefault(a,b)!=b or ng.setdefault(b,a)!=a: return False
        f.update(nf);g.update(ng); return True
    n=0
    while i+n<len(A) and j+n<len(L) and ok(A[i+n],L[j+n][0]): n+=1
    k=0
    while i-k-1>=0 and j-k-1>=0 and ok(A[i-k-1],L[j-k-1][0]): k+=1
    return i-k,j-k,n+k
def query(func,body=None,N=2,skip=(),show=True):
    import mini,difflib; D,I=pickle.load(open('local/dt/frag.pkl','rb'))
    src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[func]; m=mini.Mini(src,func); b=open(body,encoding='utf-8').read() if body else m.draft
    o=m.asm([b])[0]; T=m.t; ka=[mini.key(x) for x in o]; bad=set()
    for op,a1,a2,b1,b2 in difflib.SequenceMatcher(None,ka,m.k,autojunk=False).get_opcodes():
        if op!='equal': bad|=set(range(b1,max(b2,b1+1)))
        else: bad|={b1+i for i in range(a2-a1) if mini.strip(o[a1+i])!=mini.strip(T[b1+i])}
    ours=set(); x=[t for t in map(tok,o) if t]
    for i in range(len(x)-K+1): ours.add(canon(x[i:i+K]))
    A=[];pos=[]
    for i,q in enumerate(T):
        t=tok(q)
        if t: A.append(t);pos.append(i)
    hits={}
    for i in range(len(A)-K+1):
        if not any(pos[i+z] in bad for z in range(K)): continue
        w=canon(A[i:i+K])
        if w in ours: continue          # our draft already produces this fragment
        for f,j in I.get(w,[])[:60]:
            if f==func or f in skip: continue
            a,c,n=ext(A,i,D[f][1],j); cov=sum(pos[a+z] in bad for z in range(n)); hits[(f,c)]=max(hits.get((f,c),(0,)),(cov,n,a))
    R=sorted(((v[0],v[1],v[2],f,c) for (f,c),v in hits.items()),reverse=True); used=set(); out=[]
    for cov,n,a,f,c in R:
        sp=set(range(a,a+n))
        if sum(len(sp&u)>len(sp)*.6 for u in used)>=N: continue
        used.add(frozenset(sp)); out.append((cov,n,pos[a],pos[a+n-1],f,c))
        if len(out)>=12: break
    if show:
        print('##',func,'mismatched',len(bad),'hits',len(hits))
        for cov,n,s,e,f,c in out:
            p,L=D[f]; ls=sorted({l for _,l in L[c:c+n]}); S=open(p,encoding='utf-8').read().split('\n')
            print('-- target %d-%d (%d instr, %d of them mismatched) = %s (%s:%d)'%(s,e,n,cov,f,p,ls[0])); 
            for l in ls[:9]: print('      ',l,S[l-1].strip()[:130])
    return out
if __name__=='__main__':
    if sys.argv[1]=='build': build()
    else: query(sys.argv[1],sys.argv[2] if len(sys.argv)>2 and sys.argv[2]!='-' else None,int(sys.argv[3]) if len(sys.argv)>3 else 2)
