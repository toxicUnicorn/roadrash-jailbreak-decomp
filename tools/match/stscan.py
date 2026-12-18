"""stscan.py: casts *(T*)(p + off) -> struct field access, all at once / per base / per base+type, for every draft"""
import sys,re,os; sys.path[:0]=['tools/match','tools']; import mini; from mut import clean; from tail_try import nopc
from multiprocessing import Pool
P=re.compile(r'\*\((\w+)((?: P32)?\*(?: P32)?\*?)\)\(\(?(?:\(u8\*\))?(\w+)\)? \+ (0x[0-9A-Fa-f]+|\d+)\)')
def conv(b,sel):
    def f(m):
        T,s,base,off=m.groups(); n=int(off,0); ptr=s[:-1] if s.endswith('*') else s
        if not sel(m): return m.group(0)
        pad='u8 p_[%d]; '%n if n else ''
        return '((struct { %s%s%s v_; }*)%s)->v_'%(pad,T,ptr,base)
    return P.sub(f,b)
def job(l):
    sc,n,f,src=l.split(); r=[]
    try:
        m=mini.Mini(src,f); S=[('draft',clean(nopc(m.draft)))]
        for p in ('local/dt/bo/%s.c'%f,):
            if os.path.exists(p): S.append(('bo',clean(re.sub(r'^//.*\n','',open(p,encoding='utf-8').read())).strip('\n')))
        V=[]
        for nm,b in S:
            V.append((nm,b)); ms=list(P.finditer(b))
            if not ms: continue
            V.append((nm+' all',conv(b,lambda m:1)))
            for base in sorted(set(m.group(3) for m in ms)):
                V.append((nm+' '+base,conv(b,lambda m:m.group(3)==base)))
                for T in sorted(set(m.group(1)+m.group(2) for m in ms if m.group(3)==base)): V.append((nm+' '+base+':'+T,conv(b,lambda m:m.group(3)==base and m.group(1)+m.group(2)==T)))
                for o in sorted(set(m.group(4) for m in ms if m.group(3)==base))[:60]: V.append((nm+' '+base+'+'+o,conv(b,lambda m:m.group(3)==base and m.group(4)==o)))
        A=m.scores([v for _,v in V],12)
        base={nm:m.fine(a) for (nm,_),a in zip(V,A) if ' ' not in nm}
        res=sorted((m.fine(a),nm) for (nm,_),a in zip(V,A)); b0=min(base.values())
        return '%s base %s best %s %s'%(f,base,res[0][0]-b0,[x for x in res[:4]]) if res[0][0]<b0 else '- '+f
    except Exception as e: return 'ERR %s %s'%(f,str(e)[:80])
if __name__=='__main__':
    L=[l for l in open('local/rank_now.txt') if not sys.argv[1:] or l.split()[2] in sys.argv[1:]]
    with Pool(16) as p:
        for r in p.imap_unordered(job,L):
            if not r.startswith('-'): print(r,flush=True)
