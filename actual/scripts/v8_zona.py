# Lista lo que hay en una zona de la placa (para buscar sitio a Q6). Uso: v8_zona.py pcb x0 y0 x1 y1
import sys, pcbnew
b = pcbnew.LoadBoard(sys.argv[1])
x0, y0, x1, y1 = map(float, sys.argv[2:6])
mm = pcbnew.ToMM
def dentro(x, y, m=0.0):
    return x0 - m <= x <= x1 + m and y0 - m <= y <= y1 + m
for f in b.GetFootprints():
    bb = f.GetBoundingBox(False)
    if bb.GetRight() >= pcbnew.FromMM(x0) and bb.GetLeft() <= pcbnew.FromMM(x1) and \
       bb.GetBottom() >= pcbnew.FromMM(y0) and bb.GetTop() <= pcbnew.FromMM(y1):
        print('pieza', f.GetReference(), 'abajo' if f.IsFlipped() else 'arriba',
              'caja', round(mm(bb.GetLeft()), 2), round(mm(bb.GetTop()), 2), round(mm(bb.GetRight()), 2), round(mm(bb.GetBottom()), 2))
        for p in f.Pads():
            q = p.GetPosition()
            if dentro(mm(q.x), mm(q.y), 1):
                s = p.GetSize(p.GetPrincipalLayer()) if hasattr(p, 'GetPrincipalLayer') else p.GetSize()
                print('   pad', p.GetNumber(), p.GetNetname(), round(mm(q.x), 3), round(mm(q.y), 3),
                      'tam', round(mm(s.x), 2), round(mm(s.y), 2), 'pth' if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH else 'smd')
for t in b.GetTracks():
    if t.Type() == pcbnew.PCB_VIA_T:
        q = t.GetPosition()
        if dentro(mm(q.x), mm(q.y)):
            print('via', t.GetNetname(), round(mm(q.x), 3), round(mm(q.y), 3), 'd', round(mm(t.GetWidth(pcbnew.F_Cu)), 2))
    else:
        s, e = t.GetStart(), t.GetEnd()
        if dentro(mm(s.x), mm(s.y)) or dentro(mm(e.x), mm(e.y)):
            print('pista' + ('B' if t.GetLayer() == pcbnew.B_Cu else 'F'), t.GetNetname(), round(mm(t.GetWidth()), 2), round(mm(s.x), 3), round(mm(s.y), 3), '->', round(mm(e.x), 3), round(mm(e.y), 3))
for z in b.Zones():
    print('zona', z.GetNetname(), [b.GetLayerName(l) for l in z.GetLayerSet().Seq()], 'prio', z.GetAssignedPriority())
