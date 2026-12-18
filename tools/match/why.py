"""why.py [FUNC [BODY]]: names the likely cause of the mismatches of a draft (all drafts without arguments), first one first"""
import sys,os,re,difflib,collections; sys.path[:0]=['tools','tools/match']; import vt,mini
SIGN={('lh','lhu'),('lb','lbu'),('slt','sltu'),('slti','sltiu'),('sra','srl'),('srav','srlv'),('div','divu'),('mult','multu')}
REG=re.compile(r'\$\d+')
def op(x): return x.split(' ')[0]
def shape(x): return REG.sub('R',mini.strip(x)) if '$29' not in x else REG.sub('R',re.sub(r'-?\d+\(\$29\)','S',mini.strip(x)))
def causes(o,T):
    ka=[mini.key(x) for x in o]; kb=[mini.key(x) for x in T]; ev=[]; D=[];I=[]; rm=collections.Counter()
    for t,a1,a2,b1,b2 in difflib.SequenceMatcher(None,ka,kb,autojunk=False).get_opcodes():
        if t=='equal':
            for i in range(a2-a1):
                x,y=mini.strip(o[a1+i]),mini.strip(T[b1+i])
                if x!=y:
                    for p,q in zip(REG.findall(x),REG.findall(y)):
                        if p!=q: rm[(p,q)]+=1
                    ev.append((b1+i,'reg'))
        else: D+=[(a1+k,b1,o[a1+k]) for k in range(a2-a1)]; I+=[(b1+k,T[b1+k]) for k in range(b2-b1)]
    fo=[x for x in o[:6] if x.startswith('subu $29')]; ft=[x for x in T[:6] if x.startswith('subu $29')]
    if fo!=ft: ev.append((0,'frame: stack size %s vs %s -> locals / arrays / spills'%(fo and fo[0].split('-')[-1].split(',')[-1],ft and ft[0].split(',')[-1])))
    usedI=set()
    for a,b,x in D:
        best=None
        for n,(p,y) in enumerate(I):
            if n in usedI: continue
            if shape(x)==shape(y) and abs(p-b)<40 and (best is None or abs(p-b)<abs(I[best][0]-b)): best=n
        if best is not None:
            usedI.add(best); p,y=I[best]; early=p<b; l=op(y) in('lw','lh','lhu','lb','lbu')
            if op(y)=='move' or op(y)=='li': w='copy/constant moved: value assigned in another place or in both arms'
            elif l and early: w='load EARLIER in the original: variable set more than once, or a volatile field'
            elif l: w='load LATER in the original: single-set variable, field re-read, or use moved'
            elif op(y) in('sw','sh','sb'): w='store moved: statement order / struct field vs raw pointer'
            elif op(y) in('beq','bne','j','blez','bgtz','bltz','bgez'): w='branch moved: shape of the condition or of the arms'
            else: w='arithmetic moved: evaluation order, separate temporary'
            ev.append((min(b,p),w)); continue
        n=next((n for n,(p,y) in enumerate(I) if n not in usedI and (op(x),op(y)) and tuple(sorted((op(x),op(y)))) in SIGN and abs(p-b)<6),None)
        if n is not None: usedI.add(n); ev.append((I[n][0],'signedness: %s here, %s in the original'%(op(x),op(I[n][1])))); continue
        n=next((n for n,(p,y) in enumerate(I) if n not in usedI and op(x)==op(y) and abs(p-b)<6),None)
        if n is not None:
            y=I[n][1]; usedI.add(n); ev.append((I[n][0],'stack slot order' if '$29' in x else 'delay slot' if x.rstrip(' !')==y.rstrip(' !') else 'constant/offset: "%s" vs "%s"'%(x,y))); continue
        ev.append((b,'extra here: '+op(x)))
    for n,(p,y) in enumerate(I):
        if n not in usedI: ev.append((p,'missing here: %s%s'%(op(y),' -> value copied / variable split or call argument' if op(y)=='move' else ' -> field re-read (no CSE)' if op(y)[0]=='l' and op(y)!='li' else '')))
    if not ev and vt.score(o,T): ev.append((0,'branch target only: equal code in another arm'))
    cs={q for q in rm}; sw=[(p,q) for p,q in cs if (q,p) in cs and p<q]
    ev=[(p,w if w!='reg' else ('registers swapped %s: priority (uses / life) or one variable split in two'%', '.join('%s<->%s'%s for s in sw[:3]) if sw else 'registers rotated: a variable merged/split or extra reference')) for p,w in sorted(ev)]
    return ev
def show(f,body=None,long=True):
    src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}[f]; m=mini.Mini(src,f); b=open(body,encoding='utf-8').read() if body else m.draft; o=m.asm([b])[0]
    if o is None: return None
    return m.fine(o),causes(o,m.t)
def one(f):
    try: return f,show(f)
    except Exception as e: return f,None
if __name__=='__main__':
    if len(sys.argv)>1:
        s,ev=show(*sys.argv[1:3]); print('##',sys.argv[1],'score',s,'events',len(ev)); c=collections.Counter(w for _,w in ev)
        if ev: print('first @%d: %s'%ev[0])
        for w,n in c.most_common(8): print('  %3d  %s'%(n,w))
    else:
        import multiprocessing as mp; L=[l.split()[2] for l in open('local/rank_now.txt')]; G=collections.defaultdict(list)
        with mp.Pool(12) as P:
            for f,r in P.imap_unordered(one,L):
                if r and r[1]: c=collections.Counter(re.sub(r'[$"\d].*','',w) for _,w in r[1]); G[(lambda n:(n or c.most_common(1))[0][0])([z for z in c.most_common() if not z[0].startswith('registers')])].append((r[0],f,r[1][0][1][:60]))
        for k,v in sorted(G.items(),key=lambda z:-len(z[1])): print('%3d %s: %s'%(len(v),k,' '.join('%s(%d)'%(f,s) for s,f,_ in sorted(v)[:9])))
