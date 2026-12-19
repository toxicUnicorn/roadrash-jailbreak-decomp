"""mini TU: the source with every non-inline function body removed, for fast scoring of variants of one function."""
import re,sys,os,subprocess,tempfile,difflib,hashlib,struct
sys.path.insert(0,'tools'); import vt
# search-only build of the same cc1 (identical output on every source, cccmp.py); falls back to the project compiler
def _cc():
    p=os.path.expanduser('~/rrdec-tools/gcc/2.8.1-psx-fast/cc1')
    return vt.CC1 if os.environ.get('OLDCC') or not os.path.exists(p) else p
CC=_cc()
REC=struct.Struct('<16sI8s')
def strip_bodies(text,func):
    """returns (prefix up to the definition of func, [without bodies]); later functions are dropped entirely"""
    s,e=vt.find_def(text,func)
    pre=text[:s]
    out=[];p=0
    for m in re.finditer(r'^(?![ \t#/}])((?:[\w*]+[ \t*]+)+)(\w+)\(([^;{}]*)\)\s*\{',pre,re.M):
        if m.start()<p: continue
        if re.search(r'\b(inline|typedef|struct|union|enum)\b',m.group(1)) and 'inline' in m.group(1): continue
        b=pre.find('\n}\n',m.end()-1)
        if b<0: continue
        body=pre[m.end():b]
        # keep preprocessor balance: a body with # lines keeps only the # lines
        keep='\n'.join(l for l in body.split('\n') if re.match(r'\s*#\s*(define|undef|if|ifdef|ifndef|else|elif|endif)',l) or l.endswith('\\') and False)
        if re.search(r'#\s*define[^\n]*\\\n',body): continue
        out.append(pre[p:m.end()-1].rstrip()+';\n'+keep+'\n'); p=b+3
    out.append(pre[p:])
    # declarations after the function that variants may need are above by definition
    # unterminated conditionals (#ifdef NON_MATCHING) are closed at the end
    return ''.join(out)
def depth(t):
    d=0
    for l in t.split('\n'):
        if re.match(r'\s*#\s*(if|ifdef|ifndef)\b',l): d+=1
        elif re.match(r'\s*#\s*endif\b',l): d-=1
    return d
class Mini:
    def __init__(s,src,func):
        s.src=src; s.func=func
        s.text=open(vt.ROOT+src,encoding='utf-8').read(); s.pre=strip_bodies(s.text,func); s.close='\n#endif'*depth(s.pre)+'\n'
        s.t=vt.target(func); a,b=vt.find_def(s.text,func); s.draft=s.text[a:b].strip('\n')
        s.k=[key(x) for x in s.t]
        s.cpp=['cpp','-nostdinc','-Iinclude','-Isrc','-I'+os.path.dirname(src),'-undef','-lang-c','-fno-builtin','-D_LANGUAGE_C','-DPSX','-DMIPSEL','-DNON_MATCHING']
        s.E=None
    def pp(s,text,*o):
        with tempfile.NamedTemporaryFile('w',suffix='.c',delete=False) as f: f.write(text)
        r=subprocess.run(s.cpp+list(o)+[f.name],cwd=vt.ROOT,capture_output=True,text=True); os.unlink(f.name); return r
    def prep(s):
        if s.E is None:
            s.E=re.sub(r'\n{3,}','\n\n',s.pp(s.pre+s.close,'-P').stdout)
            s.M=s.pp(s.pre+s.close,'-dM').stdout; s.FL=subprocess.run(['make','-s','print-CC_FLAGS'],cwd=vt.ROOT,capture_output=True,text=True).stdout.split()
            if 'ovl_' in s.src: s.FL=['-G0' if x=='-G8' else x for x in s.FL]
            s.nm=s.M.count('\n')
    def comp(s,ins):
        s.prep()
        r=s.pp(s.M+'# 1 "VAR.c"\n'+ins); a=subprocess.run([CC]+s.FL,input=s.E+'\n'+r.stdout[r.stdout.index('# 1 "VAR.c"'):],capture_output=True,text=True)
        return a.stdout,[l for l in (a.stderr+r.stderr).split('\n') if re.match(r'^[^ ]+:\d+: ',l) and 'warning' not in l and ': note: ' not in l]
    def asm(s,vs):
        ins='';rg=[];line=1
        for k,v in enumerate(vs):
            q,_=vt.find_def(v+'\n',s.func)
            for h in set(re.findall(r'^static inline [^;{}()]*?\b(\w+)\(',v[:q],re.M)): v=re.sub(r'\b%s\('%h,'%s__v%d('%(h,k),v)
            q,_=vt.find_def(v+'\n',s.func)
            v=v[:q]+re.sub(r'\b'+s.func+r'\(',s.func+'__%d('%k,v[q:],count=1); rg.append((line,line+v.count('\n')+1)); ins+=v+'\n'; line+=v.count('\n')+1
        asm,errs=s.comp(ins); bad=set(); hard=False
        for e in errs:
            l=int(re.match(r'^[^ :]+:(\d+):',e).group(1)); h=[k for k,(x,y) in enumerate(rg) if x<=l<=y]
            bad|=set(h)
            if not h: hard=e
        fs=vt.functions(asm)
        r=[fs.get(s.func+'__%d'%k) if k not in bad else None for k in range(len(vs))]
        if len(vs)>1 and (bad or any(x is None for x in r)):
            good=[k for k in range(len(vs)) if k not in bad]
            if bad and len(good)<len(vs) and any(r[k] is None for k in good):
                rr=s.asm([vs[k] for k in good]) if good else []
                r=[None]*len(vs)
                for k,x in zip(good,rr): r[k]=x
            elif any(r[k] is None for k in good):   # cc1 crash: split
                m=len(vs)//2; return s.asm(vs[:m])+s.asm(vs[m:])
        if hard: s.err=hard
        return r
    def fine(s,a):
        """finer score: structural mismatch 4, register-only mismatch 1"""
        if a is None: return 10**6
        if a==s.t: return 0
        ka=[key(x) for x in a]; n=0
        for op,i1,i2,j1,j2 in difflib.SequenceMatcher(None,ka,s.k,autojunk=False).get_opcodes():
            if op!='equal': n+=4*max(i2-i1,j2-j1)
            else:
                for i in range(i2-i1):
                    if strip(a[i1+i])!=strip(s.t[j1+i]): n+=1
        return n or (1 if vt.score(a,s.t) else 0)
    def rate(s,vs,chunk=40):
        """[(fine score, hash of the instructions)], kept between runs in local/dt/cache (key: text + headers + target)"""
        s.prep()
        if not hasattr(s,'C'):
            s.ctx=hashlib.md5(('\n'.join([s.E,s.M,' '.join(s.FL)]+s.t)).encode()).digest(); s.C={}; s.hit=0; s.cf='local/dt/cache/%s.bin'%s.func
            if os.environ.get('NOCACHE'): s.cf=None
            elif os.path.exists(s.cf):
                d=open(s.cf,'rb').read(); s.C={k:(f,h) for k,f,h in REC.iter_unpack(d[:len(d)//REC.size*REC.size])}
        ks=[hashlib.md5(s.ctx+re.sub(r'[ \t]+',' ',v).encode()).digest() for v in vs]; new=[i for i,k in enumerate(ks) if k not in s.C]; s.hit+=len(vs)-len(new); out=b''
        for b in range(0,len(new),chunk):
            q=new[b:b+chunk]
            for i,a in zip(q,s.asm([vs[i] for i in q])):
                v=(s.fine(a),hashlib.md5('\n'.join(a).encode()).digest()[:8] if a else b'\0'*8); s.C[ks[i]]=v; out+=REC.pack(ks[i],*v)
        if out and s.cf:
            os.makedirs('local/dt/cache',exist_ok=True)
            with open(s.cf,'ab',buffering=0) as f: f.write(out)
        return [s.C[k] for k in ks]
    def scores(s,vs,chunk=40):
        r=[]
        for b in range(0,len(vs),chunk): r+=s.asm(vs[b:b+chunk])
        return r
R1=re.compile(r'\$\d+'); R2=re.compile(r'LBL<[^>]+>')
def strip(x): return R2.sub('L',x)
def key(x): return R1.sub('R',R2.sub('L',x)) if '($29)' not in x else R2.sub('L',x)
if __name__=='__main__':
    import time
    rows=[l.split() for l in open('local/rank_now.txt') if len(l.split())==4]
    sel=set(sys.argv[1:])
    for sc,n,f,src in rows:
        if sel and f not in sel: continue
        try:
            t=time.time(); m=Mini(src,f); a=m.asm([m.draft])[0]; d=time.time()-t
            x=vt.score(a,m.t) if a else 'ERR '+str(getattr(m,'err',''))[:90]
            print('ok ' if str(x)==sc else 'DIFF',sc,x,f,'%.2fs'%d,len(m.pre),flush=True)
        except Exception as ex: print('FAIL',f,ex)
