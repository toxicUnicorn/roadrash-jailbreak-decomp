# put.py SRC FUNC BODYFILE [COMMENTFILE]: replaces the whole NON_MATCHING block of FUNC (with the comments above it) by a
# matched body; COMMENTFILE is the new comment (en + uk). Without COMMENTFILE the purpose comments are kept for manual edit.
import sys,re
src,f,bf=sys.argv[1:4]; cf=sys.argv[4] if len(sys.argv)>4 else None
s=open(src,encoding='utf-8',newline='').read(); assert '\r' not in s
L=s.split('\n')
d=next(i for i,l in enumerate(L) if re.match(r'^[\w \t*]+\b'+f+r'\(',l) and ';' not in l)
a=max(i for i in range(d) if L[i].startswith('#ifdef NON_MATCHING'))
e=next(i for i in range(d,len(L)) if re.match(r'INCLUDE_ASM\("[^"]+", '+f+r'\);',L[i])); assert L[e-1]=='#else' and L[e+1].startswith('#endif')
mid=L[a+1:d]  # declarations and helpers; only the comment blocks at both ends (about the draft) go away
while mid and (mid[0].startswith('//') or not mid[0].strip()): mid.pop(0)
while mid and (mid[-1].startswith('//') or not mid[-1].strip()): mid.pop()
k=a
while k and L[k-1].startswith('//'): k-=1
com=open(cf,encoding='utf-8').read().strip('\n').split('\n') if cf else L[k:a]+[l for l in L[a+1:d] if l.startswith('//')]
body=open(bf,encoding='utf-8').read().strip('\n').split('\n')
if mid: mid.append("")
fe=next(i for i in range(d,e) if L[i]=='}'); tail=[l for l in L[fe+1:e-1] if l.strip()]
L[k:e+2]=mid+com+body+([''] + tail if tail else [])
open(src,'w',encoding='utf-8',newline='').write('\n'.join(L)); print('replaced',k+1,e+2,'decls kept:',len(mid))
