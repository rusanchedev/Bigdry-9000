import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
FPS={str(f.GetReference()):f for f in b.GetFootprints()}
zones={z.GetZoneName():z for z in b.Zones()}
holes={'H3':(4.9,4.8),'H1':(4.9,55.6),'H4':(105.0,5.0),'H2':(95.1,55.6)}
for r,(x,y) in holes.items():
    f=FPS[r]; p=f.GetPosition(); d=pcbnew.VECTOR2I(M(x)-p.x,M(y)-p.y)
    f.SetPosition(pcbnew.VECTOR2I(M(x),M(y))); zones['TALADRO_'+r].Move(d)
    print(r,x,y)
b.Save(sys.argv[1])
