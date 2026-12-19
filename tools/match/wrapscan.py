"""wrapscan.py OUT MAXROWS ROUNDS [FUNC...]: which statements stood inside a do { } while (0) macro? Code in a loop body
has loop_depth + 1, so its register references weigh more in local-alloc and global-alloc, and the loop notes stop CSE
and the scheduler: a draft can differ only by registers just because a macro was expanded by hand. Wraps every run of
neighboring statements of one block into do { } while (0), keeps the best ones for the next round and prints the
improvements; bodies go to local/dt/ws/FUNC.c. A hit must become a macro with a name (or an inline loop), not a bare loop.
Які оператори стояли в макросі do { } while (0)? Код у тілі циклу має більшу вагу регістрів, а межі циклу спиняють CSE
й планувальник. Загортає кожну групу сусідніх операторів одного блоку й друкує поліпшення."""
import sys,os,re,multiprocessing as mp; sys.path[:0]=['local/dt','tools/match','tools']
import mini,mut,ks
DE=re.compile(r'^\s*(?:const |register |static |extern |volatile )*(?:struct \w+|[A-Z]\w*|[su](?:8|16|32)|char|void|int|__typeof__\(.*?\))\s*\**\s*(?:P32 )?\(?\**\w+[^=(]*(= .*)?;')
def units(L,a,b):
    """statements of the lines a..b of one block: [(first, last)]"""
    U=[]; i=a
    while i<b:
        if not L[i].strip() or re.match(r'\s*(\w+:|case .*:|default:)\s*$',L[i]): U.append(None); i+=1; continue
        j=i; d=p=0
        while j<b:
            t=re.sub(r"'.'|\"[^\"]*\"",'',L[j]); d+=t.count('{')-t.count('}'); p+=t.count('(')-t.count(')')
            if d==0 and p==0 and re.search(r'[;}]\s*(//.*)?$',t):
                n=j+1
                while n<b and not L[n].strip(): n+=1
                if not(n<b and re.match(r'\s*else\b',L[n])): break
            j+=1
        U.append((i,min(j,b-1))); i=j+1
    return U
def spans(L,a,b,mx=14):
    U=units(L,a,b); R=[]
    for x in range(len(U)):
        if U[x] is None or DE.match(L[U[x][0]]): continue
        for y in range(x,min(len(U),x+mx)):
            if U[y] is None or DE.match(L[U[y][0]]): break
            t='\n'.join(L[U[x][0]:U[y][1]+1])
            if re.search(r'\b(break|continue);',t): continue
            R.append((U[x][0],U[y][1]))
    for u in U:
        if u and u[1]>u[0]:
            s=None; d=0
            for k in range(u[0],u[1]+1):
                t=re.sub(r"'.'|\"[^\"]*\"",'',L[k]); o=t.count('{'); c=t.count('}')
                if c and d==1 and s is not None and k>s: R+=spans(L,s,k,mx); s=None
                d+=o-c
                if o and d==1: s=k+1
    return R
def base(f,s):
    B=[]
    for d in ('src','bo','ts','out','keep','cur','ws'):
        p='local/dt/%s/%s.c'%(d,f); m=mini.Mini(s,f)
        if d=='src': x=m.draft
        elif os.path.exists(p): x=open(p,encoding='utf-8').read()
        else: continue
        x=mut.clean(re.sub(r'^//.*\n','',x)).strip('\n'); q=m.asm([x])[0]
        if q is not None: B.append((len(ks.rows(q,m.t)),m.fine(q),x))
    return min(B) if B else None
def jobs(f,x):
    L=x.split('\n'); st=[i for i,l in enumerate(L) if re.search(r'\b%s\('%f,l) and not l.rstrip().endswith(';')][0]
    while not L[st].rstrip().endswith('{'): st+=1
    en=max(i for i,l in enumerate(L) if l.startswith('}')); return [(i,j) for i,j in dict.fromkeys(spans(L,st+1,en))]
def run(a):
    f,s,x,J=a; m=mini.Mini(s,f); L=x.split('\n'); V=['\n'.join(L[:i]+['do {']+L[i:j+1]+['} while (0);']+L[j+1:]) for i,j in J]; R=[]
    try: A=m.asm(V)
    except Exception: return f,[]
    for (i,j),v,q in zip(J,V,A):
        if q is not None: R.append((len(ks.rows(q,m.t)),m.fine(q),'%d-%d %s'%(i,j,L[i].strip()[:50]),v))
    return f,R
if __name__=='__main__':
    mx=int(sys.argv[2]); rounds=int(sys.argv[3]); W=sys.argv[4:]; os.makedirs('local/dt/ws',exist_ok=True)
    J=[l.split()[2:4] for l in open('local/rank_now.txt')]
    J=[(f,s) for f,s in J if (not W or f in W) and (W or re.search(r'INCLUDE_ASM\("[^"]*", %s\);'%f,open(s,encoding='utf-8').read()))]
    o=open(sys.argv[1],'a',encoding='utf-8')
    with mp.get_context('fork').Pool(24) as p:
        BB=dict(zip([f for f,_ in J],p.starmap(base,J))); S=dict(J)
        F=sorted((f for f in BB if BB[f] and BB[f][0]<=mx),key=lambda f:BB[f][:2])
        for f in F:
            b=BB[f]; Q=[(b[0],b[1],'',b[2])]; top=Q[0]
            for r in range(rounds):
                T=[]
                for w,n,tag,x in Q:
                    D=jobs(f,x); T+=[((f,S[f],x,D[k:k+8]),tag) for k in range(0,len(D),8)]
                G=[]
                for (_,R),(a,tag) in zip(p.map(run,[t[0] for t in T],1),T): G+=[(u,v,(tag+' + ' if tag else '')+z,y) for u,v,z,y in R]
                G.sort(key=lambda z:z[:3]); Q=[]; seen=set()
                for g in G:
                    if g[:2] in seen: continue
                    seen.add(g[:2]); Q.append(g)
                    if len(Q)==4: break
                if not Q: break
                if Q[0][:2]<top[:2] or Q[0][1]<top[1]: top=min(Q,key=lambda z:(z[1],z[0]))
                if top[0]==0 and top[1]==0: break
            print(f,b[0],b[1],'->',top[0],top[1],top[2],file=o,flush=True)
            if top[2]: open('local/dt/ws/%s.c'%f,'w',encoding='utf-8',newline='\n').write(top[3])
