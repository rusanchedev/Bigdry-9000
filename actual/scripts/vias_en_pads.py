# Lista las vías que caen dentro (o tocan) un pad SMD. Uso: vias_en_pads.py placa.kicad_pcb
import sys, pcbnew
b = pcbnew.LoadBoard(sys.argv[1])
mm = pcbnew.ToMM
smd = [(f, p) for f in b.GetFootprints() for p in f.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD]
n = 0
for v in b.GetTracks():
    if v.Type() != pcbnew.PCB_VIA_T:
        continue
    q = v.GetPosition()
    r = v.GetWidth(pcbnew.F_Cu) // 2
    for f, p in smd:
        bb = p.GetBoundingBox()
        dentro = p.HitTest(q)
        toca = (bb.GetLeft() - r <= q.x <= bb.GetRight() + r) and (bb.GetTop() - r <= q.y <= bb.GetBottom() + r)
        if dentro or toca:
            n += 1
            lado = 'abajo' if f.IsFlipped() else 'arriba'
            print(f"vía {v.GetNetname():<14} en ({mm(q.x):.3f}, {mm(q.y):.3f}) d={mm(2*r):.2f}  "
                  f"{'DENTRO de' if dentro else 'toca'} {f.GetReference()}.{p.GetNumber()} ({p.GetNetname()}, {lado})")
print('total', n)
