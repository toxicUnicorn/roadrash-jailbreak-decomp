"""mv.py FILE: FILE = variants separated by lines '====='; first line of each may be '//name'. Scores all of them. FUNC is taken from argv[2]"""
import sys,re,os; sys.path[:0]=['tools/match','tools']; import vt,mini
src={l.split()[2]:l.split()[3] for l in open('local/rank_now.txt')}
f=sys.argv[2]; vs=[v.strip('\n') for v in re.split(r'^=====.*\n',open(sys.argv[1],encoding='utf-8').read(),flags=re.M) if v.strip()]
m=mini.Mini(src[f],f); r=m.scores(vs); o=sorted(range(len(vs)),key=lambda i:m.fine(r[i]))
for i in o[:int(sys.argv[3]) if len(sys.argv)>3 else 12]: print(i,m.fine(r[i]),vt.score(r[i],m.t) if r[i] else 'ERR',vs[i].split('\n')[0][:150])
open('/tmp/%s.best.c'%f,'w').write(vs[o[0]]+'\n')
