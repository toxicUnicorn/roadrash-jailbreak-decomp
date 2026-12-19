"""lesson.py MAXSCORE [SECONDS] [FUNC...]: transformations that turned stuck drafts into matches, applied to every draft
at every site, with a small beam (rules below + refscan splits + variable merges):
ret   `return a >= b;` <-> `if (a >= b) { return 1; } return 0;`
setb  `v = a >= b;` -> if/else with 1 and 0, `v = 0; if`
tern  `v = c ? a : b;` <-> if/else, default value + if, inverted condition
cst   a constant stored or passed in a loop gets a variable set before the loop
tbl   `p = &T[i];` -> `t = T; p = t + i;`
swap  operands of == and !=, mirrored < >
mul   `* 2^n` <-> `<< n`
typ   type of a local
clamp `v = CLAMP0(a, b);` in steps
naive a local that is assigned once is replaced by its value; also all such locals together
early an assignment moves before the preceding statement
Prints improvements; bodies go to local/dt/ls/FUNC.c"""
import sys,os,re,time,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,mut,vt,refscan
CMP=re.compile(r'(?:[<>=!]=|(?<![<>-])[<>](?![<>=]))')
def top(e,ops):
    """position of the first top-level operator of ops (regex), else None"""
    d=0; i=0
    while i<len(e):
        if e[i] in '([': d+=1
        elif e[i] in ')]': d-=1
        elif d==0:
            m=ops.match(e,i)
            if m: return m
        i+=1
def decl(b,s):
    """adds a declaration after the opening brace of the function"""
    m=re.search(r'^(?=\S)[^\n;]*\)\s*\{\n',b,re.M) if 'static inline' not in b else list(re.finditer(r'^(?=\S)[^\n;]*\)\s*\{\n',b,re.M))[-1]
    return b[:m.end()]+'    '+s+'\n'+b[m.end():]
def neg(c):
    m=top(c,re.compile(r'&&|\|\|'))
    if m: return None
    m=top(c,re.compile(r'==|!=|<=|>=|(?<![<>-])[<>](?![<>=])'))
    if m: return c[:m.start()]+{'==':'!=','!=':'==','<=':'>','>=':'<','<':'>=','>':'<='}[m.group(0)]+c[m.end():]
    return c[1:] if c.startswith('!') else '!(%s)'%c
def rules(b):
    L=lambda m:b.count('\n',0,m.start())
    def rep(m,t): return b[:m.start()]+t+b[m.end():]
    for m in re.finditer(r'^( *)return ([^;]*);$',b,re.M):
        i,e=m.group(1),m.group(2)
        if top(e,CMP) or top(e,re.compile(r'&&|\|\|')) or e.startswith('!'):
            if not top(e,re.compile(r'\?')): yield 'ret%d'%L(m),rep(m,'%sif (%s) {\n%s    return 1;\n%s}\n%sreturn 0;'%(i,e,i,i,i))
        q=top(e,re.compile(r' \? ')); 
        if q:
            c=top(e[q.end():],re.compile(r' : '))
            if c: x=e[q.end():q.end()+c.start()]; y=e[q.end()+c.end():]; yield 'rett%d'%L(m),rep(m,'%sif (%s) {\n%s    return %s;\n%s}\n%sreturn %s;'%(i,e[:q.start()],i,x,i,i,y))
    for m in re.finditer(r'^( *)if \(([^{}\n]*)\) \{\n\s*return ([^;{}]*);\n\s*\}\n\s*return ([^;{}]*);$',b,re.M):
        i,c,x,y=m.groups()
        yield 'retq%d'%L(m),rep(m,'%sreturn %s;'%(i,c) if (x,y)==('1','0') else '%sreturn %s ? %s : %s;'%(i,c,x,y))
        n=neg(c)
        if n: yield 'reti%d'%L(m),rep(m,'%sif (%s) {\n%s    return %s;\n%s}\n%sreturn %s;'%(i,n,i,y,i,i,x))
    for m in re.finditer(r'^( *)([\w>.\[\]-]+) = ([^;{}]*);$',b,re.M):
        i,v,e=m.groups(); q=top(e,re.compile(r' \? '))
        if q:
            c=top(e[q.end():],re.compile(r' : '))
            if not c: continue
            C,x,y=e[:q.start()],e[q.end():q.end()+c.start()],e[q.end()+c.end():]; F='%sif (%s) {\n%s    %s = %s;\n%s} else {\n%s    %s = %s;\n%s}'
            yield 'ternif%d'%L(m),rep(m,F%(i,C,i,v,x,i,i,v,y,i)); n=neg(C)
            if n: yield 'ternni%d'%L(m),rep(m,F%(i,n,i,v,y,i,i,v,x,i)); yield 'ternsw%d'%L(m),rep(m,'%s%s = %s ? %s : %s;'%(i,v,n,y,x))
            if re.fullmatch(r'\w+',v) and not re.search(r'\b%s\b'%v,C):
                yield 'terndef%d'%L(m),rep(m,'%s%s = %s;\n%sif (%s) {\n%s    %s = %s;\n%s}'%(i,v,y,i,C,i,v,x,i))
                if n: yield 'terndefn%d'%L(m),rep(m,'%s%s = %s;\n%sif (%s) {\n%s    %s = %s;\n%s}'%(i,v,x,i,n,i,v,y,i))
        elif top(e,CMP) and re.fullmatch(r'\w+',v):
            yield 'setb%d'%L(m),rep(m,'%sif (%s) {\n%s    %s = 1;\n%s} else {\n%s    %s = 0;\n%s}'%(i,e,i,v,i,i,v,i))
            if not re.search(r'\b%s\b'%v,e): yield 'setz%d'%L(m),rep(m,'%s%s = 0;\n%sif (%s) {\n%s    %s = 1;\n%s}'%(i,v,i,e,i,v,i))
        q=re.fullmatch(r'&(\w+)\[([^\[\]]*)\]',e)
        if q and re.fullmatch(r'\w+',v):
            d=re.search(r'^    ((?:\w+[ *]+)+?)%s(?: = [^;]*)?;'%v,b,re.M)
            if d: yield 'tbl%d'%L(m),decl(rep(m,'%stb_ = %s;\n%s%s = tb_ + %s;'%(i,q.group(1),i,v,q.group(2) if re.fullmatch(r'\w+',q.group(2)) else '(%s)'%q.group(2))),d.group(1)+'tb_;'); yield 'tblv%d'%L(m),rep(m,'%s%s = %s;\n%s%s += %s;'%(i,v,q.group(1),i,v,q.group(2)))
        q=re.fullmatch(r'CLAMP0\((.*), ([^,()]*)\)',e)
        if q and re.fullmatch(r'\w+',v) and '(' not in q.group(1):
            a,h=q.groups(); s='{i}cl_ = {a};\n' if a!='cl_' else ''
            for k,(t) in enumerate(['{i}{v} = cl_ >> 31;\n{i}{v} = ~{v};\n{i}{v} &= cl_;\n{i}cl_ = {h} - cl_;\n{i}{v} += (cl_ >> 31) & cl_;','{i}{v} = ~(cl_ >> 31) & cl_;\n{i}cl_ = {h} - cl_;\n{i}{v} += (cl_ >> 31) & cl_;']): yield 'clamp%d_%d'%(k,L(m)),decl(rep(m,(s+t).format(i=i,v=v,a=a,h=h)),'s32 cl_;')
        p=b[:m.start()].rsplit('\n',2)
        if len(p)==3 and p[1].endswith(';') and not re.search(r'\b(return|goto|break|continue)\b',p[1]) and not re.match(r'\s*(?:\w+[ *]+)+\w+(?: = [^;]*)?;$',p[1]) and re.fullmatch(r'\w+',v) and not re.search(r'\b%s\b'%v,p[1]):
            w=re.match(r'\s*(\w+) [^=;]?=',p[1])
            if not(w and re.search(r'\b%s\b'%w.group(1),e)): yield 'early%d'%L(m),p[0]+'\n'+m.group(0)+'\n'+p[1]+b[m.end():]
    for m in re.finditer(r'^( *)if \(([^{}\n]*)\) \{\n\s*(\w+) = ([^;{}]*);\n\s*\} else \{\n\s*\3 = ([^;{}]*);\n\s*\}$',b,re.M):
        i,c,v,x,y=m.groups(); yield 'iftern%d'%L(m),rep(m,'%s%s = %s ? %s : %s;'%(i,v,c,x,y))
    for m in re.finditer(r'^( *)(?:for|while|do)\b[^\n]*\{\n',b,re.M):
        i=m.group(1); e=b.find('\n%s}'%i,m.end())
        if e<0: continue
        body=b[m.end():e]
        for k in sorted(set(re.findall(r'(?: = |, |\()(-?(?:0x[0-9A-F]+|[0-9]+))(?=[;,)])',body)))[:12]:
            t=re.sub(r'(?<= = )%s(?=;)|(?<=, )%s(?=[,)])|(?<=\w\()%s(?=[,)])'%((re.escape(k),)*3),'cn_',body)
            if t!=body:
                for ty in('s32','u8') if ' = ' in t else ('s32',): yield 'cst%s%d:%s'%(ty,L(m),k),decl(b[:m.start()]+i+'cn_ = %s;\n'%k+m.group(0)+t+b[e:],ty+' cn_;')
    for m in re.finditer(r'(?<=[(&| ])([\w>.\[\]&()-]+(?: & \w+)?) (==|!=|<|>|<=|>=) ([\w>.\[\]-]+)(?=\)| &&| \|\|)',b):
        x,o,y=m.groups()
        if x.count('(')!=x.count(')') or x.count('[')!=x.count(']') or y.count('[')!=y.count(']'): continue
        yield 'swap%d'%L(m),rep(m,'%s %s %s'%(y if '&' not in y else '(%s)'%y,{'<':'>','>':'<','<=':'>=','>=':'<='}.get(o,o),x if '&' not in x else '(%s)'%x))
    for m in re.finditer(r'([\w>.\[\]-]+|\)) (<<|\*) (0x[0-9A-F]+|\d+)\b',b):
        if m.group(1)==')': continue
        k=int(m.group(3),0)
        if m.group(2)=='<<' and k<16: yield 'mul%d'%L(m),rep(m,'%s * %d'%(m.group(1),1<<k))
        elif m.group(2)=='*' and k and k&(k-1)==0: yield 'shl%d'%L(m),rep(m,'(%s << %d)'%(m.group(1),k.bit_length()-1))
    for m in re.finditer(r'^    (s32|u32|s16|u16|u8|s8) (\w+)(?= = |;)',b,re.M):
        for t in ('s32','u32','s16','u16','u8'):
            if t!=m.group(1): yield 'typ%s:%s'%(t,m.group(2)),rep(m,'    %s %s'%(t,m.group(2)))
def naive(b):
    """[(name, body without the local)] for every local assigned exactly once"""
    out=[]
    for d in re.finditer(r'^ +(?:(?:const|struct|volatile) )?(?:\w+[ *]+)+?(\w+)(?: = ([^;{}]*))?;\n',b,re.M):
        v=d.group(1); w=re.compile(r'(?<![\w.])(?<!->)%s\b'%v); t=b[:d.start()]+b[d.end():]; e=d.group(2)
        if re.match(r' *(return|goto)\b',d.group(0)) or re.search(r'&%s\b|%s(\+\+|--)|(\+\+|--)%s\b'%(v,v,v),t): continue
        A=list(re.finditer(r'^ +%s = ([^;{}]*);\n'%v,t,re.M))
        if re.search(r'(?<![\w.>])%s [^=<>! ]*=(?!=)'%v,t) and len(re.findall(r'(?<![\w.>])%s [^=<>! ]*=(?!=)'%v,t))!=(0 if e else 1): continue
        if e is None:
            if len(A)!=1: continue
            e=A[0].group(1); t=t[:A[0].start()]+t[A[0].end():]
        n=len(w.findall(t))
        if not n or (re.search(r'\w\(',re.sub(r'\b(?:CLAMP0|MAX|MIN|ABS)\(','',e)) and n>1): continue
        x=e if re.fullmatch(r'[\w.>\[\]-]+',e) else '(%s)'%e
        out.append((v,w.sub(lambda m:x,t)))
    return out
def naives(b):
    q=naive(b)
    for v,t in q: yield 'nv:'+v,t
    c=b; h=''
    while True:
        q=naive(c)
        if not q or len(h)>400: break
        h+=q[0][0]+','; c=q[0][1]
    if h: yield 'nvall',c
def one(a):
    f,src,secs=a; out=[]; t0=time.time()
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('keep','bo','rs','ps','ls'):
            for p in ('local/dt/%s/%s.c'%(d,f),'local/dt/%s/%s.src.c'%(d,f)):
                if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        seeds=[(n,'\n'.join(l for l in b.split('\n') if not l.startswith('//'))) for n,b in seeds]
        r=m.rate([b for _,b in seeds]); seeds=sorted(((q[0],n,b) for q,(n,b) in zip(r,seeds)),key=lambda z:z[0]); b0=seeds[0][0]; cur=[(q,n,b) for q,n,b in seeds[:3]]+[(m.rate([t])[0][0],n+' '+k,t) for q,n,b in seeds[:2] for k,t in naives(b) if k=='nvall']; best=b0; seen=set()
        for dep in range(12):
            vs=[]
            for q,h,c in cur:
                for g in (naives(c),rules(c),refscan.splits(c),((k,t) for k,t in mut.mutations(c) if k.startswith('merge'))):
                    for k,t in g:
                        if t not in seen: seen.add(t); vs.append((h+' '+k,t))
            if not vs or time.time()-t0>secs: break
            o=[]; 
            for z in range(0,len(vs),400):
                w=vs[z:z+400]; o+=[(q[0],h,t,q[1]) for q,(h,t) in zip(m.rate([t for _,t in w]),w)]
                if time.time()-t0>secs: break
            o=sorted(o+[(q,h,t,b'') for q,h,t in cur],key=lambda z:z[0]); cur=[]; hs=set()
            for q,h,t,x in o:
                if x in hs and x: continue
                hs.add(x); cur.append((q,h,t))
                if len(cur)>=5: break
            if cur[0][0]<best:
                best=cur[0][0]; os.makedirs('local/dt/ls',exist_ok=True); open('local/dt/ls/%s.c'%f,'w',encoding='utf-8').write('// %d %s\n'%cur[0][:2]+cur[0][2])
            if best==0: break
        out.append((b0,best,f,cur[0][1]))
    except Exception as e: out.append((10**6,10**6,f,repr(e)[:150]))
    return out
if __name__=='__main__':
    L=[l.split() for l in open('local/rank_now.txt')]; mx=int(sys.argv[1]); s=int(sys.argv[2]) if len(sys.argv)>2 else 120; F=sys.argv[3:]
    with mp.Pool(16) as p:
        for r in p.imap_unordered(one,[(l[2],l[3],s) for l in L if int(l[0])<=mx and (not F or l[2] in F)],chunksize=1):
            for q in r: print(*q,flush=True)
