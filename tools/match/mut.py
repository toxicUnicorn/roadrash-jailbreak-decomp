"""mut.py: semantics-preserving source mutations for one C function (text based)."""
import re,sys
sys.path.insert(0,'tools/match'); from tail_try import TOK,P,gen as tailgen,ends
TY=r'(?:(?:const|volatile|register|unsigned|signed|struct|union)\s+)*(?:void|int|char|short|long|[su](?:8|16|32|64)|u_char|u_short|u_long|u_int|[A-Z]\w*)'
KW=set('if else while for do switch case default return break continue goto sizeof'.split())
DECL=re.compile(r'^((?:static\s+)?'+TY+r')\s+(\**\s*\w+(?:\s*\[[^\]]*\])*(?:\s*=.*)?(?:\s*,\s*\**\s*\w+(?:\s*\[[^\]]*\])*(?:\s*=.*?)?)*);$',re.S)
def toks(t): return [(m.group(0),m.start(),m.end()) for m in TOK.finditer(t) if not m.group(0)[0].isspace() and m.group(0)[:2] not in('//','/*')]
def clean(t): return re.sub(r'/\*.*?\*/|//[^\n]*','',t,flags=re.S)
BIN={'*':10,'/':10,'%':10,'+':9,'-':9,'<<':8,'>>':8,'<':7,'>':7,'<=':7,'>=':7,'==':6,'!=':6,'&':5,'^':4,'|':3,'&&':2,'||':1}
ASG={'=','+=','-=','*=','/=','%=','&=','|=','^=','<<=','>>='}
import os
DUP=os.environ.get('DUP')
import os
NARROW=os.environ.get('NARROW')=='1'
CASTP=re.compile(r'\*\((\w+)((?: P32)?\*(?: P32)?\*?)\)\(\(?(?:\(u8\*\))?(\w+)\)? \+ (0x[0-9A-Fa-f]+|\d+)\)')
SC=('s32','u32','s16','u16','u8','s8')
class E:
    """expression parser; nodes carry text spans"""
    def __init__(s,t): s.t=t;s.k=toks(t);s.i=0;s.n=[]
    def pk(s,o=0): return s.k[s.i+o][0] if s.i+o<len(s.k) else None
    def mk(s,k,a,**kw): d=dict(k=k,a=a,b=s.k[s.i-1][2],**kw); s.n.append(d); return d
    def top(s):
        a=s.k[s.i][1]; l=s.asg()
        while s.pk()==',': s.i+=1; r=s.asg(); l=s.mk('comma',a,l=l,r=r)
        return l
    def asg(s):
        a=s.k[s.i][1]; l=s.tern()
        if s.pk() in ASG: o=s.pk(); s.i+=1; r=s.asg(); return s.mk('asg',a,op=o,l=l,r=r)
        return l
    def tern(s):
        a=s.k[s.i][1]; c=s.bin(1)
        if s.pk()=='?':
            s.i+=1; x=s.top(); assert s.pk()==':'; s.i+=1; y=s.tern(); return s.mk('tern',a,c=c,l=x,r=y)
        return c
    def bin(s,p):
        a=s.k[s.i][1]; l=s.un()
        while s.pk() in BIN and BIN[s.pk()]>=p:
            o=s.pk(); s.i+=1; r=s.bin(BIN[o]+1); l=s.mk('bin',a,op=o,l=l,r=r)
        return l
    def un(s):
        a=s.k[s.i][1]; x=s.pk()
        if x in('-','!','~','*','&','++','--','+'):
            s.i+=1; l=s.un(); return s.mk('un',a,op=x,l=l)
        if x=='sizeof':
            s.i+=1; assert s.pk()=='('; s.skip(); return s.mk('num',a)
        if x=='(':
            j=s.i; d=0
            while True:
                y=s.k[j][0]; d+=(y=='(')-(y==')')
                if d==0: break
                j+=1
            txt=s.t[s.k[s.i][2]:s.k[j][1]].strip(); nx=s.k[j+1][0] if j+1<len(s.k) else None
            if re.fullmatch(TY+r'\s*\**',txt) and nx and (re.match(r'\w|\(',nx) or nx in('*','&','-','~','!')) and not(re.fullmatch(r'[A-Z_0-9]+',txt) and nx in('*','&','-')):
                s.i=j+1; l=s.un(); return s.mk('cast',a,ty=txt,l=l)
            s.i+=1; l=s.top(); assert s.pk()==')'; s.i+=1; l=s.mk('par',a,l=l); return s.post(a,l)
        s.i+=1
        l=s.mk('id' if re.match(r'[A-Za-z_]',x) else 'num',a); return s.post(a,l)
    def skip(s):
        d=0
        while True:
            y=s.pk(); d+=(y=='(')-(y==')'); s.i+=1
            if d==0: return
    def post(s,a,l):
        while True:
            x=s.pk()
            if x=='[': s.i+=1; r=s.top(); assert s.pk()==']'; s.i+=1; l=s.mk('idx',a,l=l,r=r)
            elif x=='(':
                s.i+=1; ar=[]
                while s.pk()!=')':
                    ar.append(s.asg())
                    if s.pk()==',': s.i+=1
                s.i+=1; l=s.mk('call',a,l=l,ar=ar)
            elif x in('->','.'): s.i+=2; l=s.mk('mem',a,op=x,l=l,f=s.k[s.i-1][0])
            elif x in('++','--'): s.i+=1; l=s.mk('post',a,op=x,l=l)
            else: return l
def parse(t):
    try:
        e=E(t); r=e.top()
        return (r,e.n) if e.i==len(e.k) else (None,[])
    except Exception: return None,[]
W=lambda v:r'(?<![\w.])(?<!->)'+v+r'\b'
def ids(t): return set(re.findall(r'(?<![\w.])(?<!->)[A-Za-z_]\w*',t))
def cnt(t,v): return len(re.findall(W(v),t))
def sub(t,v,x): return re.sub(W(v),lambda m:x,t)
def dcl(st,v): return st+('' if st.endswith('*') else ' ')+v
class F:
    def __init__(s,body):
        s.o=body.index('{',body.index(')')); s.head=body[:s.o]; s.t=body[s.o:]; s.root=P(s.t).stmt()
        s.loc={}; s.blocks=[]; s.st=[]; s.decls=[]
        for m in re.finditer(r'('+TY+r')\s+(\**)\s*(\w+)\s*(?=[,)])',s.head[s.head.index('('):]): s.loc[m.group(3)]=m.group(1)+' '+m.group(2)
        def walk(n,loops):
            n['lp']=loops; s.st.append(n)
            if n['k']=='block':
                s.blocks.append(n)
                for c in n['c']:
                    c['up']=n; x=clean(s.S(c)).strip() if c['k']=='s' else ''
                    m=DECL.match(x) if c['k']=='s' else None
                    if m and m.group(1).split()[0] not in KW:
                        c['k']='decl'; q=s.decl1(x)
                        if q: c['st'],c['v'],c['init'],c['arr']=q
                        for nm in re.findall(r'(?:^|,)\s*(\**)\s*(\w+)\s*(\[)?',m.group(2)): s.loc[nm[1]]=m.group(1)+' '+nm[0]+('[]' if nm[2] else '')
                        s.decls.append(c)
                    walk(c,loops)
            elif n['k']=='if':
                walk(n['t'],loops)
                if n['e']: walk(n['e'],loops)
            elif n['k'] in('for','while','do'): walk(n['t'],loops+[n])
            elif n['k']=='switch': walk(n['t'],loops)
        walk(s.root,[])
        s.addr=set(re.findall(r'(?<![\w)\]&])\s*&\s*\(?(\w+)\b(?!\s*(?:->|\[))',clean(s.t)))
    def S(s,n): return s.t[n['a']:n['b']]
    def decl1(s,x):
        m=re.match(r'^((?:static\s+)?'+TY+r')\s+(\**)\s*(\w+)\s*((?:\[[^\]]*\]\s*)*)(?:=\s*(.*))?;$',x,re.S)
        if not m or m.group(5) and (parse(m.group(5))[0] or {'k':'comma'})['k']=='comma' or m.group(5) is None and ',' in x: return None
        return (m.group(1)+' '+m.group(2)).strip(),m.group(3),m.group(5),m.group(4)
    def rep(s,es):
        t=s.t
        for a,b,x in sorted(es,key=lambda e:(-e[0],-e[1])): t=t[:a]+x+t[b:]
        return s.head+t
    def eff(s,n):
        if n['k'] in('if','for','while','do','block','switch'): return s.effc(n)
        return s.eff1(n)
    def effc(s,n):
        """effects of a compound statement; None when control can leave it"""
        if re.search(r'\b(return|goto|asm|break|continue|case|default)\b|\bgte_|\w+:(?!:)\s',clean(s.S(n)).replace('?',' ')) and (re.search(r'\b(return|goto|asm|break|continue)\b|\bgte_',clean(s.S(n)))): return None
        r=set();w=set();mr=set();mw=set();call=False; todo=[]
        def ex(x):
            for y in x.split(';'):
                if not y.strip(): continue
                e=s.eff1(dict(k='s',txt=y+';'))
                if e is None: return False
                todo.append(e)
            return True
        if n['k']=='block':
            for c in n['c']: todo.append(s.eff(c))
        else:
            if not ex(s.t[n['q'][0]:n['q'][1]]): return None
            todo.append(s.eff(n['t']))
            if n.get('e'): todo.append(s.eff(n['e']))
        if any(e is None for e in todo): return None
        for e in todo: r|=e[0];w|=e[1];mr|=e[2];mw|=e[3];call|=e[4]
        return r,w,mr,mw,call
    def eff1(s,n):
        """(locals read, locals written, memory read, memory written, call) or None"""
        x=clean(n['txt'] if 'txt' in n else s.S(n)); r=set(); w=set(); mr=set(); mw=set(); call=False
        if n['k'] not in('s','decl') or re.match(r'(return|break|continue|goto|asm|__asm__)\b',x) or re.search(r'\b(gte_|asm|MTC2|CTC2)',x): return None
        if n['k']=='decl':
            if 'v' not in n: return None
            w.add(n['v'])
            if not n['init']: return r,w,mr,mw,False
            x=n['v']+' = '+n['init']+';'
        e,ns=parse(x.rstrip(';'))
        if e is None: return None
        tg=set()
        def lhs(l,both):
            while l['k']=='par': l=l['l']
            if not both: tg.add(id(l))
            v=x[l['a']:l['b']]
            if l['k']=='id': (w if v in s.loc else mw).add(v)
            elif l['k']=='mem': mw.add('.'+l['f'])
            else: mw.add('*')
        for q in ns:
            if q['k']=='asg': lhs(q['l'],q['op']!='=')
            if q['k']=='post' or q['k']=='un' and q['op'] in('++','--'): lhs(q['l'],True)
            if q['k']=='call': call=True
        for q in ns:
            if id(q) in tg: continue
            if q['k']=='id':
                v=x[q['a']:q['b']]
                if v in s.loc: r.add(v)
                elif not v.isupper(): mr.add(v)
            if q['k']=='mem': mr.add('.'+q['f'])
            if q['k']=='idx' or q['k']=='un' and q['op']=='*': mr.add('*')
        return r,w,mr,mw,call
    def indep(s,x,y):
        if x is None or y is None or x[1]&(y[0]|y[1]) or y[1]&x[0]: return False
        if (x[1]|y[1]|x[0]|y[0])&s.addr and (x[4] or y[4]): return False
        if x[4] and (y[4] or y[2] or y[3]) or y[4] and (x[2] or x[3]): return False
        return not(x[3]&(y[2]|y[3]) or y[3]&x[2])
def neg(q):
    q=q.strip(); e,ns=parse(q)
    if e and e['k']=='bin' and e['op'] in('==','!=','<','>','<=','>='):
        o={'==':'!=','!=':'==','<':'>=','>=':'<','>':'<=','<=':'>'}[e['op']]
        return q[:e['l']['b']]+' '+o+' '+q[e['r']['a']:]
    if e and e['k']=='un' and e['op']=='!':
        x=q[e['l']['a']:e['l']['b']]; return x[1:-1] if e['l']['k']=='par' else x
    return '!'+q if re.fullmatch(r'\w+',q) else '!(%s)'%q
def mutations_body(body):
    res=[]
    try: f=F(body)
    except Exception: return res
    t=f.t; S=f.S; add=lambda nm,es: res.append((nm,f.rep(es)))
    ln=lambda a:t[:a].count('\n')+1
    nt=0
    while re.search(r'\bt_%d\b'%nt,t): nt+=1
    new='t_%d'%nt
    deliver=lambda bl,d:(bl['a']+1,bl['a']+1,'\n'+d)
    asn=lambda n:re.match(r'^([^=;]+?) = ([^=;]+);$',clean(S(n)).strip()) if n['k']=='s' else None
    for bl in f.blocks:
        c=bl['c']; ef=[f.eff(x) for x in c]
        for i in range(len(c)):
            if ef[i] is None or c[i]['k'] not in('s','decl'): continue
            isd=c[i]['k']=='decl'
            for dr in(1,-1):
                j=i+dr; n=0
                while 0<=j<len(c) and n<12:
                    o=c[j]
                    if o['k']=='label' or not f.indep(ef[i],ef[j]) or isd!=(o['k']=='decl'): break
                    n+=1
                    if n in(1,2,3,4,6,8,12) and not(dr==-1 and n==1):
                        x=S(c[i])
                        add('mv%d%+d'%(ln(c[i]['a']),n*dr),[(c[i]['a'],c[i]['b'],''),(o['b'],o['b'],'\n'+x) if dr==1 else (o['a'],o['a'],x+'\n')])
                    j+=dr
        for i in range(len(c)-1):     # sink: `S; if (c) A` -> `if (c) { ..S.. } else { S }`
            n=c[i+1]
            if c[i]['k']!='s' or n['k']!='if' or ef[i] is None or n['t']['k']!='block': continue
            qe=f.eff1(dict(k='s',txt=t[n['q'][0]:n['q'][1]]+';')) if 'q' in n else None
            if qe is None or not f.indep(ef[i],qe): continue
            x=S(c[i]); dl=(c[i]['a'],c[i]['b'],'')
            if not n['e']: el=(n['b'],n['b'],' else {\n%s\n}'%x)
            elif n['e']['k']=='block': el=(n['e']['a']+1,n['e']['a']+1,'\n'+x)
            else: el=(n['e']['a'],n['e']['b'],'{\n%s\n%s\n}'%(x,S(n['e'])))
            for p_,y in enumerate(n['t']['c']):
                if y['k']!='decl': add('sink%d:%d'%(ln(c[i]['a']),p_),[dl,(y['a'],y['a'],x+'\n'),el])
                z=f.eff(y)
                if z is None or not f.indep(ef[i],z) or p_>8: break
            else: add('sink%d:e'%ln(c[i]['a']),[dl,(n['t']['b']-1,n['t']['b']-1,x+'\n'),el])
        for i in range(1,len(c)):
            if 1: break
            h=c[i-1]; x=clean(S(h)); r,w=ef[i][:2]
            if ef[i][2] or ef[i][3] or ef[i][4] or w&ids(x) or any(re.search(W(v)+r'\s*([-+*/&|^]|<<|>>)?=[^=]|\b'+v+r'(\+\+|--)',x) for v in r) or re.search(r'\b(return|goto|break|continue)\b',x): continue
            add('hoist%d'%ln(c[i]['a']),[(c[i]['a'],c[i]['b'],''),(h['a'],h['a'],S(c[i])+'\n')])
        for i in range(len(c)-1):
            m1=asn(c[i]);m2=asn(c[i+1])
            if not m1 or not m2: continue
            mo=re.match(r'^'+re.escape(m1.group(1))+r' ([-+*&|^]|<<|>>)= ([^;]+);$',clean(S(c[i+1])).strip()) if False else None
            if m1.group(2)==m2.group(2) and '(' not in m1.group(2):
                add('ch%d'%ln(c[i]['a']),[(c[i]['a'],c[i+1]['b'],'%s = %s = %s;'%(m1.group(1),m2.group(1),m1.group(2)))])
                add('chr%d'%ln(c[i]['a']),[(c[i]['a'],c[i+1]['b'],'%s = %s = %s;'%(m2.group(1),m1.group(1),m1.group(2)))])
            v=m1.group(1)
            if re.fullmatch(r'\w+',v) and v in f.loc and cnt(m2.group(2),v)==1 and cnt(m2.group(1),v)==0:
                add('va%d'%ln(c[i]['a']),[(c[i]['a'],c[i+1]['b'],'%s = %s;'%(m2.group(1),sub(m2.group(2),v,'(%s = %s)'%(v,m1.group(2)))))])
        for i in range(len(c)-1):
            m1=asn(c[i])
            if not m1 or not re.fullmatch(r'\w+',m1.group(1)) or m1.group(1) not in f.loc or '//' in S(c[i+1]): continue
            v=m1.group(1); o=c[i+1]; x=clean(S(o)).strip()
            mo=re.match(r'^'+v+r' ([-+*&|^]|<<|>>)= ([^;]+);$',x)
            if mo and not cnt(mo.group(2),v): add('fuse%d'%ln(c[i]['a']),[(c[i]['a'],o['b'],'%s = (%s) %s (%s);'%(v,m1.group(2),mo.group(1),mo.group(2)))])
            # assignment inside the condition / the first use of the next statement
            if o['k'] in('if','switch'): lo,hi=o['q']
            elif o['k']=='s' and not asn(o): lo,hi=o['a'],o['b']
            else: continue
            q=t[lo:hi]; m=re.search(W(v),q)
            if m and not re.match(r'\s*([-+*/&|^]|<<|>>)?=[^=]|\s*(\+\+|--)',q[m.end():]) and not re.search(r'&&|\|\||\?|\(',q[:m.start()].replace('((','')): add('emb%d'%ln(c[i]['a']),[(c[i]['a'],c[i]['b'],''),(lo+m.start(),lo+m.end(),'(%s = %s)'%(v,m1.group(2)))])
    # psplit: a parameter gets a variable of its own from an assignment in the outer block on
    for m in re.finditer(r'('+TY+r')\s*(\**)\s*\b(\w+)\s*(?=[,)])',f.head[f.head.index('('):]):
        v=m.group(3); st=m.group(1)+' '+m.group(2) if m.group(2) else m.group(1)
        if v in f.addr: continue
        for c_ in f.root['c']:
            x=clean(S(c_)).strip() if c_['k']=='s' else ''
            q=re.match(re.escape(v)+r'\s*([-+*/&|^]|<<|>>)?=([^=].*);$',x,re.S)
            if not q or cnt(t[c_['b']:],v)==0: continue
            r_='%s = %s;'%(new,q.group(2).strip()) if not q.group(1) else '%s = %s %s (%s);'%(new,v,q.group(1),q.group(2).strip())
            add('psplit:%s@%d'%(v,ln(c_['a'])),[(1,1,'\n'+dcl(st,new)+';'),(c_['a'],c_['b'],r_),(c_['b'],len(t),sub(t[c_['b']:],v,new))])
    for n in f.st:
        if n['k']=='s':
            x=clean(S(n)).strip(); e,ns=parse(x.rstrip(';'))
            if e and e['k']=='asg':
                g=lambda q:x[q['a']:q['b']]; L=g(e['l']); R=g(e['r']); y=e['r']
                z=y
                while z['k']=='par': z=z['l']
                if e['op']=='=' and e['l']['k']=='id' and L in f.loc and z['k']=='bin' and z['op'] in('+','-','*','&','|','^','<<','>>','/','%','<','>','<=','>=','==','!=') and n.get('up'):
                    a_,b_=g(z['l']),g(z['r'])
                    if not cnt(b_,L): ex_='%s = %s;\n%s = %s %s %s;'%(L,a_,L,L,z['op'],b_); add('two%d'%ln(n['a']),[(n['a'],n['b'],ex_)]) if a_!=L else None
                    if not cnt(a_,L) and z['op'] in('+','*','&','|','^') and b_!=L: add('twr%d'%ln(n['a']),[(n['a'],n['b'],'%s = %s;\n%s = %s %s %s;'%(L,b_,L,L,z['op'],a_))]); add('tws%d'%ln(n['a']),[(n['a'],n['b'],'%s = %s;\n%s = %s %s %s;'%(L,b_,L,a_,z['op'],L))])
                if e['op']=='=' and y['k']=='asg' and y['op']=='=':
                    L2=g(y['l']); R2=g(y['r'])
                    for z in('%s = %s;\n%s = %s;'%(L2,R2,L,L2),'%s = %s;\n%s = %s;'%(L2,R2,L,R2),'%s = %s;\n%s = %s;'%(L,R2,L2,R2)): add('unch%d'%ln(n['a']),[(n['a'],n['b'],z if n.get('up') else '{'+z+'}')])
                elif e['op']!='=' and '(' not in L and '++' not in L: add('op%d'%ln(n['a']),[(n['a'],n['b'],'%s = %s %s %s;'%(L,L,e['op'][:-1],'(%s)'%R if y['k'] in('bin','tern') else R))])
                elif e['op']=='=' and y['k']=='bin' and y['op'] in('+','-','*','&','|','^','<<','>>') and g(y['l'])==L: add('op%d'%ln(n['a']),[(n['a'],n['b'],'%s %s= %s;'%(L,y['op'],g(y['r'])))])
        if n['k']!='decl' or 'v' not in n or n['arr'] or 'static' in n['st']: continue
        bl=n['up']; v=n['v']; i=bl['c'].index(n); j=i
        while j+1<len(bl['c']) and bl['c'][j+1]['k']=='decl': j+=1
        if n['init']:
            if all(not cnt(S(d),v) for d in bl['c'][i+1:j+1]):
                add('spl%d'%ln(n['a']),[(n['a'],n['b'],dcl(n['st'],v)+';'),(bl['c'][j]['b'],bl['c'][j]['b'],'\n%s = %s;'%(v,n['init']))])
        else:
            if j+1<len(bl['c']) and bl['c'][j+1]['k']=='s':
                m=re.match(r'^'+v+r' = (.*);$',clean(S(bl['c'][j+1])).strip(),re.S)
                if m: add('join%d'%ln(n['a']),[(n['a'],n['b'],''),(bl['c'][j+1]['a'],bl['c'][j+1]['b'],dcl(n['st'],v)+' = '+m.group(1)+';')])
            for b2 in f.blocks:
                if b2 is bl or not(b2['a']>bl['a'] and b2['b']<=bl['b']): continue
                inn=t[b2['a']:b2['b']]
                if cnt(inn,v) and cnt(inn,v)==cnt(t[bl['a']:bl['b']],v)-1:
                    k=re.search(W(v)+r'(\s*=[^=])?',clean(inn))
                    if k.group(1) or not b2['lp']: add('inblk%d:%s'%(ln(b2['a']),v),[(n['a'],n['b'],''),deliver(b2,dcl(n['st'],v)+';')])
        if v in f.addr: continue
        wd=lambda y:int(re.sub(r'\D','',y) or 32)
        if n['st'] in SC+('int',) or n['st'].startswith('__typeof__'):
            for ty in SC:
                if n['st']!=ty and not(not NARROW and v.startswith('t_') and wd(ty)<(wd(n['st']) if n['st'] in SC else 32)): add('ty:%s:%s'%(v,ty),[(n['a'],n['b'],ty+' '+v+(' = '+n['init'] if n['init'] else '')+';')])
        for b2 in f.blocks:
            if not(b2['a']>=bl['a'] and b2['b']<=bl['b']): continue
            c=b2['c']; an=[i for i,x in enumerate(c) if x['k']=='s' and re.match(v+r'\s*=[^=]',clean(S(x)).strip()) and cnt(clean(S(x)),v)==1]
            for q,i in enumerate(an):
                a=c[i]['a']
                if q+1<len(an): e=c[an[q+1]]['a']
                else:
                    if b2 is bl: e=b2['b']
                    else:
                        if re.search(r'\b(continue|break|goto)\b',t[a:b2['b']]): continue
                        bad=False
                        for lo,hi in [(b2['b'],bl['b'])]+([(b2['lp'][0]['a'],b2['lp'][0]['b'])] if b2['lp'] else []):
                            m=re.search(W(v)+r'(\s*=[^=])?',t[lo:hi]); bad|=bool(m and not m.group(1))
                        if bad: continue
                        e=b2['b']
                if cnt(t[n['b']:a]+t[e:bl['b']],v)<1 or re.search(r'\b(case|goto|default)\b',t[a:e]): continue
                add('split:%s@%d'%(v,ln(a)),[(a,e,sub(t[a:e],v,new)),(n['b'],n['b'],'\n'+dcl(n['st'],new)+';')])
        for d in f.decls:
            if d is n or 'v' not in d or d['arr'] or not(d['up'] is bl or d['up']['a']<=bl['a'] and bl['b']<=d['up']['b']) or d['st']!=n['st'] and not(d['st'] in ('s32','u32') and (n['st'] in SC or n['st']=='int')) or d['v'] in f.addr or n['init']: continue
            u=d['v']; lo=max(n['b'],d['b']); A=[m.start() for m in re.finditer(W(u),t) if m.start()>lo]; B=[m.start() for m in re.finditer(W(v),t) if m.start()>lo]
            if A and B and A[-1]<B[0] and re.match(v+r'\s*=[^=]',t[B[0]:]): add('merge:%s>%s'%(v,u),[(n['a'],n['b'],'')]+[(b,b+len(v),u) for b in B])
            elif A and B and re.match(v+r'\s*=[^=]',t[B[0]:]):   # interleaved lives
                ok=True
                for b in B:
                    nx=[q for q in A if q>b]; pa=[q for q in A if q<b]; lo2=pa[-1] if pa else 0
                    pv=[q for q in B if q>lo2]
                    if not re.match(v+r'\s*=[^=]',t[pv[0]:]): ok=False; break
                    if nx:
                        m=re.match(u+r'\s*=([^=][^;]*);',t[nx[0]:])
                        if not m or cnt(m.group(1),u): ok=False; break
                if ok: add('merge:%s>%s'%(v,u),[(n['a'],n['b'],'')]+[(b,b+len(v),u) for b in B])
    for bl in f.blocks:
        c=bl['c']
        for i,n in enumerate(c):
            m=re.match(r'^(\w+)\s*=\s*([^=].*);$',clean(S(n)).strip(),re.S) if n['k']=='s' else None
            if not m or m.group(1) not in f.loc or m.group(1) in f.addr: continue
            v,x=m.groups(); e0=f.eff(n)
            if e0 is None or v in e0[0] or e0[1]!={v}: continue
            rest=t[n['b']:bl['b']]; us=[]; ok=True
            for m2 in re.finditer(W(v)+r'(\s*(?:[-+*/%&|^]|<<|>>)?=[^=]|\s*(?:\+\+|--))?',rest):
                if m2.group(1): ok=m2.group(1).strip().startswith('='); break
                us.append(n['b']+m2.start())
            if us and ok and len(us)<=4 and len(x)<80 and (len(us)==1 or not e0[4]):
                px=x if re.fullmatch(r'[\w>.]+(->\w+|\.\w+)*|\w+\(.*\)',x) else '('+x+')'; last=us[-1]
                for o in c[i+1:]:
                    if o['a']>last: break
                    if o['k']=='if' and o['q'][1]>last: break
                    eo=f.eff(o)
                    if eo is None: ok=False;break
                    if o['b']>last: break
                    if eo[1]&e0[0] or eo[3]&e0[2] or eo[4] and(e0[2] or e0[4]) or e0[4] and(eo[2] or eo[3]): ok=False;break
                if ok:
                    if not bl['lp'] and cnt(rest,v)==len(us) and not cnt(t[bl['b']:],v) or re.match(r'\s*=[^=]',rest[us[-1]-n['b']+len(v):]) is None and cnt(rest,v)>len(us): add('inl%d:%s'%(ln(n['a']),v),[(n['a'],n['b'],'')]+[(u,u+len(v),px) for u in us])
                    elif cnt(t,v)-1==len(us)+1: add('inl%d:%s'%(ln(n['a']),v),[(n['a'],n['b'],'')]+[(u,u+len(v),px) for u in us])
                    if len(us)>1:
                        for u in us: add('inp%d:%s'%(ln(n['a']),v),[(u,u+len(v),px)])
            if len(x)>2 and not re.fullmatch(r'\d+|0x\w+',x):
                q=re.search(re.escape(x)+r'(?!\w)(?!->)',rest)
                if q and re.search(r'\w$|\)$',x): add('cse%d'%ln(n['a']),[(n['b']+q.start(),n['b']+q.end(),v)])
    spans=[]
    for n in f.st:
        x=S(n)
        if n['k'] in('s','decl'):
            if '//' in x or '/*' in x or re.match(r'(break|continue|goto)\b|return;',x): continue
            if n['k']=='s': m=re.match(r'return\b',x); spans.append((n['a']+(m.end() if m else 0),n['b']-1,n))
            elif n.get('init') and not n['arr']: spans.append((n['a']+x.index('=')+1,n['b']-1,n))
        elif n['k'] in('if','while','switch','do'): spans.append((n['q'][0],n['q'][1],n))
        elif n['k']=='for':
            o=n['q'][0]
            for x in t[n['q'][0]:n['q'][1]].split(';'):
                if x.strip(): spans.append((o,o+len(x),n))
                o+=len(x)+1
    for a,b,n in spans:
        x=t[a:b]; e,ns=parse(x)
        if e is None: continue
        L=ln(a); g=lambda q:x[q['a']:q['b']]
        def pr(z,p,rr=False): return '('+g(z)+')' if z['k'] in('tern','asg','comma') or z['k']=='bin' and (BIN[z['op']]<p or rr and BIN[z['op']]==p) else g(z)
        for q in ns:
            A=a+q['a'];B=a+q['b']; ex=lambda nm,z:add(nm+str(L),[(A,B,z)])
            if q['k']=='bin':
                l,r,o=g(q['l']),g(q['r']),q['op']; p=BIN[o]; z=q['l']
                if o in('+','*','&','|','^','==','!=') and not(re.search(r'\w\s*\(',l) and re.search(r'\w\s*\(',r)): ex('cm','%s %s %s'%(pr(q['r'],p),o,pr(z,p,True)))
                if o in('<','>','<=','>='): ex('cmr','%s %s %s'%(pr(q['r'],7),{'<':'>','>':'<','<=':'>=','>=':'<='}[o],pr(z,7,True)))
                if o in('<','>=') and re.fullmatch(r'\d+',r) and int(r)>0: ex('cst','%s %s %d'%(l,'<=' if o=='<' else '>',int(r)-1))
                if o in('>','<=') and re.fullmatch(r'\d+',r): ex('cst','%s %s %d'%(l,'>=' if o=='>' else '<',int(r)+1))
                if o in('+','*','|','&') and z['k']=='bin' and z['op']==o:
                    ex('as','%s %s (%s %s %s)'%(g(z['l']),o,g(z['r']),o,r)); ex('at','%s %s %s %s %s'%(g(z['l']),o,pr(q['r'],p,True),o,g(z['r'])))
                if o=='+' and q['r']['k']=='par' and q['r']['l']['k']=='bin' and q['r']['l']['op'] in('+','-'): ex('au',l+' + '+r[1:-1])
                if o=='-' and z['k']=='bin' and z['op'] in('+','-'): ex('av','%s - %s %s %s'%(g(z['l']),pr(q['r'],9,True),z['op'],g(z['r'])))
                if o=='-' and z['k']=='bin' and z['op']=='-': ex('aw','%s - (%s + %s)'%(g(z['l']),g(z['r']),r))
                if o=='*' and r in('2','4','8','16','32','64','128','256'): ex('sh','(%s << %d)'%(l,int(r).bit_length()-1))
                if o=='*' and r in('3','5','9') and not re.search(r'\w\s*\(',l): k_=str(int(r)-1); ex('m5','(%s * %s + %s)'%(l,k_,l)); ex('m6','(%s + %s * %s)'%(l,l,k_))
                if o=='<<' and re.fullmatch(r'\d',r): ex('sh','(%s * %d)'%(pr(z,10),1<<int(r)))
                if o in('!=','==') and r in('0','NULL') and q is e and n['k'] in('if','while','do'): ex('z',('' if o=='!=' else '!')+(l if z['k']!='bin' else '(%s)'%l))
                if o=='+' and z['k']=='id' and (f.loc.get(l,'').endswith('*') or re.match(r'g[A-Z]',l)): ex('xi','&%s[%s]'%(l,r))
            if q['k']=='un' and q['op']=='&' and q['l']['k']=='idx': z=q['l']; ex('ix','(%s + %s)'%(g(z['l']),pr(z['r'],9,True)))
            if q['k']=='cast' and q['ty'] in SC: ex('nc',g(q['l']))
            if q['k']=='call' and g(q['l']) in('ABS','ABS_BR','abs') and len(q['ar'])==1:
                for z in('ABS','ABS_BR','abs'):
                    if z!=g(q['l']): ex('abs','%s(%s)'%(z,g(q['ar'][0])))
            if q['k']=='call' and g(q['l']) in('CLAMP0','Clamp0'): ex('clm',('Clamp0' if g(q['l'])=='CLAMP0' else 'CLAMP0')+'('+', '.join(g(z) for z in q['ar'])+')')
            if q['k']=='tern': ex('tn','%s ? %s : %s'%(neg(g(q['c'])),g(q['r']),g(q['l'])))
            if n['k'] not in('s','if','switch') or q is e or q['k'] not in('mem','bin','par','idx','call','cast','un','id') or n.get('up') is None: continue
            y=g(q); pre=x[:q['a']]; aft=x[q['b']:]
            if q['k']=='un' and q['op'] in('++','--','&'): continue
            if q['k']=='id' and (y in f.loc or y.isupper() or re.match(r'\s*[(.]',aft)) or q['k']=='par' and re.match(r'\s*(->|\.)',aft) and False: continue
            if re.search(r'&&|\|\||\?',pre) or re.search(r'[^=!<>]=[^=]|\+\+|--',y) or re.match(r'\s*\.',aft): continue
            if re.match(r'\s*([-+*/|&^]|<<|>>)?=[^=]|\s*(\+\+|--)',aft) or re.search(r'(^|[(,=])\s*&\s*$',pre): continue
            if q['k']=='par': y=y[1:-1]
            al=[m.start() for m in re.finditer(re.escape(g(q))+r'(?!\w)',x)]; bl=n['up']
            for ty in ['__typeof__(%s)'%y]+(['s32'] if q['k'] in('mem','idx','cast','un') else [])+(['u8','u16'] if NARROW and q['k'] in('bin','mem','idx','cast') else []):
                if '__typeof__' in ty and any(v in f.loc and any(d.get('v')==v and d['a']>bl['a'] for d in f.decls) for v in ids(y)):
                    if q['k'] in('mem','idx','cast','un'): continue
                    ty='s32'
                d=deliver(bl,ty+' '+new+';'); s0=(n['a'],n['a'],'%s = %s;\n'%(new,y))
                add('ex%d'%L,[d,s0,(A,B,new)])
                if len(al)>1: add('exa%d'%L,[d,s0]+[(a+p,a+p+len(g(q)),new) for p in al])
    # ---- forms the compiler itself produces: count-down loops, derived induction variables, cached values
    for n in f.st:
        if n['k']=='for':
            q=[z.strip() for z in t[n['q'][0]:n['q'][1]].split(';')]
            if len(q)==3:
                m=re.match(r'^(\w+) = (\w+)$',q[0]); m2=re.match(r'^(\w+) (>=|>) (-?\d+)$',q[1]) or re.match(r'^(\w+) (!=) (-1|0)$',q[1])
                if m and m2 and m.group(1)==m2.group(1) and q[2] in(m.group(1)+'--','--'+m.group(1)):
                    v=m.group(1); lo=int(m2.group(3))+(m2.group(2)!='>='); hi=m.group(2)
                    for up in('%s = %d; %s <= %s; %s++'%(v,lo,v,hi,v),'%s = %d; %s < %s; %s++'%(v,lo,v,str(int(hi)+1) if hi.isdigit() else hi+' + 1',v)): add('rev%d'%ln(n['a']),[(n['q'][0],n['q'][1],up)])
                m=re.match(r'^(\w+) = 0$',q[0]); m2=re.match(r'^(\w+) < (\d+)$',q[1])
                if m and m2 and m.group(1)==m2.group(1) and q[2]==m.group(1)+'++': add('rev%d'%ln(n['a']),[(n['q'][0],n['q'][1],'%s = %d; %s >= 0; %s--'%(m.group(1),int(m2.group(2))-1,m.group(1),m.group(1)))])
                a_=[z.strip() for z in q[0].split(',')]; b_=[z.strip() for z in q[2].split(',')]
                mi=[re.match(r'^(\w+)\+\+$',z) for z in b_]; mi=[z.group(1) for z in mi if z]
                for z in b_:
                    m=re.match(r'^(\w+) \+= (\d+)$',z) or re.match(r'^(\w+)(\+\+)$',z)
                    for i0 in mi:
                        if m and m.group(1)!=i0 and '('+i0 not in q[0]:
                            v=m.group(1); st=[re.match('^'+v+r' = (.+)$',y) for y in a_]; st=[y.group(1) for y in st if y]
                            if not st or (i0+' = 0') not in a_: continue
                            e=i0 if m.group(2)=='++' else '%s * %s'%(i0,m.group(2)); e='(%s + %s)'%(st[0],e) if st[0]!='0' else '(%s)'%e
                            add('div%d:%s'%(ln(n['a']),v),[(n['q'][0],n['q'][1],'%s; %s; %s'%(', '.join(y for y in a_ if not y.startswith(v+' =')),sub(q[1],v,e),', '.join(y for y in b_ if y!=z))),(n['t']['a'],n['t']['b'],sub(S(n['t']),v,e))])
    for v in f.loc:
        if v in f.addr or f.loc[v].endswith(']'): continue
        w=[n for n in f.st if n['k'] in('s','decl') and (n['k']=='decl' and n.get('v')==v and n['init'] or n['k']=='s' and re.match(v+r'\s*=[^=]',clean(S(n)).strip()))]
        if len(w)!=1 or re.search(r'(\+\+|--)'+v+r'\b|\b'+v+r'(\+\+|--| ([-+*/&|^]|<<|>>)=)',t): continue
        n=w[0]; x=n['init'] if n['k']=='decl' else re.match(r'^\w+\s*=\s*(.*);$',clean(S(n)).strip(),re.S).group(1)
        if len(x)>100 or cnt(x,v) or re.search(r'=(?!=)|\+\+|--',re.sub('[=!<>]=','',x)): continue
        us=[m.start() for m in re.finditer(W(v),t) if not(n['a']<=m.start()<n['b']) and not any(d.get('v')==v and d['a']<=m.start()<d['b'] for d in f.decls)]
        if us and len(us)<=40: 
            px=x if re.fullmatch(r'\w+(->\w+|\.\w+)*|\w+\([^()]*\)',x) else '('+x+')'
            if x.startswith('&') and all(t[u+len(v):u+len(v)+2]=='->' for u in us):
                add('inx:'+v,[(n['a'],n['b'],'' if n['k']=='s' else dcl(n['st'],v)+';')]+[(u,u+len(v)+2,x[1:]+'.') for u in us])
            add('inx:'+v,[(n['a'],n['b'],'' if n['k']=='s' else dcl(n['st'],v)+';')]+[(u,u+len(v),px) for u in us])
    for n in f.st:
        L=ln(n['a']); ex=lambda nm,z:add(nm+str(L),[(n['a'],n['b'],z)])
        if n['k']=='if':
            q=t[n['q'][0]:n['q'][1]]; up=n.get('up'); br=lambda m:S(m) if m['k']=='block' else '{\n'+S(m)+'\n}'
            if n['e']:
                T=br(n['t']);E_=br(n['e']); ex('inv','if (%s) %s else %s'%(neg(q),E_,T))
                if ends(t,n['t']) and up and not any(d['up'] is n['e'] for d in f.decls): ex('noelse','if (%s) %s\n%s'%(q,T,E_[1:-1]))
                m1=re.match(r'^(\w+) = ([^;]+);$',clean(T).strip('{} \n\t'));m2=re.match(r'^(\w+) = ([^;]+);$',clean(E_).strip('{} \n\t'))
                if up and m1 and m2 and m1.group(1)==m2.group(1) and m1.group(1) in f.loc:
                    v=m1.group(1)
                    if not cnt(q+m1.group(2),v): ex('pre','%s = %s;\nif (%s) {\n%s = %s;\n}'%(v,m2.group(2),q,v,m1.group(2)))
                    if not cnt(q+m2.group(2),v): ex('prf','%s = %s;\nif (%s) {\n%s = %s;\n}'%(v,m1.group(2),neg(q),v,m2.group(2)))
                    ex('tern','%s = (%s) ? %s : %s;'%(v,q,m1.group(2),m2.group(2)))
            else:
                if n['t']['k']=='block' and len(n['t']['c'])==1 and n['t']['c'][0]['k']=='if' and not n['t']['c'][0]['e']:
                    m=n['t']['c'][0]; ex('and','if ((%s) && (%s)) %s'%(q,t[m['q'][0]:m['q'][1]],S(m['t'])))
                d=0; tk=toks(q)
                if not any(z[0] in('||','?') for z in tk):
                    for z in tk:
                        d+=(z[0] in '([')-(z[0] in ')]')
                        if z[0]=='&&' and d==0: ex('nand','if (%s) {\nif (%s) %s\n}'%(q[:z[1]],q[z[2]:],S(n['t'])))
                if up and up['c'][-1] is n and n['lp'] and n['lp'][-1]['t'] is up and n['t']['k']=='block' and not any(d['up'] is n['t'] for d in f.decls): ex('cont','if (%s) continue;\n%s'%(neg(q),S(n['t'])[1:-1]))
                if up:
                    i=up['c'].index(n); m1=re.match(r'^(\w+) = ([^;]+);$',clean(S(n['t'])).strip('{} \n\t')); m2=asn(up['c'][i-1]) if i else None; v=m1.group(1) if m1 else None
                    if m1 and m2 and m2.group(1)==v and v in f.loc and not cnt(q+m1.group(2),v): add('post%d'%L,[(up['c'][i-1]['a'],n['b'],'if (%s) {\n%s = %s;\n} else {\n%s = %s;\n}'%(q,v,m1.group(2),v,m2.group(2)))])
        w=lambda z:z if n.get('up') else '{'+z+'}'
        if n['k']=='for':
            q=[z.strip() for z in t[n['q'][0]:n['q'][1]].split(';')]; T=S(n['t']); T=T[1:-1] if n['t']['k']=='block' else T
            if len(q)!=3: continue
            if 'continue' not in T:
                ini=q[0]+';\n' if q[0] else ''; inc='\n'+q[2]+';' if q[2] else ''
                ex('fw',w('%swhile (%s) {%s%s\n}'%(ini,q[1] or '1',T,inc)))
                if q[1]: ex('fd',w('%sdo {%s%s\n} while (%s);'%(ini,T,inc,q[1]))); ex('fi',w('%sif (%s) {\ndo {%s%s\n} while (%s);\n}'%(ini,q[1],T,inc,q[1])))
            if q[0] and n.get('up'): ex('fo','%s;\nfor (; %s; %s) %s'%(q[0],q[1],q[2],S(n['t'])))
            for j in(0,2):
                z=q[j]
                if ',' in z and '(' not in z: k=[y.strip() for y in z.split(',')]; q2=list(q); q2[j]=', '.join(k[1:]+k[:1]); add('fc%d'%L,[(n['q'][0],n['q'][1],'; '.join(q2))])
        if n['k'] in('while','do') and 'continue' not in S(n['t']) and n['t']['k']=='block':
            q=t[n['q'][0]:n['q'][1]]
            if n['k']=='do': ex('dw','while (1) {%s\nif (%s) break;\n}'%(S(n['t'])[1:-1],neg(q)))
            elif q.strip()!='1': ex('wd','if (%s) {\ndo %s while (%s);\n}'%(q,S(n['t']),q))
    for z in('ABS','ABS_BR','abs'):
        y=re.sub(r'\b(ABS|ABS_BR|abs)\(',z+'(',t)
        if y!=t: res.append(('absall:'+z,f.head+y))
    y=re.sub(r'if \((\w+) < 0\) \{\s*\1 = -\1;\s*\}',r'\1 = abs(\1);',t)
    if y!=t: res.append(('absif',f.head+y))
    # casts *(T*)(p + off) -> struct field access (another alias class for the scheduler)
    ms=list(CASTP.finditer(t))
    if ms:
        def cv(sel):
            def g_(m):
                if not sel(m): return m.group(0)
                T_,s_,b_,o_=m.groups(); n_=int(o_,0); q_=s_[:-1] if s_.endswith('*') else s_
                return '((struct { %s%s%s v_; }*)%s)->v_'%('u8 p_[%d]; '%n_ if n_ else '',T_,q_,b_)
            return f.head+CASTP.sub(g_,t)
        res.append(('st:all',cv(lambda m:True)))
        for b_ in sorted(set(m.group(3) for m in ms)):
            res.append(('st:'+b_,cv(lambda m:m.group(3)==b_)))
            for o_ in sorted(set(m.group(4) for m in ms if m.group(3)==b_)): res.append(('st:%s+%s'%(b_,o_),cv(lambda m:m.group(3)==b_ and m.group(4)==o_)))
    if DUP:
        sv=[v for v,ty in f.loc.items() if not ty.endswith(']')]
        for n in f.st:
            if n['k'] not in('s','if','for','while','do') or not n.get('up') or n['b']-n['a']>600: continue
            x=S(n)
            for v in sv:
                if not cnt(t[:n['a']],v) and v not in f.head: continue
                if x.startswith('if (%s) '%v): continue
                add('dup%d:%s'%(ln(n['a']),v),[(n['a'],n['b'],'if (%s) {\n%s\n} else {\n%s\n}'%(v,x,x))])
    try: res+=tailgen(body)
    except Exception: pass
    seen=set(); out=[]
    for nm,b in res:
        h=re.sub(r'\s+','',b)
        if h not in seen: seen.add(h); out.append((nm,b))
    return out
def mutations(text):
    """Text may start with inline helpers: only the last function is mutated."""
    d=0; last=0; i=0
    for k,c in enumerate(text):     # end of the last top-level block before the final function
        if c=='{': d+=1
        elif c=='}':
            d-=1
            if d==0: i,last=last,k+1
    if i<=0: return mutations_body(text)
    pre,t=text[:i],text[i:]
    return [(n,pre+v) for n,v in mutations_body(t)]

if __name__=='__main__':
    import mini,collections,time; from tail_try import nopc
    m=mini.Mini(sys.argv[1],sys.argv[2])
    d=clean(nopc(m.draft)); r=mutations(d); print(len(r),'mutations'); t=time.time()
    a=m.scores([d]+[v for _,v in r]); print('%.1fs'%(time.time()-t),'base',m.fine(a[0])); c=collections.Counter(); ok=collections.Counter()
    for (n,v),x in zip(r,a[1:]): k=re.match(r'[A-Za-z]+',n).group(0); ok[k]+=x is not None; c[k]+=1
    print(' '.join('%s:%d/%d'%(k,ok[k],c[k]) for k in c)); print(sorted((m.fine(x),n) for (n,v),x in zip(r,a[1:]))[:12])
