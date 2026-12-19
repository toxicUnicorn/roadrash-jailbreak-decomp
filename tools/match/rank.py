"""rank.py: scores every NON_MATCHING draft and writes local/rank_now.txt (score, instructions, function, source)"""
import os,sys,re,glob,multiprocessing as mp; sys.path[:0]=['tools','tools/match']; import vt,mini
def one(a):
    f,s=a
    try: m=mini.Mini(s,f); x=m.asm([m.draft])[0]; return (vt.score(x,m.t) if x else None,len(m.t),f,s)
    except BaseException: return (None,0,f,s)
if __name__=='__main__':
    os.makedirs('local',exist_ok=True)
    L=[(f,p) for p in glob.glob('src/*.c')+glob.glob('src/*/*.c') for f in re.findall(r'INCLUDE_ASM\("[^"]+", (\w+)\);',open(p,encoding='utf-8').read())]
    with mp.Pool() as P: R=sorted(r for r in P.map(one,L) if r[0] is not None)
    open('local/rank_now.txt','w').write(''.join('%d %d %s %s\n'%r for r in R)); print(len(R),'drafts,',sum(r[0] for r in R),'differing instructions')
