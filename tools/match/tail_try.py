#!/usr/bin/env python3
"""tail_try.py SRC FUNC [FUNC...]: hill climbing over equivalent statement shapes (tail duplication and its inverse).
Best bodies go to local/dt/out/FUNC.c when they beat the draft."""
import re,sys,os
sys.path.insert(0,'tools'); import vt
TOK=re.compile(r'\s+|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|0[xX][0-9A-Fa-f]+|\d+[uUlL]*|&&|\|\||->|[-+*/%&|^=!<>]=|<<=|>>=|<<|>>|\+\+|--|.',re.S)
class P:
    def __init__(s,t):
        s.t=t; s.k=[]; p=0
        for m in TOK.finditer(t):
            x=m.group(0)
            if x[0].isspace() or x.startswith('//') or x.startswith('/*'): continue
            s.k.append((x,m.start(),m.end()))
        s.i=0
    def pk(s,o=0): return s.k[s.i+o][0] if s.i+o<len(s.k) else None
    def paren(s):
        assert s.pk()=='(',s.pk(); d=0; a=s.k[s.i][2]
        while True:
            x=s.pk()
            if x=='(': d+=1
            if x==')':
                d-=1
                if d==0: b=s.k[s.i][1]; s.i+=1; return (a,b)
            s.i+=1
    def stmt(s):
        x,a,_=s.k[s.i]
        if x=='{':
            s.i+=1; c=[]
            while s.pk()!='}': c.append(s.stmt())
            e=s.k[s.i][2]; s.i+=1; return dict(k='block',a=a,b=e,c=c)
        if x=='if':
            s.i+=1; q=s.paren(); t=s.stmt(); el=None
            if s.pk()=='else': s.i+=1; el=s.stmt()
            return dict(k='if',a=a,b=(el or t)['b'],q=q,t=t,e=el)
        if x in('while','for','switch'):
            s.i+=1; q=s.paren(); t=s.stmt(); return dict(k=x,a=a,b=t['b'],q=q,t=t)
        if x=='do':
            s.i+=1; t=s.stmt(); assert s.pk()=='while'; s.i+=1; q=s.paren(); e=s.k[s.i][2]; s.i+=1; return dict(k='do',a=a,b=e,q=q,t=t)
        if x in('case','default'):
            while s.pk()!=':': s.i+=1
            e=s.k[s.i][2]; s.i+=1; return dict(k='label',a=a,b=e)
        if re.match(r'[A-Za-z_]',x) and s.pk(1)==':' : e=s.k[s.i+1][2]; s.i+=2; return dict(k='label',a=a,b=e)
        d=0
        while True:
            y=s.pk()
            if y in('(','{','['): d+=1
            elif y in(')','}',']'): d-=1
            elif y==';' and d==0: e=s.k[s.i][2]; s.i+=1; return dict(k='s',a=a,b=e)
            s.i+=1
def split(t,op):
    """split expression text at top-level && or || ; None if not applicable"""
    d=0; res=[]; last=0; other=False
    for m in TOK.finditer(t):
        x=m.group(0)
        if x in '([{' : d+=1
        elif x in ')]}': d-=1
        elif d==0:
            if x==op: res.append(t[last:m.start()].strip()); last=m.end()
            elif x in('||','?'): other=True
    if not res or (op=='&&' and other) or (op=='||' and re.search(r'\?',t) and other and False): return None
    res.append(t[last:].strip()); return res
def arms(t):
    """(prefix, cond, x, y, suffix) of the first innermost-parenthesized or assigned ternary of a simple statement"""
    out=[]
    ks=[(m.group(0),m.start(),m.end()) for m in TOK.finditer(t) if not m.group(0)[0].isspace() and not m.group(0).startswith('//') and not m.group(0).startswith('/*')]
    for n,(x,a,b) in enumerate(ks):
        if x!='?': continue
        d=0;j=n-1
        while j>=0:
            y=ks[j][0]
            if y in(')',']'): d+=1
            elif y in('(','['):
                if d==0: break
                d-=1
            elif d==0 and y in('=',',','return','+=','-=','|=','&='): break
            j-=1
        s0=ks[j][2] if j>=0 else 0
        d=0;m=n+1;col=None;e0=None;q=0
        while m<len(ks):
            y=ks[m][0]
            if y in('(','['): d+=1
            elif y in(')',']'):
                if d==0: e0=ks[m][1];break
                d-=1
            elif d==0 and y=='?': q+=1
            elif d==0 and y==':':
                if q==0 and col is None: col=ks[m]
                else: q-=1
            elif d==0 and y in(';',','): e0=ks[m][1];break
            m+=1
        if col and e0: out.append((t[:s0]+' ',t[s0:a].strip(),t[b:col[1]].strip(),t[col[2]:e0].strip(),t[e0:]))
    return out
def inner(t,n):
    x=t[n['a']:n['b']]
    if n['k']=='block': return x[1:-1].strip('\n')
    return x
def ends(t,n):
    c=n['c'] if n['k']=='block' else [n]
    if not c: return False
    l=c[-1]
    if l['k']=='block': return ends(t,l)
    if l['k']=='if' and l['e']: return ends(t,l['t']) and ends(t,l['e'])
    return l['k']=='s' and bool(re.match(r'(return|break|continue|goto)\b',t[l['a']:l['b']]))
def gen(body):
    """yield (name, text) variants of the function text"""
    o=body.index('{'); p=P(body[o:]); root=p.stmt(); t=body[o:]; res=[]
    ln=lambda n: t[:n['a']].count('\n')+1
    def rep(nm,a,b,x): res.append((nm,body[:o]+t[:a]+x+t[b:]))
    S=lambda n:t[n['a']:n['b']]
    BL=lambda x:'{\n'+x+'\n}'
    def norm(x): return re.sub(r'\s+','',re.sub(r'//[^\n]*','',x))
    def walk(n,par,idx,loop):
        k=n['k']
        if k=='block':
            for i,c in enumerate(n['c']): walk(c,n,i,loop)
            return
        if k in('for','while','do','switch'): walk(n['t'],n,0,True); return
        if k=='s':
            x=S(n)
            if '?' in x and not re.match(r'(const |static |volatile )?\w+(\s*\*)* \w+\s*=',x):
                for j,(pr,c,u,v,su) in enumerate(arms(x)):
                    rep('T10:%d.%d'%(ln(n),j),n['a'],n['b'],'if (%s) {\n%s%s%s\n} else {\n%s%s%s\n}'%(c,pr,u,su,pr,v,su))
            return
        if k!='if': return
        q=t[n['q'][0]:n['q'][1]]; T=inner(t,n['t']); E=inner(t,n['e']) if n['e'] else None
        an=split(q,'&&'); orr=split(q,'||')
        if an and n['e']:
            for j in range(1,len(an)):
                rep('T1:%d.%d'%(ln(n),j),n['a'],n['b'],'if (%s) {\nif (%s) %s else %s\n} else %s'%(' && '.join(an[:j]),' && '.join(an[j:]),BL(T),BL(E),BL(E)))
        if orr:
            for j in range(1,len(orr)):
                rep('T2:%d.%d'%(ln(n),j),n['a'],n['b'],'if (%s) %s else if (%s) %s'%(' || '.join(orr[:j]),BL(T),' || '.join(orr[j:]),BL(T))+(' else '+BL(E) if E is not None else ''))
        if n['e'] and n['e']['k']=='if':
            m=n['e']
            if norm(inner(t,m['t']))==norm(T):
                rep('T7:%d'%ln(n),n['a'],n['b'],'if ((%s) || (%s)) %s'%(q,t[m['q'][0]:m['q'][1]],BL(T))+(' else '+BL(inner(t,m['e'])) if m['e'] else ''))
        if n['e']:
            tt=n['t']['c'] if n['t']['k']=='block' else [n['t']]
            if len(tt)==1 and tt[0]['k']=='if' and tt[0]['e'] and norm(inner(t,tt[0]['e']))==norm(E):
                m=tt[0]; rep('T8:%d'%ln(n),n['a'],n['b'],'if ((%s) && (%s)) %s else %s'%(q,t[m['q'][0]:m['q'][1]],BL(inner(t,m['t'])),BL(E)))
            ee=n['e']['c'] if n['e']['k']=='block' else [n['e']]
            j=0
            while j<min(len(tt),len(ee)) and norm(S(tt[-1-j]))==norm(S(ee[-1-j])) and tt[-1-j]['k']!='label':
                j+=1
                f=lambda c:BL(t[c[0]['a']:c[-j]['a']] if len(c)>j else '')
                if len(tt)>j or len(ee)>j:
                    if len(tt)==j: x='if (!(%s)) %s'%(q,f(ee))
                    elif len(ee)==j: x='if (%s) %s'%(q,f(tt))
                    else: x='if (%s) %s else %s'%(q,f(tt),f(ee))
                    rep('T5:%d.%d'%(ln(n),j),n['a'],n['b'],x+'\n'+t[tt[-j]['a']:tt[-1]['b']])
        if par and par['k']=='block':
            rest=par['c'][idx+1:]; L=[]
            for j in range(1,min(len(rest),6)+1):
                if rest[j-1]['k']=='label': break
                L.append(j)
            full=len(rest) and not any(r['k']=='label' for r in rest)
            if full and len(rest) not in L: L.append(len(rest))
            for j in L:
                x=t[rest[0]['a']:rest[j-1]['b']]
                if len(x)>1500: continue
                et=ends(t,n['t']); ee=ends(t,n['e']) if n['e'] else False
                if et and ee: break
                if et and not n['e']:
                    if j==len(rest): rep('T4e:%d'%ln(n),n['a'],rest[j-1]['b'],'if (%s) %s else %s'%(q,BL(T),BL(x)))
                    continue
                A=BL(T) if et else BL(T+'\n'+x); B=BL(E if ee else (E or '')+'\n'+x)
                rep('%s:%d.%d'%('T3' if n['e'] else 'T4',ln(n),j),n['a'],rest[j-1]['b'],'if (%s) %s else %s'%(q,A,B))
        walk(n['t'],n,0,loop)
        if n['e']: walk(n['e'],n,0,loop)
    walk(root,None,0,False); return res
def nopc(t):
    t=re.sub(r'^#ifdef PC_PORT\n(?:(?!^#).*\n)*?#else\n((?:(?!^#).*\n)*?)#endif.*\n',r'\1',t,flags=re.M)
    t=re.sub(r'^#ifndef PC_PORT\n((?:(?!^#).*\n)*?)(?:#else\n(?:(?!^#).*\n)*?)?#endif.*\n',r'\1',t,flags=re.M)
    return re.sub(r'^#ifdef PC_PORT\n(?:(?!^#).*\n)*?#endif.*\n','',t,flags=re.M)
def scorev(src,func,vs,chunk):
    text=open(vt.ROOT+src,encoding='utf-8').read(); st,end=vt.find_def(text,func); tgt=vt.target(func); r=[]
    for b in range(0,len(vs),chunk):
        ins='';rg=[];line=text[:end].count('\n')+1
        for k,v in enumerate(vs[b:b+chunk]):
            s,_=vt.find_def(v+'\n',func)
            v=v[:s]+re.sub(r'\b'+func+r'\(',func+'__%d('%k,v[s:],count=1); rg.append((line+1,line+v.count('\n')+1)); ins+='\n'+v+'\n'; line+=v.count('\n')+2
        asm,errs=vt.compile_tu(src,text[:end]+ins+text[end:]); bad=set()
        for e in errs:
            l=int(re.match(r'^[^ :]+:(\d+):',e).group(1))
            for k,(x,y) in enumerate(rg):
                if x<=l<=y: bad.add(k)
        fs=vt.functions(asm)
        if not fs.get(func) : 
            if chunk>1: r+=scorev(src,func,vs[b:b+chunk],max(1,chunk//4)); continue
            r+= [9999]*len(vs[b:b+chunk]); continue
        for k in range(len(vs[b:b+chunk])):
            a=fs.get(func+'__%d'%k); r.append(vt.score(a,tgt) if a and k not in bad else 9999)
    return r
def climb(src,func,gens,tag='',maxit=40):
    text=open(vt.ROOT+src,encoding='utf-8').read(); s,e=vt.find_def(text,func); cur=nopc(text[s:e].strip('\n'))
    sc=scorev(src,func,[cur],1)[0]; s0=sc; path=[]; seen=set()
    for it in range(maxit):
        c=[]
        for g in gens:
            for n,v in g(cur):
                h=re.sub(r'\s+','',v)
                if h not in seen: seen.add(h); c.append((n,v))
        if not c: break
        r=scorev(src,func,[v for _,v in c],max(1,min(60,60000//max(1,len(cur)))))
        j=min(range(len(c)),key=lambda j:r[j])
        if r[j]>=sc: break
        sc=r[j]; cur=c[j][1]; path.append('%s=%d'%(c[j][0],sc))
        if sc==0: break
    print(s0,'->',sc,func,src,' '.join(path),flush=True)
    if sc<s0: os.makedirs(vt.ROOT+'local/dt/out',exist_ok=True); open(vt.ROOT+'local/dt/out/'+func+tag+'.c','w',encoding='utf-8').write(cur+'\n')
    return sc
if __name__=='__main__':
    for f in sys.argv[2:]:
        try: climb(sys.argv[1],f,[gen])
        except Exception as ex: print('FAIL',f,type(ex).__name__,str(ex)[:120],flush=True)
