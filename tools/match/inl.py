"""inl.py SRC FUNC [SECONDS]: mutates the static inline helpers a draft calls (beam.py only mutates the draft itself).
Best-first over helper mutations; the result (helper clones + body) goes to local/dt/inlo/FUNC.c"""
import os; os.environ.setdefault('DUP','0')
import sys,re,glob,time,hashlib
sys.path[:0]=['tools/match','tools']; import vt,mini; from mut import mutations,clean; from tail_try import nopc
DEF=re.compile(r'^(?:static )?(?:__)?inline [^;{}]*?\b(\w+)\([^;{}]*\)\s*\{.*?^\}\n',re.M|re.S)
def helpers(m):
    H={}
    for p in glob.glob('include/**/*.h',recursive=True)+glob.glob('src/**/*.h',recursive=True):
        for x in DEF.finditer(open(p,encoding='utf-8').read()): H.setdefault(x.group(1),x.group(0))
    for x in re.finditer(r'^static inline [^;{}]*?\b(\w+)\([^;{}]*\)\s*\{.*?^\}\n',m.pre,re.M|re.S): H[x.group(1)]=x.group(0)
    return {k:clean(nopc(v)).strip('\n') for k,v in H.items()}
def uses(t,H): return [h for h in H if re.search(r'\b%s\('%h,t)]
def build(body,C,k):
    """C: ordered {helper: text}; every clone gets a suffix unique to the variant"""
    r=body; names=list(C)
    out=[C[h] for h in names]
    def rn(x):
        for h in names: x=re.sub(r'\b%s\('%h,'%s__h%d('%(h,k),x)
        return x
    return '\n'.join(rn(x) for x in out)+'\n'+rn(body)
def main(src,func,secs):
    m=mini.Mini(src,func); H=helpers(m); t0=time.time(); d=clean(nopc(m.draft)); starts=[('draft',d)]
    for p in ('local/dt/bo/%s.c'%func,'local/dt/out/%s.c'%func):
        if os.path.exists(p): starts.append((p.split('/')[2],clean(re.sub(r'^//.*\n','',open(p,encoding='utf-8').read())).strip('\n')))
    # helpers in dependency order: callee first
    order=[]
    def visit(h,seen=()):
        if h in order or h in seen: return
        for g in uses(H[h].split('{',1)[1],H): visit(g,seen+(h,))
        order.append(h)
    for _,b in starts:
        for h in uses(b.split('{',1)[1],H): visit(h)
    if not order: print('-',func,'no inline helpers',flush=True); return
    C0={h:H[h] for h in order}; Q=[];seen=set();n=0;k=0; first=[]
    for nm,b in starts:
        a=m.asm([build(b,C0,0)])[0]
        if a is None: continue
        Q.append((m.fine(a),0,nm,b,C0)); seen.add(hash(tuple(a)))
    if not Q: print('FAIL',func,getattr(m,'err','')); return
    s0=min(q[0] for q in Q); best=min(Q,key=lambda q:q[0]); base=dict((q[2],q[0]) for q in Q); sd=set()
    while Q and time.time()-t0<secs and best[0]>0:
        Q.sort(key=lambda q:(q[0]+2*q[1])); s,dep,p,b,C=Q.pop(0); V=[]
        for h in order:
            try: ms=mutations(C[h])
            except Exception: continue
            for nm,v in ms:
                D=dict(C); D[h]=v; key=hashlib.md5((b+''.join(D.values())).encode()).digest()
                if key not in sd: sd.add(key); V.append((h+'/'+nm,D))
        for i in range(0,len(V),30):
            if time.time()-t0>secs: break
            c=V[i:i+30]; n+=len(c)
            for (nm,D),a in zip(c,m.asm([build(b,D,j) for j,(_,D) in enumerate(c)])):
                if a is None: continue
                f=m.fine(a); z=hash(tuple(a))
                if z in seen: continue
                seen.add(z); q=(f,dep+1,p+' '+nm,b,D)
                if dep==0 and f<s: first.append((f-s,nm,p))
                if f<best[0]: best=q
                if f<s+6: Q.append(q)
            if best[0]==0: break
    print(s0,'->',best[0],func,src,'n=%d %.0fs'%(n,time.time()-t0),best[2],'| gains',sorted(first)[:6],flush=True)
    if best[0]<s0:
        os.makedirs('local/dt/inlo',exist_ok=True)
        ch='\n'.join(v for h,v in best[4].items() if v!=H[h]); open('local/dt/inlo/%s.c'%func,'w',encoding='utf-8').write('// %d %s\n%s\n\n%s\n'%(best[0],best[2],ch,best[3]))
main(sys.argv[1],sys.argv[2],float(sys.argv[3]) if len(sys.argv)>3 else 120)
