import re, sys, json
pcb, pro, netf = sys.argv[1:4]
nt=open(netf).read()
names=set(n.lstrip('/') for n in re.findall(r'\(name "(/[^"]*)"\)',nt[nt.find('(nets'):]))
t=open(pcb).read()
cnt=0
def rep(m):
    global cnt
    n=m.group(1)
    if n in names: cnt+=1; return '(net "/%s")'%n
    return m.group(0)
t=re.sub(r'\(net "([^"]*)"\)',rep,t)
open(pcb,'w').write(t)
d=json.load(open(pro))
pats=d['net_settings']['netclass_patterns']
old=[(p['netclass'],p['pattern']) for p in pats]
for c,p in old:
    if not p.startswith('/') and ('/'+p) not in [q for _,q in old]:
        pats.append({'netclass':c,'pattern':'/'+p})
json.dump(d,open(pro,'w'),indent=2)
print('referencias de red renombradas',cnt,'patrones',len(pats))
