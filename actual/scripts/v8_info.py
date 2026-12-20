# Muestra dónde están las piezas y pistas que tocan el corte de la boya (v8).
import sys, pcbnew
b = pcbnew.LoadBoard(sys.argv[1])
mm = pcbnew.ToMM
bb = b.GetBoardEdgesBoundingBox()
print('borde', mm(bb.GetX()), mm(bb.GetY()), mm(bb.GetWidth()), mm(bb.GetHeight()))
for f in b.GetFootprints():
    if f.GetReference() in ('Q1', 'R6', 'R7', 'R21', 'R22', 'C11', 'J5', 'U1', 'Q2', 'D2', 'K1', 'TP5'):
        p = f.GetPosition()
        print(f.GetReference(), f.GetValue(), 'abajo' if f.IsFlipped() else 'arriba',
              round(mm(p.x), 3), round(mm(p.y), 3), f.GetOrientationDegrees())
        for pad in f.Pads():
            q = pad.GetPosition()
            print('   pad', pad.GetNumber(), pad.GetNetname(), round(mm(q.x), 3), round(mm(q.y), 3))
for net in ('/WATER', '/Q1_G', '/GND'):
    n = b.FindNet(net)
    print('net', net, n.GetNetCode() if n else None)
for t in b.GetTracks():
    if t.GetNetname() in ('/WATER', '/Q1_G', '/WATER_RAW', '/RELAY_K1'):
        if t.Type() == pcbnew.PCB_VIA_T:
            print('via', t.GetNetname(), round(mm(t.GetPosition().x), 3), round(mm(t.GetPosition().y), 3))
        else:
            s, e = t.GetStart(), t.GetEnd()
            print('pista', t.GetNetname(), b.GetLayerName(t.GetLayer()), round(mm(t.GetWidth()), 2),
                  round(mm(s.x), 3), round(mm(s.y), 3), '->', round(mm(e.x), 3), round(mm(e.y), 3))
