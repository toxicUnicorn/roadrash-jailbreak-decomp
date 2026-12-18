"""mergescan.py MIN MAX: all single and paired variable merges over drafts (source and bo bodies)"""
import sys,os,re,multiprocessing as mp; sys.path[:0]=['tools/match','tools']
import mini,mut,vt
def one(a):
    f,src=a; out=[]
    try:
        m=mini.Mini(src,f); S=open(src,encoding='utf-8',newline='').read(); x,y=vt.find_def(S,f); seeds=[('src',S[x:y])]
        for d in('bo','keep'):
            p='local/dt/%s/%s.c'%(d,f)
            if os.path.exists(p): seeds.append((d,open(p,encoding='utf-8').read()))
        for nm,b in seeds:
            b='\n'.join(l for l in b.split('\n') if not l.startswith('// '))
            r0=m.scores([b]); b0=m.fine(r0[0]); cur=[(b0,'',b)]
            for dep in range(3):
                vs=[]
                for _,h,c in cur:
                    vs+=[(h+' '+k,t) for k,t in mut.mutations(c) if k.startswith('merge')]
                if not vs: break
                vs=vs[:600]; r=m.scores([t for _,t in vs]); o=sorted(((m.fine(q),h,t) for q,(h,t) in zip(r,vs)),key=lambda z:z[0])
                cur=o[:6]
                if o[0][0]<b0: out.append((b0,o[0][0],f,nm,o[0][1])); open('/tmp/ms_%s.c'%f,'w').write(o[0][2])
    except Exception as e: out.append((10**6,10**6,f,'ERR',repr(e)[:120]))
    return out
L=[l.split() for l in open('local/rank_now.txt')]
with mp.Pool(10) as p:
    for r in p.imap_unordered(one,[(l[2],l[3]) for l in L]):
        for q in r: print(*q,flush=True)
