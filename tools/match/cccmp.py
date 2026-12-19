"""cccmp.py NEWCC: compile every source (with and without NON_MATCHING) by both cc1 builds; report any byte of difference and time"""
import sys,glob,subprocess,time,os; sys.path[:0]=['tools','tools/match']; import vt
new=sys.argv[1]; FL0=subprocess.run(['make','-s','print-CC_FLAGS'],capture_output=True,text=True).stdout.split()
T=[0,0]; bad=0; n=0; lines=0
for p in sorted(glob.glob('src/*.c')+glob.glob('src/*/*.c')):
    for d in([],['-DNON_MATCHING']):
        i=subprocess.run(['cpp','-nostdinc','-Iinclude','-Isrc','-I'+os.path.dirname(p),'-undef','-lang-c','-fno-builtin','-D_LANGUAGE_C','-DPSX','-DMIPSEL']+d+[p],capture_output=True,text=True).stdout
        FL=['-G0' if x=='-G8' else x for x in FL0] if 'ovl_' in p else FL0
        r=[]
        for k,c in enumerate((vt.CC1,new)):
            t=time.time(); q=subprocess.run([c]+FL,input=i,capture_output=True,text=True); T[k]+=time.time()-t; r.append((q.stdout,q.returncode))
        n+=1; lines+=r[0][0].count('\n')
        if r[0][1] and r[1][1]: bad+=1; print('FAILED in both',p,d)
        elif r[0]!=r[1]:
            bad+=1; a,b=r[0][0].split('\n'),r[1][0].split('\n'); df=[(x,y) for x,y in zip(a,b) if x!=y]
            print('DIFF',p,d,r[0][1],r[1][1],len(a),len(b),len(df),df[:3])
print('runs',n,'diff',bad,'asm lines',lines,'old %.1fs new %.1fs'%tuple(T),'x%.2f'%(T[0]/T[1]))
sys.exit(1 if bad else 0)
