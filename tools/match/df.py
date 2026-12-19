"""df.py FILE...: side-by-side diff of a body against the original (R = only registers differ, T = the branch goes elsewhere, its registers may differ too)"""
import sys,re,os,difflib; sys.path[:0]=['tools/match','tools']; import vt,mini
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}
C=int(os.environ.get('C','3'))
for p in sys.argv[1:]:
    if '/' not in p: 
        f=p; m=mini.Mini(src[f],f); b=m.draft
    else: f=os.path.basename(p).split('.')[0]; m=mini.Mini(src[f],f); b=open(p,encoding='utf-8').read().strip('\n')
    a=m.asm([b])[0]
    if a is None: print(f,'compile error',getattr(m,'err','')); continue
    print('==',p,m.fine(a),vt.score(a,m.t),'OURS | ORIGINAL'); ka=[mini.key(x) for x in a]; rows=[]
    ops=difflib.SequenceMatcher(None,ka,m.k,autojunk=False).get_opcodes(); at={i1+q:j1+q for op,i1,i2,j1,j2 in ops if op=='equal' for q in range(i2-i1)}; back={j:i for i,j in at.items()}
    def other(x,y):   # same instruction, but the target rows do not correspond
        u,v=(re.search(r'@(\d+)>',z) for z in (x,y)); u,v=(int(z[1]) if z else None for z in (u,v)); return u is not None and v is not None and (at.get(u,v)!=v or back.get(v,u)!=u)
    for op,i1,i2,j1,j2 in ops:
        for q in range(max(i2-i1,j2-j1)):
            x=a[i1+q] if i1+q<i2 else ''; y=m.t[j1+q] if j1+q<j2 else ''
            rows.append(('T' if op=='equal' and other(x,y) else ' ' if mini.strip(x)==mini.strip(y) else 'R' if op=='equal' else '*',j1+q,x,y))
    show=set(k for i,r in enumerate(rows) if r[0]!=' ' for k in range(i-C,i+C+1)); last=-1
    for i,r in enumerate(rows):
        if i in show:
            if i!=last+1: print('   ...')
            print('%s %4d %-34s | %s'%(r[0],r[1],r[2],r[3])); last=i
