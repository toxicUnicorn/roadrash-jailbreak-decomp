"""varmerge.py BODY FUNC OUT [ROUNDS] [x=y ...] [-name ...] (x=y: merge first, -name: leave alone): hoists block-scoped scalars under unique names, then greedily tries every pair of
local scalars as one variable (a is b) and keeps the merge that lowers the score most.
A merge that changes the meaning can win by accident, so every accepted pair must be checked by hand.
Піднімає скаляри з внутрішніх блоків під унікальними іменами, далі жадібно пробує кожну пару локальних скалярів як
одну змінну. Злиття, що змінює зміст, може виграти випадково, тож кожну прийняту пару треба перевірити вручну."""
import sys,os,re,time,random,multiprocessing as mp
sys.path[:0]=['tools/match','tools']; import mini
DECL=re.compile(r'^(\s+)((?:s|u)(?:8|16|32)|u8\*|s32\*|s16\*)\s+(\w+)( = [^;\n]*)?;',re.M)
def hoist(b):
    """rename scalars declared in inner blocks: the scope runs to the closing brace of the block"""
    h=b.index('{')+1; n=0; hoisted=[]
    pos=h
    while True:
        m=DECL.search(b,pos)
        if not m: break
        d=b.count('{',0,m.start())-b.count('}',0,m.start())
        if d<=1: pos=m.end(); continue
        q=m.end(); k=1
        while k and q<len(b): k+= (b[q]=='{')-(b[q]=='}'); q+=1
        n+=1; new='%s_%d'%(m[3],n); s=re.sub(r'(?<![\w.>])%s\b'%m[3],new,b[m.end():q])
        ini=m[1]+new+m[4]+';' if m[4] else ''
        b=b[:m.start()]+ini+s+b[q:]; hoisted.append((m[2],new)); pos=m.start()+len(ini)
    b=b[:h]+''.join('\n    %s %s;'%x for x in hoisted)+b[h:]
    return b
def names(b):
    h=b.index('{'); e=b.index('\n\n',h); return [(m[2],m[3]) for m in DECL.finditer(b[h:e]) if not m[4]]
def merge(b,x,y): return re.sub(r'\b%s\b'%x,y,re.sub(r'\n\s+[\w*]+ %s;'%x,'',b,count=1))
def _one(c): return [(10**9,)+k if a is None else (m.fine(a),)+k for k,a in zip([k for k,_ in c],m.asm([v for _,v in c]))]
def main():
    global m
    B,F,O=sys.argv[1:4]; R=int(sys.argv[4]) if len(sys.argv)>4 else 3
    S={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[F]; m=mini.Mini(S,F)
    t=open(B,encoding='utf-8').read(); i=re.search(r'^[^\n#/]*\b%s\('%F,t,re.M).start(); pre,b=t[:i],hoist(t[i:]); m.prep(); path=[]
    base=_one([((),pre+b)])[0][0]; print('hoisted body',base,'variables',len(names(b)),flush=True)
    for a in sys.argv[5:]:
        if '=' in a: b=merge(b,*a.split('=')); path.append(a)
    no={a[1:] for a in sys.argv[5:] if a[0]=='-'}; base=_one([((),pre+b)])[0][0]; open(O,'w',encoding='utf-8').write(pre+b)
    END=time.time()+float(os.environ.get('SECS') or 1e9)
    for r in range(R):
        if time.time()>END: break
        N=[x for x in names(b) if x[1] not in no]; L=[((x,y),pre+merge(b,x,y)) for tx,x in N for ty,y in N if x!=y and ('*' in tx)==('*' in ty)]
        if not L: print('no pairs left'); break
        C=[L[k:k+6] for k in range(0,len(L),6)]
        with mp.get_context('fork').Pool(int(os.environ.get('PROCS') or os.cpu_count())) as p:
            res=[]; random.Random(r).shuffle(C)
            for x in p.imap_unordered(_one,C):
                res+=x
                if time.time()>END: break   # SECS: stop in the middle of a round, keep the best pair so far
            p.terminate(); res.sort()
        if not res: break
        print('round',r+1,' | '.join('%d %s=%s'%x for x in res[:8]),flush=True)
        if res[0][0]>=base: break
        base,x,y=res[0]; b=merge(b,x,y); path.append(x+'='+y); open(O,'w',encoding='utf-8').write(pre+b)
    print('path',' '.join(path),'score',base)
if __name__=='__main__': main()
