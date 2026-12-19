"""tmpscan.py MAXSCORE [SECONDS] [FUNC...]: temporaries that combine removes again. `n = F(); p += n;` gives the same
instructions as `p += F();`, but the reference count of n stays as it was before combine, so n gets a higher priority in
global-alloc. Takes a subexpression (call, load, operand) out of a statement into an EXISTING local variable (or a new
one), in one place or in all similar places at once, beam of depth 3. Prints improvements; bodies go to
local/dt/ts/FUNC.c"""
import sys,os,re,time,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,mut,vt
ST=re.compile(r'^( +)([^\n;{}]*;)$',re.M)
DECL=re.compile(r'^    ((?:unsigned |struct )?[A-Za-z]\w*(?: ?\*)*(?: ?P32)?) ?(\w+);',re.M)
def close(t,i):
    d=0
    while i<len(t):
        if t[i] in '([': d+=1
        elif t[i] in ')]':
            d-=1
            if not d: return i+1
        i+=1
    return -1
def subs(e):
    """rvalue subexpressions of a statement: calls, parenthesised groups, loads (a->b, a[i].c), operands of + - & |"""
    r=set(); m=re.match(r'([^=;]*?[^=!<>;])(\+|-|\||&|\^|\*|<<|>>)?=(?!=)\s*',e); st=m.end() if m else 0; s=e[st:].rstrip(';')
    if not m and re.match(r'(return|goto|break|continue)\b',e): st=0; s=e.rstrip(';')
    for q in re.finditer(r'[A-Za-z_]\w*',s):
        i=q.end()
        while i<len(s):
            if s[i] in '([': 
                i=close(s,i)
                if i<0: break
            elif s[i]=='.' or s.startswith('->',i): i+=re.match(r'(?:\.|->)\w*',s[i:]).end()
            else: break
        if i>0 and i>q.end(): r.add(s[q.start():i])
    for i,c in enumerate(s):
        if c=='(':
            j=close(s,i)
            if j>0 and re.search(r' [-+*&|^]|<<|>>',s[i:j]): r.add(s[i:j])
    if m:
        for x in re.split(r' (?:[-+|&^]|<<|>>) (?![^(\[]*[)\]])',s): 
            if x.count('(')==x.count(')') and not re.fullmatch(r'-?\w+',x.strip()): r.add(x.strip())
        if m.group(2): r.add(s)
    return st,[x for x in r if x and x.count('(')==x.count(')') and not re.match(r'(return|sizeof|s32|u32|u8|s16|u16|s8)\b',x) and x!=s or (m and m.group(2) and x==s)]
def muts(b):
    D=[(m.group(1),m.group(2)) for m in DECL.finditer(b)]; V=[v for t,v in D if re.fullmatch(r'(s32|u32|int|s16|u16|u8|s8)',t)]; P=[v for t,v in D if t.endswith(('*','P32'))]
    G={}; h=b.index('{')
    for m in ST.finditer(b,h):
        if DECL.match(m.group(0)): continue
        pr=b[:m.start()].rstrip()
        if not pr.endswith((';','{','}')): continue
        st,S=subs(m.group(2))
        for x in S: G.setdefault((re.sub(r'\d+','#',m.group(2)),re.sub(r'\d+','#',x)),[]).append((m,st,x))
        for x in S: G.setdefault(('@'+str(m.start()),x),[]).append((m,st,x))
        if 'Str' or 1:
            for x in S:
                c=re.match(r'(\w+)\(',x)
                if c: G.setdefault(('call',c.group(1)),[]).append((m,st,x))
    seen=set()
    for (k1,k2),L in G.items():
        for v in V+P+['tmpN']:
            o=b; n=0
            for m,st,x in reversed(L):
                t=m.group(2); body=t[st:]
                if re.search(r'\b%s\b'%v,body.replace(x,'',1)) : continue
                if re.match(r'%s\b'%v,t) and st and not re.match(r'\w+ [-+|&^*]=',t) and body.rstrip(';')==x: continue
                new=m.group(1)+'%s = %s;\n'%(v,x)+m.group(1)+t[:st]+body.replace(x,v,1); o=o[:m.start()]+new+o[m.end():]; n+=1
            if n and o not in seen:
                seen.add(o)
                if v=='tmpN':
                    i=o.index('{')+2; o=o[:i]+'    s32 tmpN%d;\n'%(b.count('tmpN')+1)+o[i:].replace('tmpN = ','tmpN%d = '%(b.count('tmpN')+1)); o=re.sub(r'\btmpN\b','tmpN%d'%(b.count('tmpN')+1),o)
                yield 'tmp:%s=%s*%d'%(v,k2[:24].replace(' ',''),n),o
def one(a):
    f,src,secs=a; out=[]; t0=time.time()
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('keep','bo','rs','ps','as','cur'):
            for p in('local/dt/%s/%s.c'%(d,f),'local/dt/%s/%s.src.c'%(d,f)):
                if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        seeds=[(n,mut.clean('\n'.join(l for l in b.split('\n') if not l.startswith('//')))) for n,b in seeds]
        r=m.rate([b for _,b in seeds]); q=sorted([(z[0],n,b) for z,(n,b) in zip(r,seeds)],key=lambda z:z[0])[:3]; b0=q[0][0]; best=q[0]; cur=q; seen=set()
        for dep in range(3):
            vs=[]
            for _,h,c in cur:
                for k,t in muts(c):
                    if t not in seen: seen.add(t); vs.append((h+' '+k,t))
            nx=[]
            for i in range(0,len(vs),60):
                if time.time()-t0>secs: break
                w=vs[i:i+60]; nx+=[(z[0],h,t) for z,(h,t) in zip(m.rate([t for _,t in w]),w)]
            if not nx: break
            nx.sort(key=lambda z:z[0]); cur=nx[:6]
            if nx[0][0]<best[0]: best=nx[0]
            if best[0]==0 or time.time()-t0>secs: break
        if best[0]<b0: os.makedirs('local/dt/ts',exist_ok=True); open('local/dt/ts/%s.c'%f,'w',encoding='utf-8').write('// %d %s\n%s'%best)
        out.append((b0,best[0],f,best[1] if best[0]<b0 else '-',len(seen)))
    except Exception as e: out.append((10**6,10**6,f,'ERR',repr(e)[:160]))
    return out
if __name__=='__main__':
    L=[l.split() for l in open('local/rank_now.txt')]; mx=int(sys.argv[1]); s=int(sys.argv[2]) if len(sys.argv)>2 else 60; F=sys.argv[3:]
    with mp.Pool(14) as p:
        for r in p.imap_unordered(one,[(l[2],l[3],s) for l in L if (l[2] in F if F else int(l[0])<=mx)]):
            for q in r: print(*q,flush=True)
