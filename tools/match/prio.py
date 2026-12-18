"""prio.py FILE [MAXREF]: global-alloc order of a body: pseudo, hard register, refs, live insns, priority (name = /tmp/FUNC.x.c or local/dt/bo/FUNC.c)"""
import sys,re,os,subprocess,tempfile,math; sys.path[:0]=['tools/match','tools']; import vt,mini
p=sys.argv[1]; f=os.path.basename(p).split('.')[0]
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}; m=mini.Mini(src[f],f); b=re.sub(r'^//.*\n','',open(p).read(),flags=re.M)
m.asm([b]); d=tempfile.mkdtemp()
r=m.pp(m.M+'# 1 "VAR.c"\n'+b); cc=vt.CC1 if os.path.isabs(vt.CC1) else os.path.join(vt.ROOT,vt.CC1)
subprocess.run([cc]+m.FL+['-dg','-dl','-dr','-dumpbase','x.c'],input=m.E+'\n'+r.stdout[r.stdout.index('# 1 "VAR.c"'):],capture_output=True,text=True,cwd=d)
fs={x.split('.')[-1]:open(os.path.join(d,x),errors='replace').read() for x in os.listdir(d)}
def part(t):
    i=t.rindex(';; Function '+f); return t[i:]
L=part(fs['lreg']); G=part(fs['greg'])
U={int(a):(int(n),int(l),rest.strip()) for a,n,l,rest in re.findall(r'Register (\d+) used (\d+) times across (\d+) insns([^\n]*)',L)}
disp=dict((int(a),int(h)) for a,h in re.findall(r'(\d+) in (\d+)',G[G.index(';; Register dispositions'):].split('\n\n')[0]))
o=re.search(r';; \d+ regs to allocate:([^\n]*)',G).group(1); order=[int(x) for x in re.findall(r'(?<![(\d])(\d+)(?!\))',re.sub(r'\(\d+\)','',o))]
N=['zero','at','v0','v1','a0','a1','a2','a3']+['t%d'%i for i in range(8)]+['s%d'%i for i in range(8)]+['t8','t9','k0','k1','gp','sp','fp','ra']
for q in order:
    n,l,x=U.get(q,(0,1,'')); print(q,N[disp[q]] if q in disp and disp[q]<32 else 'mem' if q not in disp else disp[q],'refs',n,'len',l,'pri %.0f'%(10000*(int(math.log2(n)) if n else 0)*n/l),x[:60])
