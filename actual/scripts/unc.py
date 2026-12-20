import re, sys, pcbnew
pcb, netf = sys.argv[1:3]
nt=open(netf).read(); nets=nt[nt.find('(nets'):]
want={}
for m in re.finditer(r'\(net\s+\(code "\d+"\)\s+\(name "(unconnected-[^"]*)"\)(.*?)(?=\(net\s+\(code|\Z)',nets,re.S):
    for r,p in re.findall(r'\(ref "([^"]+)"\)\s+\(pin "([^"]+)"\)',m.group(2)): want[(r,p)]=m.group(1)
b=pcbnew.LoadBoard(pcb); n=0
for f in b.GetFootprints():
    for p in f.Pads():
        k=(str(f.GetReference()),str(p.GetNumber()))
        if k in want and not str(p.GetNetname()):
            ni=b.FindNet(want[k])
            if not ni:
                ni=pcbnew.NETINFO_ITEM(b,want[k]); b.Add(ni)
            p.SetNet(ni); n+=1
pcbnew.SaveBoard(pcb,b); print('pads NC con nombre',n)
