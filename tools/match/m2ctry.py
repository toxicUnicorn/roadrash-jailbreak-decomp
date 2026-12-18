"""m2ctry.py FUNC...: m2c output of the original asm, compiled with the project headers; score and the original fragments
that m2c reproduces but the draft does not. Body: local/dt/m2c/FUNC.c"""
import sys,os,re,subprocess,difflib; sys.path[:0]=['tools','tools/match']; import vt,mini,frag
M2=os.path.expanduser('~/rrdec-tools/m2c'); os.makedirs('local/dt/m2cw',exist_ok=True); os.makedirs('local/dt/m2c',exist_ok=True)
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}
MAC=open(M2+'/m2c_macros.h').read()
def noinline(E):
    out=[];p=0
    for m in re.finditer(r'^(?:static\s+)?(?:__inline__|inline|static inline|static __inline__)[^;{]*\{',E,re.M):
        if m.start()<p: continue
        d=1;i=m.end()
        while d: d+={'{':1,'}':-1}.get(E[i],0); i+=1
        out.append(E[p:m.start()]+re.sub(r'\b(static|inline|__inline__)\b','',E[m.start():m.end()-1]).strip()+';\n'); p=i
    return ''.join(out)+E[p:]
def EXT(o): return ''.join(l+'\n' for l in o.split('\n') if re.match(r'(extern )?(\?|M2C_UNK|s32|u8|s16|u32|void|u16) \**D_[0-9A-F]{8}(\[\])?;',l))
def run(f):
    m=mini.Mini(src[f],f); m.prep(); E=noinline(m.E); E=re.sub(r'__attribute__\s*\(\(.*?\)\)','',E); E=re.sub(r'^\s*(__asm__|asm)\s*\(.*?\);','',E,flags=re.M|re.S)
    E=re.sub(r'^([\w *]+?\b\w+)\((\w+(?:, *\w+)*)\)\s*\n((?:[ \t]*[\w *]+(?:, *[\w *]+)*;\s*\n)+)[ \t]*;?',lambda z:z.group(0) if re.search(r'\b(void|s32|u32|u8|s16|u16|int)\b',z.group(2)) else z.group(1)+'();\n',E,flags=re.M)
    while True:
        z=re.search(r'^[\w *]+\([^;{}]*\);?[ \t]*\n\s*\{',E,re.M)
        if not z: break
        i=z.end(); d=1
        while d: d+={'{':1,'}':-1}.get(E[i],0); i+=1
        E=E[:z.start()]+z.group(0).rstrip('{ \n;')+';\n'+E[i:]
    s,e=0,0; c='local/dt/m2cw/%s.ctx.c'%f; open(c,'w').write(E)
    a='local/dt/m2cw/%s.s'%f; t=open(vt.asm_path(f)).read(); open(a,'w').write('.set noat\n.set noreorder\n.section .text\n'+t if 'glabel' in t else t)
    r=subprocess.run(['python3',M2+'/m2c.py','-t','mipsel-gcc-c','--valid-syntax','--no-cache','--globals','used','--context',c,'-f',f,a],capture_output=True,text=True)
    o=r.stdout
    if f+'(' not in o: return f,'NO',' '.join((r.stderr+o).split())[:300]
    b=o[:]; open('local/dt/m2c/%s.c'%f,'w').write(b)
    b='\n'+re.sub(r'^extern .*\n','',b,flags=re.M); L=vt.asm_path(f)
    lo='';seen=set()
    for _ in range(40):
        j=b.rindex('\n'+re.search(r'^[\w *]*\b'+f+r'\(',b,re.M).group(0)); k=b.index('{',j)+1
        x=m.comp(MAC+'\n'+EXT(o)+b[:k]+lo+b[k:]); u=re.search(r"`(\w+)' undeclared",x[1][0]) if x[1] else None
        if not u or u.group(1) in seen: break
        n=u.group(1); seen.add(n); lo+='\n    u8 %s[64];'%n if n=='sp' else '\n    s32 %s;'%n
    if not x[1]: open('local/dt/m2c/%s.c'%f,'w').write(b[:k]+lo+b[k:])
    asm=vt.functions(x[0]).get(f) if not x[1] else None
    base=m.asm([m.draft])[0]; W=lambda z:[frag.canon(q[i:i+5]) for q in [[t for t in map(frag.tok,z) if t]] for i in range(len(q)-4)]
    T=W(m.t); D=set(W(base)); miss=[w for w in T if w not in D]
    if asm is None: return f,'CERR',m.fine(base),len(miss),x[1][0][:140]
    N=set(W(asm)); return f,'OK','draft %d m2c %d'%(m.fine(base),m.fine(asm)),'missing windows %d, m2c has %d'%(len(miss),sum(w in N for w in miss))
def safe(f):
    try: return run(f)
    except Exception as ex: return (f,'EXC',repr(ex)[:200])
if __name__=='__main__':
    import multiprocessing as mp
    L=sys.argv[1:]
    if L==['all']: L=[l.split()[2] for l in open('local/rank_now.txt')]
    with mp.Pool(12) as P:
        for r in P.imap_unordered(safe,L): print(*r,flush=True)
