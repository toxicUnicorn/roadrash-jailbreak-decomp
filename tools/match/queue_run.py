"""queue_run.py MINUTES [JOBS] [FUNC...]: a batch over every NON_MATCHING draft. Each round gives a function a short time slot; a method that
helped runs again for longer, after two rounds without progress the method changes, every fifth slot goes to the function that
waited longest. State, log and bodies: local/dt/queue (state.json, log.txt, FUNC/). Never writes to src: results are only
candidates, and merged variables must be checked by hand.
Пакетний прохід усіма чернетками: короткі раунди, вдалий метод повторюється довше, після двох раундів без прогресу метод
змінюється, кожен п'ятий раунд отримує функція, що чекає найдовше. У src нічого не пише: результати — лише кандидати."""
import sys,os,re,glob,json,time,hashlib,subprocess,threading
sys.path[:0]=['tools/match','tools']; import mini,vt
Q='local/dt/queue/'; METHODS=['merge','beam','beamdraft']; LOCK=threading.Lock()
def log(*a):
    with LOCK:
        print(*a,flush=True); open(Q+'log.txt','a',encoding='utf-8').write(time.strftime('%H:%M:%S ')+' '.join(map(str,a))+'\n')
def drafts():
    return [(f,p) for p in glob.glob('src/*.c')+glob.glob('src/*/*.c') if 'psyq' not in p for f in re.findall(r'INCLUDE_ASM\("[^"]+", (\w+)\);',open(p,encoding='utf-8').read())]
def rows(m,a):
    """(structural, register) differing rows"""
    import difflib
    ka=[mini.key(x) for x in a]; s=r=0
    for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,ka,m.k,autojunk=False).get_opcodes():
        if op!='equal': s+=max(i2-i1,j2-j1)
        else: r+=sum(mini.strip(a[i1+i])!=mini.strip(m.t[j1+i]) for i in range(i2-i1))
    return s,r
class Job:
    def __init__(s,f,src,old):
        s.f=f; s.src=src; s.d=Q+f+'/'; os.makedirs(s.d,exist_ok=True); s.m=mini.Mini(src,f); s.m.prep()
        s.best=s.d+'best.c'; draft=s.m.draft
        s.key=hashlib.md5(('\n'.join([s.m.E,s.m.M,draft,' '.join(s.m.FL)])).encode()).hexdigest(); s.tried={}; s.fail=0; s.meth=0; s.last=0; s.len=60; s.hist=[]
        c=[('draft',draft)]
        for p in [s.best,'local/dt/bo/%s.c'%f,'local/dt/out/%s.c'%f]:
            if os.path.exists(p): c.append((p,re.sub(r'^//.*\n','',open(p,encoding='utf-8').read()).strip('\n')))
        r=[(x,n,b) for (n,b),x in zip(c,[s.m.fine(s.m.asm([b])[0]) for _,b in c])]
        s.draft=r[0][0]; s.score,s.frm,b=min(r,key=lambda q:q[0])
        if s.score>=10**6: raise Exception('does not compile: '+str(getattr(s.m,'err','')))
        open(s.best,'w',encoding='utf-8').write(b+'\n'); open(s.d+'draft.c','w',encoding='utf-8').write(draft+'\n')
        s.rows=rows(s.m,s.m.asm([b])[0])
        if old and old.get('key')==s.key: s.tried=old['tried']; s.hist=old['hist']; s.meth=old['meth']; s.fail=old['fail']
    def state(s): return dict(key=s.key,score=s.score,rows=s.rows,tried=s.tried,hist=s.hist,meth=s.meth,fail=s.fail)
    def run(s,procs):
        me=METHODS[s.meth%len(METHODS)]; out=s.d+me+'.c'; t=time.time(); k=s.tried.get(me,0); s.tried[me]=k+1
        if os.path.exists(out): os.unlink(out)
        src=s.best if me!='beamdraft' else s.d+'draft.c'; env=dict(os.environ,PROCS=str(procs),SECS=str(s.len),NODUP='1'); L=[]
        if me=='merge': L=[(['python3','tools/match/varmerge.py',src,s.f,out,'40'],env,out)]
        else:
            for i in range(procs): L.append((['python3','tools/match/beam.py',s.src,s.f,str(s.len),str(1000+k*100+i)],dict(env,ONLY=src,OUT=out+str(i),NARROW=str(i%2 or '')),out+str(i)))
        P=[subprocess.Popen(c,env=e,stdin=subprocess.DEVNULL,stdout=open(s.d+me+'.log','a'),stderr=subprocess.STDOUT,start_new_session=True) for c,e,_ in L]
        why='done'
        for p in P:
            try: p.wait(max(1,s.len+90-(time.time()-t)))
            except subprocess.TimeoutExpired: os.killpg(p.pid,9); p.wait(); why='timeout'
        B=[]
        for _,_,o in L:
            if os.path.exists(o): b=re.sub(r'^//.*\n','',open(o,encoding='utf-8').read()).strip('\n'); B.append((s.m.fine(s.m.asm([b])[0]),b)); (o!=out and os.unlink(o))
        old=s.score; new=min(B,key=lambda q:q[0]) if B else (old,'')
        if new[0]<old:
            s.score=new[0]; open(s.best,'w',encoding='utf-8').write(new[1]+'\n'); s.rows=rows(s.m,s.m.asm([new[1]])[0]); s.fail=0; s.len=min(180,s.len*2)
        else:
            s.fail+=1; s.len=60
            if me=='merge' or s.fail%2==0: s.meth+=1   # merging is deterministic: a second run cannot help
        s.hist.append([me,old,s.score,round(time.time()-t),why]); s.last=time.time()
        log('%-26s %-9s %5d -> %5d  struct %d reg %d  %ds %s%s'%(s.f,me,old,s.score,*s.rows,time.time()-t,why,'   <<< ZERO' if s.score==0 else ''))
def main():
    secs=float(sys.argv[1])*60; jobs=int(sys.argv[2]) if len(sys.argv)>2 else 4; sel=set(sys.argv[3:]); os.makedirs(Q,exist_ok=True); t0=time.time()
    try: st=json.load(open(Q+'state.json'))
    except Exception: st={}
    J=[]
    for f,p in drafts():
        if sel and f not in sel: continue
        try: J.append(Job(f,p,st.get(f)))
        except BaseException as e: log('ERROR',f,p,str(e)[:200])
    J.sort(key=lambda j:j.score); log(len(J),'drafts'); [log('%-26s draft %5d best %5d (%s) struct %d reg %d'%(j.f,j.draft,j.score,j.frm,*j.rows)) for j in J]
    open('local/rank_now.txt','w').write(''.join('%d %d %s %s\n'%(j.score,len(j.m.t),j.f,j.src) for j in J))
    busy=set(); cnt=[0]; pr=max(2,(os.cpu_count()-2)//jobs)
    def pick():
        with LOCK:
            c=[j for j in J if j.f not in busy and 0<j.score and j.fail<6]
            if not c: return None
            cnt[0]+=1; j=min(c,key=lambda j:(j.last,j.score)) if cnt[0]%5==0 else min(c,key=lambda j:(len(j.hist)>0 and j.last>0,j.fail,j.score))
            busy.add(j.f); return j
    def work():
        while time.time()-t0<secs:
            j=pick()
            if not j: break
            try: j.run(pr)
            except BaseException as e: log('ERROR',j.f,repr(e)[:200]); j.fail+=1
            with LOCK:
                busy.discard(j.f); st.update({x.f:x.state() for x in J}); json.dump(st,open(Q+'state.tmp','w')); os.replace(Q+'state.tmp',Q+'state.json')
    T=[threading.Thread(target=work) for _ in range(jobs)]; [t.start() for t in T]; [t.join() for t in T]
    log('END zero:',' '.join(j.f for j in J if j.score==0) or 'none')
if __name__=='__main__': main()
