import re, sys, pcbnew
t=open(sys.argv[1]).read(); b=pcbnew.LoadBoard(sys.argv[2])
sch={}; fps={}
for m in re.finditer(r'\(comp\s+\(ref "([^"]+)"\)(.*?)\n\t\t\)',t,re.S):
    fp=re.search(r'\(footprint "([^"]*)"\)',m.group(2)); fps[m.group(1)]=fp.group(1) if fp else ''
nets=t[t.find('(nets'):]
for m in re.finditer(r'\(net\s+\(code "\d+"\)\s+\(name "([^"]*)"\)(.*?)(?=\(net\s+\(code|\Z)',nets,re.S):
    for r,p in re.findall(r'\(ref "([^"]+)"\)\s+\(pin "([^"]+)"\)',m.group(2)):
        sch[(r,p)]=m.group(1).lstrip('/')
brefs={str(f.GetReference()) for f in b.GetFootprints()}
print('comps esquema',len(fps),'nodos',len(sch))
print('solo en placa:',sorted(brefs-set(fps))); print('solo en esquema:',sorted(set(fps)-brefs))
diff=[];fpd=[]
for f in b.GetFootprints():
    r=str(f.GetReference())
    if r in fps and fps[r].split(':')[-1]!=str(f.GetFPID().GetLibItemName()): fpd.append((r,fps[r],str(f.GetFPID().GetLibItemName())))
    for p in f.Pads():
        n=str(p.GetNumber())
        if not n or r not in fps: continue
        bn=str(p.GetNetname()); sn=sch.get((r,n),'')
        auto=lambda s: (not s) or s.startswith('unconnected-') or s.startswith('Net-')
        if auto(sn) and auto(bn): continue
        if bn!=sn: diff.append((r,n,bn,sn))
print('diferencias reales de red:',len(set(diff)))
for d in sorted(set(diff))[:40]: print('  ',d)
print('huella distinta:',fpd)
