import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
FPS={str(f.GetReference()):f for f in b.GetFootprints()}
holes={'H1':(4.9,58.1,'TALADRO_7_53'),'H2':(95.0,55.5,'TALADRO_93_53'),'H3':(4.9,4.9,'TALADRO_7_7'),'H4':(104.9,5.1,'TALADRO_111_15')}
zones={z.GetZoneName():z for z in b.Zones()}
for r,(x,y,zn) in holes.items():
    f=FPS[r]; p=f.GetPosition(); d=pcbnew.VECTOR2I(M(x)-p.x,M(y)-p.y)
    f.SetPosition(pcbnew.VECTOR2I(M(x),M(y)))
    z=zones[zn]; z.Move(d); z.SetZoneName('TALADRO_%s'%r)
FPS['J7'].SetPosition(pcbnew.VECTOR2I(M(103.5),M(48.9)))
old=FPS['RV1']
new=pcbnew.FootprintLoad('/usr/share/kicad/footprints/Varistor.pretty','RV_Disc_D12mm_W4.2mm_P7.5mm')
new.SetParent(b); b.Add(new); new.SetFPIDAsString('Varistor:RV_Disc_D12mm_W4.2mm_P7.5mm')
new.SetReference('RV1'); new.SetValue('10D431K'); new.SetPath(old.GetPath()); new.SetOrientation(old.GetOrientation())
nets={str(p.GetNumber()):p.GetNet() for p in old.Pads()}
newpads=list(new.Pads())
for p in newpads: p.SetNet(nets[str(p.GetNumber())])
new.SetSheetfile(old.GetSheetfile()); new.SetSheetname(old.GetSheetname())
p1=[p for p in newpads if p.GetNumber()=='1'][0].GetPosition()
new.Move(pcbnew.VECTOR2I(M(90.0)-p1.x,M(4.5)-p1.y))
b.Remove(old)
print('RV1 pads',[(p.GetNumber(),round(p.GetPosition().x/1e6,2),round(p.GetPosition().y/1e6,2)) for p in newpads])
b.Save(sys.argv[1])
