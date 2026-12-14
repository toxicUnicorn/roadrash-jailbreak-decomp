# check_protos.py — compares local prototypes of EXE functions in all TUs with their definitions.
# MISMATCH — the prototype's signature differs from the definition; MULTI — the same prototype is repeated in
# several TUs instead of being declared once in include/.
# Run (WSL): python3 -I tools/check_protos.py
# check_protos.py — порівнює локальні прототипи функцій EXE в усіх TU з їхніми визначеннями.
# MISMATCH — сигнатура прототипу відрізняється від визначення; MULTI — той самий прототип повторено в кількох
# TU, хоча його слід оголосити один раз в include/.
# Запуск (WSL): python3 -I tools/check_protos.py
import re,glob,collections
import os
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))+'/'
srcs=sorted(glob.glob(R+'src/*.c'))+sorted(glob.glob(R+'src/ovl_*/*.c'))
hdr=''.join(open(f,encoding='utf-8').read() for f in glob.glob(R+'include/*.h')+glob.glob(R+'src/ovl_*/*.h'))
DEF=re.compile(r'^(?!static)([A-Za-z_][\w \*]*?\b(\w+)\(([^;{}()]*)\)) \{$',re.M)
PRO=re.compile(r'^(?!static|extern|typedef|#)([A-Za-z_][\w \*]*?\b(\w+)\(([^;{}()]*)\));',re.M)
def norm(s): 
    s=re.sub(r'\s+',' ',s.strip())
    # strip parameter names
    # прибрати імена параметрів
    m=re.match(r'(.*?\b\w+)\((.*)\)$',s)
    ret,args=m.group(1),m.group(2)
    a=[]
    for p in args.split(','):
        p=p.strip()
        p=re.sub(r'\b\w+$','',p) if re.search(r'[\w\*]\s*\b\w+$',p) and p not in('void',) and len(p.split())>1 or '*' in p and re.search(r'\w$',p) else p
        a.append(re.sub(r'\s+','',p))
    return re.sub(r'\s+','',ret.rsplit(None,1)[0] if ' ' in ret else ret)+'('+','.join(a)+')'
defs={}
for f in srcs[:]:
    if '/ovl_' in f: continue
    for m in DEF.finditer(open(f,encoding='utf-8').read()):
        defs[m.group(2)]=(f.split('/')[-1],norm(m.group(1)))
uses=collections.defaultdict(list)
for f in srcs:
    t=open(f,encoding='utf-8').read()
    for m in PRO.finditer(t):
        n=m.group(2)
        if n in defs: uses[n].append((f.split('src/')[1],norm(m.group(1))))
inhdr=lambda n: re.search(r'\b'+n+r'\(',hdr) is not None
bad=0;mult=0
for n,u in sorted(uses.items()):
    files=set(x[0] for x in u)
    sigs=set(x[1] for x in u)|{defs[n][1]}
    if len(sigs)>1:
        bad+=1; print('MISMATCH',n,defs[n],u)
    elif len(files)>=2 and not inhdr(n):
        mult+=1; print('MULTI',n,sorted(files))
print('mismatch',bad,'multi',mult)
