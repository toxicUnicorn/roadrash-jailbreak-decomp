"""volscan.py: for every draft, treat each field / global / raw offset as volatile (all uses in the body) and score"""
import sys,os,re,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,vt
def muts(b):
    h=b.index('{'); head,t=b[:h],b[h:]; out=[]
    fl=set(re.findall(r'(?:->|\.)(\w+)\b(?!\s*\()',t)); gl=set(re.findall(r'\b([gD]_?[A-Z0-9]\w*)\b(?!\s*\()',t)); of=set(re.findall(r'\*\((\w+)(\*)\)\(([^()]*(?:\([^()]*\)[^()]*)*)\)',t))
    for f in fl:
        pt=re.compile(r'(?<![&\w>.])((?:\w+|\(\(\w+\*\)\w+\))(?:(?:->|\.)\w+|\[[^][]*\])*(?:->|\.)'+f+r'\b)(?!\s*[\[(.]|->)')
        n=pt.sub(r'(*(volatile __typeof__(\1)*)&\1)',t)
        if n!=t: out.append(('f:'+f,head+n))
    for g in gl:
        n=re.sub(r'(?<![&\w>.])'+g+r'\b(?!\s*[\[(.]|->)','(*(volatile __typeof__(%s)*)&%s)'%(g,g),t)
        if n!=t: out.append(('g:'+g,head+n))
    for ty,_,ex in of:
        o=re.search(r'(0x[0-9A-F]+)$',ex.strip())
        if not o: continue
        n=re.sub(r'\*\((\w+)\*\)\((\w+|\(u8\*\)\w+) \+ '+o.group(1)+r'\)',r'*(volatile \1*)(\2 + '+o.group(1)+')',t)
        if n!=t: out.append(('o:'+o.group(1),head+n))
    return out
def one(a):
    f,src=a; out=[]
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('bo','keep'):
            p='local/dt/%s/%s.c'%(d,f)
            if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        for nm,b in seeds:
            b='\n'.join(l for l in b.split('\n') if not l.startswith('// ')); q=b.index(f+'('); q=b.rfind('\n',0,q)+1; pre,b1=b[:q],b[q:]
            b0=m.fine(m.scores([b])[0]); cur=[('',b1)]; best=b0
            for dep in range(2):
                vs=[(h+' '+k,t) for h,c in cur for k,t in muts(c)][:500]
                if not vs: break
                r=m.scores([pre+t for _,t in vs]); o=sorted(((m.fine(z),h,t) for z,(h,t) in zip(r,vs)),key=lambda z:z[0]); cur=[(h,t) for _,h,t in o[:4]]
                if o[0][0]<best: best=o[0][0]; out.append((b0,best,f,nm,o[0][1]))
    except Exception as e: out.append((10**6,10**6,f,'ERR',repr(e)[:120]))
    return out
if __name__=='__main__':
    L=[l.split() for l in open('local/rank_now.txt')]
    with mp.Pool(14) as p:
        for r in p.imap_unordered(one,[(l[2],l[3]) for l in L]):
            for q in r: print(*q,flush=True)
    print('DONE')
