"""barrier.py OUT [FUNC...]: where does the original have a scheduling barrier? Inserts an empty do { } while (0) (its
loop notes stop sched1) before every statement of the best body of each unmatched function and reports the places that
lower the structural score. A hit means a macro with do { } while (0), or a loop that the draft does not have.
Бар'єр планувальника: де вставка порожнього циклу зменшує структурну різницю. Влучання означає макрос або цикл."""
import sys,os,re,multiprocessing as mp; sys.path[:0]=['local/dt','tools/match','tools']
import mini,mut,ks
ST=re.compile(r'^\s*(?:[\w*(][^{}]*;|(?:if|for|while|do|switch)\b.*\{|\*.*;)\s*$')
DE=re.compile(r'^\s*(?:const |register |static |extern )*(?:struct \w+|[A-Z]\w*|[su](?:8|16|32)|char|void|int)\s*\**\s*(?:P32 )?\w+[^=(]*(= [^;]*)?;\s*$')
def one(a):
    f,s=a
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
        b=min(B); L=b[2].split('\n'); st=next(i for i,l in enumerate(L) if re.search(r'\b%s\('%f,l)); V=[];T=[]
        for i in range(st+1,len(L)):
            if ST.match(L[i]) and not DE.match(L[i]) or L[i]=='}':
                V.append('\n'.join(L[:i]+['do { } while (0);']+L[i:])); T.append((i,L[i].strip()))
        R=[]
        for k in range(0,len(V),16):
            for t,q in zip(T[k:k+16],m.asm(V[k:k+16])):
                if q is not None: R.append((len(ks.rows(q,m.t)),m.fine(q))+t)
        R.sort(); return f,(b[0],b[1],[r for r in R if r[0]<b[0] or r[0]==b[0] and r[1]<b[1]][:4])
    except Exception as e: return f,repr(e)[:80]
if __name__=='__main__':
    J=[l.split()[2:4] for l in open('local/rank_now.txt')]; W=sys.argv[2:]
    J=[(f,s) for f,s in J if (not W or f in W) and (W or re.search(r'INCLUDE_ASM\("[^"]*", %s\);'%f,open(s,encoding='utf-8').read()))]
    o=open(sys.argv[1],'w',encoding='utf-8')
    with mp.get_context('fork').Pool(24) as p:
        for f,r in p.imap_unordered(one,J):
            if r is None or isinstance(r,str): print(f,r,file=o,flush=True); continue
            print(f,r[0],r[1],'->',' | '.join('%d %d @%d %s'%x for x in r[2]),file=o,flush=True)
