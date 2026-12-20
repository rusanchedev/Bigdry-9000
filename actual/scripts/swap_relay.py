import re, sys
p=sys.argv[1]; t=open(p).read()
lib=open('/usr/share/kicad/symbols/Relay.kicad_sym').read()
i=lib.find('(symbol "G5Q-1"'); d=0
for j in range(i,len(lib)):
    if lib[j]=='(': d+=1
    elif lib[j]==')':
        d-=1
        if d==0: break
sym=lib[i:j+1].replace('(symbol "G5Q-1"','(symbol "Relay:G5Q-1"',1)
sym='\t\t'+sym.replace('\n','\n\t')
if '"Relay:G5Q-1"' not in t:
    ls=t.find('(lib_symbols'); nl=t.find('\n',ls); t=t[:nl+1]+sym+'\n'+t[nl+1:]
PM={'11':'2','12':'4','14':'3','A1':'5','A2':'1'}
n=0
def fix(m):
    global n
    b=m.group(0)
    ref=re.search(r'"Reference" "(K\d)"',b).group(1)
    if ref not in ('K2','K3'): return b
    n+=1
    b=b.replace('(lib_id "Relay:G2RL-1-E")','(lib_id "Relay:G5Q-1")')
    b=b.replace('"Value" "G2RL-1-E DC5"','"Value" "G5Q-14 DC5"')
    b=b.replace('"Footprint" "Relay_THT:Relay_SPDT_Omron_G2RL-1-E"','"Footprint" "Relay_THT:Relay_SPDT_Omron-G5Q-1"')
    b=re.sub(r'\(pin "(11|12|14|A1|A2)"',lambda q:'(pin "%s"'%PM[q.group(1)],b)
    return b
t=re.sub(r'\n\t\(symbol\n\t\t\(lib_id "Relay:G2RL-1-E"\).*?\n\t\)',fix,t,flags=re.S)
open(p,'w').write(t); print('relés cambiados',n)
