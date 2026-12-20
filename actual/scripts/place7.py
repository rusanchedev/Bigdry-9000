import pcbnew, sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
FPS={str(f.GetReference()):f for f in b.GetFootprints()}
FP=lambda r:FPS[r]
PADS={r:list(f.Pads()) for r,f in FPS.items()}
def mv(ref,x,y,rot=None):
    f=FP(ref)
    if rot is not None: f.SetOrientation(pcbnew.EDA_ANGLE(float(rot),pcbnew.DEGREES_T))
    f.SetPosition(pcbnew.VECTOR2I(M(x),M(y)))
    return f
# remove all tracks/vias (full reroute)
# PS1 rot 0, AC_N pin1 at (70,30.7)
f=FP('PS1'); f.SetOrientation(pcbnew.EDA_ANGLE(float(0),pcbnew.DEGREES_T))
p1=[p for p in PADS['PS1'] if p.GetNumber()=='1'][0].GetPosition()
pos=f.GetPosition(); f.SetPosition(pcbnew.VECTOR2I(pos.x+M(70)-p1.x,pos.y+M(30.7)-p1.y))
# test points column on right edge + labels
oldy={}
for i in range(1,13):
    t=FP(f'TP{i}'); oldy[i]=t.GetPosition().y
    t.SetPosition(pcbnew.VECTOR2I(M(116),M(21.0+2.54*(i-1))))
for d in b.GetDrawings():
    if isinstance(d,pcbnew.PCB_TEXT) and d.GetLayer()==pcbnew.F_SilkS:
        p=d.GetPosition()
        if p.x>M(112) and p.y>M(30):
            if d.GetText()=='TEST': d.SetPosition(pcbnew.VECTOR2I(M(115.2),M(19.2)))
            else:
                k=[i for i in oldy if abs(oldy[i]-p.y)<M(0.3)]
                if k: d.SetPosition(pcbnew.VECTOR2I(p.x,M(21.0+2.54*(k[0]-1))))
# bottom connector row (rot 0)
for ref,x in (('J8',66.0),('J9',77.0),('J7',89.0),('J10',103.5)):
    mv(ref,x,59.3,0)
# power section, bottom side, under PS1 output side
for ref,x,y,r in (('D5',90.0,31.5,180),('D1',90.0,35.8,180),('C2',96.5,31.0,180),('C4',96.5,34.0,180),
                  ('U7',101.0,32.5,180),('C9',104.0,37.8,180),('F3',100.5,38.8,180),('C12',96.5,38.8,180)):
    mv(ref,x,y,r)
# buzzer driver near BZ1, bottom
for ref,x,y,r in (('Q5',40.8,52.3,180),('R16',40.8,55.6,180),('R17',40.8,58.4,180),('D6',35.0,61.2,180),('D4',55.7,41.0,180)):
    mv(ref,x,y,r)
for t in list(b.GetTracks()): b.Remove(t)
b.Save(sys.argv[1])
for r in ['PS1','J7','J8','J9','J10','TP1','TP12']:
    f=FP(r); f.BuildCourtyardCaches(); c=f.GetCourtyard(f.GetLayer()).BBox()
    print(r,'cy x%.1f-%.1f y%.1f-%.1f'%(c.GetLeft()/1e6,c.GetRight()/1e6,c.GetTop()/1e6,c.GetBottom()/1e6),[(p.GetNumber(),round(p.GetPosition().x/1e6,2),round(p.GetPosition().y/1e6,2),p.GetNetname()) for p in PADS[r]])
