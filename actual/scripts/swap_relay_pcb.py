import sys, re, pcbnew
pcb, netf = sys.argv[1:3]
nt=open(netf).read(); nets=nt[nt.find('(nets'):]
want={}
for m in re.finditer(r'\(net\s+\(code "\d+"\)\s+\(name "([^"]*)"\)(.*?)(?=\(net\s+\(code|\Z)',nets,re.S):
    for r,p in re.findall(r'\(ref "(K[23])"\)\s+\(pin "([^"]+)"\)',m.group(2)): want[(r,p)]=m.group(1)
b=pcbnew.LoadBoard(pcb)
for ref in ('K2','K3'):
    old=[f for f in b.GetFootprints() if str(f.GetReference())==ref][0]
    c=old.GetBoundingBox(False,False).GetCenter() if False else old.GetCourtyard(pcbnew.F_CrtYd).BBox().GetCenter()
    new=pcbnew.FootprintLoad('/usr/share/kicad/footprints/Relay_THT.pretty','Relay_SPDT_Omron-G5Q-1')
    new.SetParent(b); b.Add(new)
    new.SetFPIDAsString('Relay_THT:Relay_SPDT_Omron-G5Q-1')
    new.SetReference(ref); new.SetValue('G5Q-14 DC5')
    new.SetPath(old.GetPath()); new.SetOrientation(old.GetOrientation())
    new.SetPosition(old.GetPosition())
    nc=new.GetCourtyard(pcbnew.F_CrtYd).BBox().GetCenter()
    new.Move(pcbnew.VECTOR2I(c.x-nc.x,c.y-nc.y))
    for p in new.Pads():
        n=want[(ref,str(p.GetNumber()))]
        ni=b.FindNet(n)
        if not ni: ni=pcbnew.NETINFO_ITEM(b,n); b.Add(ni)
        p.SetNet(ni)
    if hasattr(new,'SetSheetfile'): new.SetSheetfile(old.GetSheetfile()); new.SetSheetname(old.GetSheetname())
    b.Remove(old)
    bb=new.GetCourtyard(pcbnew.F_CrtYd).BBox()
    print(ref,'nuevo',[round(pcbnew.ToMM(v),1) for v in (bb.GetX(),bb.GetY(),bb.GetRight(),bb.GetBottom())])
pcbnew.SaveBoard(pcb,b)
