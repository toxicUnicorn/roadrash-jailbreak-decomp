"""rtl.py FILE OUTDIR: dump every GCC pass (-da) of one body; file name = FUNC.x.c or FUNC.c. Shows which pass made or moved an instruction."""
import sys,re,os,subprocess; sys.path[:0]=['tools/match','tools']; import vt,mini
p,d=sys.argv[1:3]; f=os.path.basename(p).split('.')[0]; os.makedirs(d,exist_ok=True)
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}; m=mini.Mini(src[f],f); b=re.sub(r'^//.*\n','',open(p).read(),flags=re.M)
m.asm([b]); r=m.pp(m.M+'# 1 "VAR.c"\n'+b); cc=vt.CC1 if os.path.isabs(vt.CC1) else os.path.join(vt.ROOT,vt.CC1)
subprocess.run([cc]+m.FL+['-da','-dumpbase','x.c'],input=m.E+'\n'+r.stdout[r.stdout.index('# 1 "VAR.c"'):],capture_output=True,text=True,cwd=d)
for x in sorted(os.listdir(d)):
    if not x.startswith('x.'): continue
    q=os.path.join(d,x); t=open(q,errors='replace').read(); i=t.rfind(';; Function '+f)
    if i>=0: open(q,'w').write(t[i:])
    print(x,len(t)-max(i,0))
