#!/usr/bin/env python3
"""beam.py SRC FUNC [SECONDS] [SEED]: best-first search over mut.py mutations scored with mini.py.
Result goes to local/dt/bo/FUNC.c when it beats the draft (first line: score and path)."""
import os; os.environ['DUP']='' if os.environ.get('NODUP') else '1'
import sys,re,time,random,hashlib,os,glob
sys.path[:0]=['tools/match','tools']; import vt,mini; from mut import mutations,clean; from tail_try import nopc
def main(src,func,secs,seed):
    rnd=random.Random(seed); m=mini.Mini(src,func); d=clean(nopc(m.draft)); t0=time.time()
    a=m.asm([d])[0]; s0=m.fine(a)
    if a is None: print('FAIL',func,getattr(m,'err','')); return
    starts=[(s0,d,'')]
    for p in ('local/dt/out/%s.c'%func,'local/dt/bo/%s.c'%func):
        if os.path.exists(p):
            x=open(p,encoding='utf-8').read(); x=re.sub(r'^//.*\n','',x).strip('\n')
            x=clean(x); b=m.asm([x])[0]; starts.append((m.fine(b),x,os.path.basename(os.path.dirname(p))+' '))
    if os.environ.get('ONLY'):
        x=clean(open(os.environ['ONLY'],encoding='utf-8').read()).strip('\n'); s1=m.fine(m.asm([x])[0]); starts=[(s1,x,'only ')]; s0=max(s0,s1)
    Q=[(s+0.0,s,x,p) for s,x,p in starts if s<10**6]; seenA={}; seenT=set(); n=0; best=min(Q)[1:]
    while Q and time.time()-t0<secs and best[0]>0:
        Q.sort(key=lambda q:q[0]); Q=Q[:400]
        _,s,x,p=Q.pop(0) if rnd.random()<.8 else Q.pop(rnd.randrange(min(len(Q),25)))
        r=[]
        for nm,v in mutations(x):
            if nm.startswith('dup') and rnd.random()>.12: continue
            h=hashlib.md5(re.sub(r'\s+','',v).encode()).digest()
            if h not in seenT: seenT.add(h); r.append((nm,v))
        rnd.shuffle(r); ch=max(8,min(40,120000//max(1,len(x)))); imp=False
        for b in range(0,len(r),ch):
            if time.time()-t0>secs: break
            c=r[b:b+ch]; n+=len(c)
            for (nm,v),(f,k) in zip(c,m.rate([v for _,v in c])):
                if f>=10**6: continue
                z=seenA.get(k,0); seenA[k]=z+1
                if f<best[0]: best=(f,v,p+nm+' '); imp=True
                if z<3 and f<=best[0]*1.5+12: Q.append((f+z*1.5+len(p.split())*.15+rnd.random()*1.5,f,v,p+nm+' '))
            if best[0]==0: break
            if imp and b>=ch*4: Q.append((s+3.0,s,x,p)); break     # greedy step; come back later
    fin=m.asm([best[1]])[0]; vs=vt.score(fin,m.t)
    print(s0,'->',best[0],'vt',vs,func,src,'n=%d hit=%d %.0fs'%(n,getattr(m,'hit',0),time.time()-t0),best[2][:200],flush=True)
    if os.environ.get('OUT'): open(os.environ['OUT'],'w',encoding='utf-8').write('// %d vt %d %s\n%s\n'%(best[0],vs,best[2],best[1])); return
    old=10**6
    if os.path.exists('local/dt/bo/%s.c'%func):
        try: old=int(open('local/dt/bo/%s.c'%func,encoding='utf-8').read().split()[1])
        except Exception: pass
    if best[0]<s0 and best[0]<=old:
        os.makedirs('local/dt/bo',exist_ok=True); open('local/dt/bo/%s.c'%func,'w',encoding='utf-8').write('// %d vt %d %s\n%s\n'%(best[0],vs,best[2],best[1]))
if __name__=='__main__':
    main(sys.argv[1],sys.argv[2],float(sys.argv[3]) if len(sys.argv)>3 else 120,int(sys.argv[4]) if len(sys.argv)>4 else 1)
