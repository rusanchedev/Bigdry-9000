"""Ruteador de laberinto para cerrar una conexion suelta en 2 capas.
uso: maze.py placa.kicad_pcb red x1 y1 capa1 x2 y2 capa2 [ancho]
capa: F o B. Añade la pista (bloqueada) y guarda."""
import sys, heapq, numpy as np, pcbnew
from PIL import Image, ImageDraw
M = pcbnew.FromMM
P, NET = sys.argv[1], sys.argv[2]
x1, y1, l1, x2, y2, l2 = float(sys.argv[3]), float(sys.argv[4]), sys.argv[5], float(sys.argv[6]), float(sys.argv[7]), sys.argv[8]
W = float(sys.argv[9]) if len(sys.argv) > 9 else 0.2
R = 0.1; NX, NY = 1180, 630
CLR = 0.127; HV = {'/AC_L_IN', '/AC_L', '/AC_N', '/AC_COMP', '/PSU_L', '/K2_NO', '/FAN_LOW', '/FAN_HIGH'}
VIA_D = 0.5
b = pcbnew.LoadBoard(P)
imgs = {L: Image.new('L', (NX, NY), 0) for L in ('F', 'B')}
drs = {L: ImageDraw.Draw(imgs[L]) for L in imgs}
def px(v): return v / 1e6 / R
def lay(layer): return 'F' if layer == pcbnew.F_Cu else 'B'
def circle(L, x, y, r):
    drs[L].ellipse([x - r, y - r, x + r, y + r], fill=255)
def seg(L, a, c, w):
    drs[L].line([a, c], fill=255, width=max(1, int(round(w))))
    circle(L, a[0], a[1], w / 2); circle(L, c[0], c[1], w / 2)
half = W / 2
for t in b.Tracks():
    n = t.GetNetname()
    if n == NET: continue
    c = max(1.5 if n in HV else CLR, t.GetOwnClearance(t.GetLayer()) / 1e6) + half + 0.13
    if t.GetClass() == 'PCB_VIA':
        p = t.GetPosition(); r = t.GetWidth(pcbnew.F_Cu) / 2e6 + c
        for L in 'FB': circle(L, px(p.x), px(p.y), r / R)
    else:
        w = t.GetWidth() / 1e6 + 2 * c
        seg(lay(t.GetLayer()), (px(t.GetStart().x), px(t.GetStart().y)), (px(t.GetEnd().x), px(t.GetEnd().y)), w / R)
for f in b.GetFootprints():
    for p in f.Pads():
        n = p.GetNetname()
        if n == NET: continue
        c = max(1.5 if n in HV else (0.8 if n == '' else CLR), p.GetOwnClearance(pcbnew.F_Cu) / 1e6) + half + 0.13
        bb = p.GetBoundingBox()
        ls = [L for L, k in (('F', pcbnew.F_Cu), ('B', pcbnew.B_Cu)) if p.IsOnLayer(k)]
        if p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH): ls = ['F', 'B']
        for L in ls:
            box = [px(bb.GetX()) - c / R, px(bb.GetY()) - c / R, px(bb.GetRight()) + c / R, px(bb.GetBottom()) + c / R]
            if p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE: drs[L].ellipse(box, fill=255)
            else: drs[L].rectangle(box, fill=255)
for z in b.Zones():
    if not z.GetIsRuleArea(): continue
    o = z.Outline()
    for oi in range(o.OutlineCount()):
        ol = o.Outline(oi)
        pts = [(px(ol.CPoint(i).x), px(ol.CPoint(i).y)) for i in range(ol.PointCount())]
        for L, k in (('F', pcbnew.F_Cu), ('B', pcbnew.B_Cu)):
            if z.IsOnLayer(k) and z.GetDoNotAllowTracks():
                drs[L].polygon(pts, fill=255)
                for i in range(len(pts)): seg(L, pts[i], pts[(i + 1) % len(pts)], 2 * (half + 0.13) / R)
e = int(round((0.3 + half + 0.13) / R))
for L in 'FB':
    drs[L].rectangle([0, 0, NX, e], fill=255); drs[L].rectangle([0, NY - e, NX, NY], fill=255)
    drs[L].rectangle([0, 0, e, NY], fill=255); drs[L].rectangle([NX - e, 0, NX, NY], fill=255)
    drs[L].rectangle([int(54 / R) - e, 0, int(64 / R) + e, int(4 / R) + e], fill=255)
occ = {L: np.array(imgs[L]) > 0 for L in 'FB'}
# celdas donde cabe una via: libre en ambas capas a radio via
vr = int(np.ceil((VIA_D / 2 + CLR + 0.05 - half) / R))
from PIL import ImageFilter
dil = {L: np.array(imgs[L].filter(ImageFilter.MaxFilter(2 * vr + 1))) > 0 for L in 'FB'}
viaok = ~(dil['F'] | dil['B'])
S = (int(round(x1 / R)), int(round(y1 / R)), l1); G = (int(round(x2 / R)), int(round(y2 / R)), l2)
for (x, y, L) in (S, G):
    occ[L][y - 3:y + 4, x - 3:x + 4] = False
VIAC = 30.0
def h(x, y): return np.hypot(x - G[0], y - G[1])
dist = {S: 0.0}; prev = {}; pq = [(h(S[0], S[1]), 0.0, S)]
steps = [(1, 0, 1), (-1, 0, 1), (0, 1, 1), (0, -1, 1), (1, 1, 1.4142), (1, -1, 1.4142), (-1, 1, 1.4142), (-1, -1, 1.4142)]
found = False
while pq:
    f_, g, u = heapq.heappop(pq)
    if g > dist.get(u, 1e18): continue
    if u == G: found = True; break
    x, y, L = u
    cand = []
    for dx, dy, c in steps:
        nx, ny = x + dx, y + dy
        if 0 <= nx < NX and 0 <= ny < NY and not occ[L][ny, nx]: cand.append(((nx, ny, L), c))
    if viaok[y, x]: cand.append(((x, y, 'B' if L == 'F' else 'F'), VIAC))
    for v, c in cand:
        # penaliza cambios de direccion ligeramente via coste base
        ng = g + c
        if ng < dist.get(v, 1e18):
            dist[v] = ng; prev[v] = u; heapq.heappush(pq, (ng + h(v[0], v[1]), ng, v))
if not found: print('SIN CAMINO'); sys.exit(1)
path = [G]
while path[-1] != S: path.append(prev[path[-1]])
path.reverse()
# simplifica en segmentos rectos por capa
net = b.FindNet(NET); nseg = 0; nvia = 0
def add_track(a, c, L):
    global nseg
    if a == c: return
    t = pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(a[0] * R), M(a[1] * R))); t.SetEnd(pcbnew.VECTOR2I(M(c[0] * R), M(c[1] * R)))
    t.SetWidth(M(W)); t.SetLayer(pcbnew.F_Cu if L == 'F' else pcbnew.B_Cu); t.SetNet(net); t.SetLocked(True); b.Add(t); nseg += 1
start = path[0]; d0 = None; last = path[0]
for p in path[1:]:
    if p[2] != last[2]:
        add_track((start[0], start[1]), (last[0], last[1]), last[2])
        v = pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(M(p[0] * R), M(p[1] * R))); v.SetWidth(M(VIA_D)); v.SetDrill(M(0.3)); v.SetNet(net); v.SetLocked(True); b.Add(v); nvia += 1
        start = p; d0 = None; last = p; continue
    d = (p[0] - last[0], p[1] - last[1])
    if d0 is not None and d != d0:
        add_track((start[0], start[1]), (last[0], last[1]), last[2]); start = last
    d0 = d; last = p
add_track((start[0], start[1]), (last[0], last[1]), last[2])
# une los extremos exactos
add_track((x1 / R, y1 / R), (S[0], S[1]), l1); add_track((G[0], G[1]), (x2 / R, y2 / R), l2)
b.Save(P); print('ok segmentos', nseg, 'vias', nvia, 'longitud', round(dist[G] * R, 1))
