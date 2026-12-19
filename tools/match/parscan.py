"""parscan.py [MAXSCORE]: drafts that copy a parameter into a local (`T* v = (T*)p;`): uses the parameter itself.
GCC doubles the live length of parameters (REG_EQUIV), so the copy has twice the priority in global-alloc.
Tries every copy alone and all together; improvements go to local/dt/ps/FUNC.SEED.c"""
import sys,os,re,itertools,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,vt
def drop(b,f):
    """[(name, body without the copy v = p)]: the parameter takes the type and the name of the local"""
    m=re.search(r'^[\w \t*]+\b'+f+r'\(([^)]*)\)\s*\{',b,re.M); out=[]
    if not m: return out
    for p in re.findall(r'(\w+)\s*(?:,|$)',m.group(1)):
        for c in re.finditer(r'^ +((?:\w+[ *]+)+?)(\w+) = (?:\(([^()]*)\))?%s;\n'%p,b[m.end():],re.M):
            ty,v=c.group(1),c.group(2); t=b[m.end():m.end()+c.start()]+b[m.end()+c.end():]
            if re.search(r'\b%s\b'%p,t): continue
            h=re.sub(r'(?:\w+[ *]+)+?\b%s\b(?=\s*[,)]|$)'%p,ty+v,m.group(0)[:m.group(0).rindex(')')+1]+' {',count=1)
            out.append((v+'<-'+p,b[:m.start()]+h+t))
        for c in re.finditer(r'^ +(\w+) = (?:\(([^()]*)\))?%s;\n'%p,b[m.end():],re.M):
            v=c.group(1); t=b[m.end():m.end()+c.start()]+b[m.end()+c.end():]; d=re.search(r'^    ((?:\w+[ *]+)+?)%s;\n'%v,t,re.M)
            if re.search(r'\b%s\b'%p,t) or not d or len(re.findall(r'\b%s = '%v,t)): continue
            t=t[:d.start()]+t[d.end():]; h=re.sub(r'(?:\w+[ *]+)+?\b%s\b(?=\s*[,)]|$)'%p,d.group(1)+v,m.group(0)[:m.group(0).rindex(')')+1]+' {',count=1)
            out.append((v+'<-'+p,b[:m.start()]+h+t))
    return out
def one(a):
    f,src=a; out=[]
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('keep','bo','rs'):
            for p in ('local/dt/%s/%s.c'%(d,f),'local/dt/%s/%s.src.c'%(d,f)):
                if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        for nm,b in seeds:
            b='\n'.join(l for l in b.split('\n') if not l.startswith('//')); vs=[('',b)]+drop(b,f)
            c=b; h=''
            while True:
                q=drop(c,f)
                if not q: break
                h+=q[0][0]+' '; c=q[0][1]
            if h: vs.append((h,c))
            if len(vs)<2: continue
            r=[m.fine(q) for q in m.scores([t for _,t in vs])]; k=min(range(1,len(vs)),key=lambda i:r[i])
            out.append((r[0],r[k],f,nm,vs[k][0]))
            if r[k]<r[0]: os.makedirs('local/dt/ps',exist_ok=True); open('local/dt/ps/%s.%s.c'%(f,nm),'w',encoding='utf-8').write('// %d %s\n'%(r[k],vs[k][0])+vs[k][1])
    except Exception as e: out.append((10**6,10**6,f,'ERR',repr(e)[:120]))
    return out
if __name__=='__main__':
    mx=int(sys.argv[1]) if len(sys.argv)>1 else 10**9; L=[l.split() for l in open('local/rank_now.txt')]
    with mp.Pool(16) as p:
        for r in p.imap_unordered(one,[(l[2],l[3]) for l in L if int(l[0])<=mx]):
            for q in r: print(*q,flush=True)
