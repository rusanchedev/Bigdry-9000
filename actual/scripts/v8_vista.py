# Dibuja una zona de la placa en SVG (pistas, vías, pads, nombres) para ver dónde cabe algo.
# Uso: v8_vista.py pcb salida.svg x0 y0 x1 y1 [escala]
import sys, pcbnew, html
b = pcbnew.LoadBoard(sys.argv[1])
out = sys.argv[2]
x0, y0, x1, y1 = map(float, sys.argv[3:7])
S = float(sys.argv[7]) if len(sys.argv) > 7 else 40.0
mm = pcbnew.ToMM
W, H = (x1 - x0) * S, (y1 - y0) * S
def X(v): return (v - x0) * S
def Y(v): return (v - y0) * S
col = {pcbnew.F_Cu: '#d03030', pcbnew.B_Cu: '#3050e0'}
el = []
# rejilla de 1 mm
for i in range(int(x0), int(x1) + 1):
    el.append(f'<line x1="{X(i)}" y1="0" x2="{X(i)}" y2="{H}" stroke="#ddd" stroke-width="{1 if i % 5 else 2}"/>')
    if i % 2 == 0: el.append(f'<text x="{X(i)+2}" y="12" font-size="11" fill="#888">{i}</text>')
for j in range(int(y0), int(y1) + 1):
    el.append(f'<line x1="0" y1="{Y(j)}" x2="{W}" y2="{Y(j)}" stroke="#ddd" stroke-width="{1 if j % 5 else 2}"/>')
    if j % 2 == 0: el.append(f'<text x="2" y="{Y(j)-2}" font-size="11" fill="#888">{j}</text>')
def nombre(n): return n.replace('/', '')
for t in b.GetTracks():
    if t.Type() == pcbnew.PCB_VIA_T:
        continue
    lay = t.GetLayer()
    if lay not in col: continue
    s, e = t.GetStart(), t.GetEnd()
    el.append(f'<line x1="{X(mm(s.x))}" y1="{Y(mm(s.y))}" x2="{X(mm(e.x))}" y2="{Y(mm(e.y))}" '
              f'stroke="{col[lay]}" stroke-opacity="0.55" stroke-width="{mm(t.GetWidth())*S}" stroke-linecap="round"/>')
    if mm(abs(s.x - e.x)) + mm(abs(s.y - e.y)) > 1.5:
        mx, my = (mm(s.x) + mm(e.x)) / 2, (mm(s.y) + mm(e.y)) / 2
        el.append(f'<text x="{X(mx)}" y="{Y(my)}" font-size="9" fill="{col[lay]}">{html.escape(nombre(t.GetNetname()))}</text>')
for f in b.GetFootprints():
    lado = pcbnew.B_Cu if f.IsFlipped() else pcbnew.F_Cu
    for p in f.Pads():
        q = p.GetPosition()
        bb = p.GetBoundingBox()
        c = '#802080' if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH else col[lado]
        el.append(f'<rect x="{X(mm(bb.GetLeft()))}" y="{Y(mm(bb.GetTop()))}" width="{mm(bb.GetWidth())*S}" height="{mm(bb.GetHeight())*S}" '
                  f'fill="{c}" fill-opacity="0.35" stroke="{c}"/>')
        el.append(f'<text x="{X(mm(q.x))-8}" y="{Y(mm(q.y))+3}" font-size="9" fill="#000">{html.escape(f.GetReference()+"."+p.GetNumber())}</text>')
for t in b.GetTracks():
    if t.Type() == pcbnew.PCB_VIA_T:
        q = t.GetPosition()
        el.append(f'<circle cx="{X(mm(q.x))}" cy="{Y(mm(q.y))}" r="{mm(t.GetWidth(pcbnew.F_Cu))*S/2}" fill="#20a020" fill-opacity="0.6"/>')
        el.append(f'<text x="{X(mm(q.x))+4}" y="{Y(mm(q.y))-4}" font-size="9" fill="#106010">{html.escape(nombre(t.GetNetname()))}</text>')
svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}"><rect width="100%" height="100%" fill="white"/>' + ''.join(el) + '</svg>'
open(out, 'w', encoding='utf-8').write(svg)
print('ok', out, int(W), int(H))
