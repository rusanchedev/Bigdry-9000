# Saca de los pads SMD las vías que caen dentro (vía en pad) y las une con un tramo corto de pista.
# Para cada vía prueba posiciones alrededor y se queda con la más cercana que:
#   - no toca ningún pad SMD (de ninguna red) con margen,
#   - respeta la holgura con todo el cobre de otras redes en F.Cu y B.Cu (pistas, vías, pads),
#   - el tramo nuevo (B.Cu hasta el pad y, si hace falta, F.Cu hasta donde llegaban sus pistas) también la respeta.
# Uso (Python de KiCad): v8_sacar_vias.py placa.kicad_pcb   (guarda encima; las zonas se rellenan en el DRC)
import sys, math, pcbnew

pcb = sys.argv[1]
b = pcbnew.LoadBoard(pcb)
MM = pcbnew.FromMM
mm = pcbnew.ToMM
HOLGURA = MM(0.2)          # más que la mínima de la placa (0.127 mm)
ANCHO = MM(0.2)
CAPAS = (pcbnew.F_Cu, pcbnew.B_Cu)

smd = [(f, p) for f in b.GetFootprints() for p in f.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD]
todos_pads = [p for f in b.GetFootprints() for p in f.Pads()]


def via_en_pad(v):
    for f, p in smd:
        if p.HitTest(v.GetPosition()):
            return f, p
    return None


def mismo(a, c):
    return a.m_Uuid.AsString() == c.m_Uuid.AsString()


def choca(item, capa, red, ignorar):
    """¿El objeto (en 'capa') choca con cobre de otra red? 'ignorar' = objetos que no cuentan."""
    forma = item.GetEffectiveShape(capa)
    for t in b.GetTracks():
        if any(mismo(t, i) for i in ignorar) or t.GetNetCode() == red:
            continue
        if not t.IsOnLayer(capa):
            continue
        if forma.Collide(t.GetEffectiveShape(capa), HOLGURA):
            return True
    for p in todos_pads:
        if p.GetNetCode() == red or not p.IsOnLayer(capa):
            continue
        if forma.Collide(p.GetEffectiveShape(capa), HOLGURA):
            return True
    return False


def toca_pad_smd(v, margen):
    forma = v.GetEffectiveShape(pcbnew.B_Cu)
    forma_f = v.GetEffectiveShape(pcbnew.F_Cu)
    for f, p in smd:
        capa = pcbnew.B_Cu if f.IsFlipped() else pcbnew.F_Cu
        fs = forma if capa == pcbnew.B_Cu else forma_f
        if fs.Collide(p.GetEffectiveShape(capa), margen):
            return True
    return False


def taladro_cerca(v, ignorar):
    for t in b.GetTracks():
        if mismo(t, v) or any(mismo(t, i) for i in ignorar) or t.Type() != pcbnew.PCB_VIA_T:
            continue
        d = (t.GetPosition() - v.GetPosition()).EuclideanNorm()
        if d < (t.GetWidth(pcbnew.F_Cu) + v.GetWidth(pcbnew.F_Cu)) // 2 + MM(0.25):
            return True
    for p in todos_pads:
        if p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH):
            d = (p.GetPosition() - v.GetPosition()).EuclideanNorm()
            if d < max(p.GetDrillSize().x, p.GetDrillSize().y) // 2 + v.GetDrill() // 2 + MM(0.3):
                return True
    return False


def pista(a, c, capa, red):
    s = pcbnew.PCB_TRACK(b)
    s.SetStart(a); s.SetEnd(c); s.SetLayer(capa); s.SetWidth(ANCHO); s.SetNetCode(red)
    return s


objetivo = [v for v in b.GetTracks() if v.Type() == pcbnew.PCB_VIA_T and via_en_pad(v)]
print('vías en pad:', len(objetivo))
for v in objetivo:
    f, pad = via_en_pad(v)
    red = v.GetNetCode()
    viejo = v.GetPosition()
    lado_pad = pcbnew.B_Cu if f.IsFlipped() else pcbnew.F_Cu
    otra = pcbnew.F_Cu if lado_pad == pcbnew.B_Cu else pcbnew.B_Cu
    # pistas de la otra cara que terminaban en la vía
    llegan = [t for t in b.GetTracks() if t.Type() == pcbnew.PCB_TRACE_T and t.GetLayer() == otra
              and (t.GetStart() == viejo or t.GetEnd() == viejo)]
    mejor = None
    for r10 in range(5, 26):                      # 0.5 a 2.5 mm
        r = MM(r10 / 10)
        for k in range(24):
            ang = 2 * math.pi * k / 24
            nuevo = pcbnew.VECTOR2I(int(viejo.x + r * math.cos(ang)), int(viejo.y + r * math.sin(ang)))
            v.SetPosition(nuevo)
            if toca_pad_smd(v, MM(0.15)) or taladro_cerca(v, []):
                continue
            if any(choca(v, c, red, [v]) for c in CAPAS):
                continue
            tramos = [pista(viejo, nuevo, lado_pad, red)]
            if llegan:
                tramos.append(pista(viejo, nuevo, otra, red))
            if any(choca(t, t.GetLayer(), red, [v]) for t in tramos):
                continue
            # el tramo de la otra cara no puede pasar por pads SMD de esa cara de otra red (ya cubierto por choca)
            mejor = (nuevo, tramos)
            break
        if mejor:
            break
    if not mejor:
        v.SetPosition(viejo)
        print(f'  SIN SITIO para la vía de {f.GetReference()}.{pad.GetNumber()}')
        continue
    nuevo, tramos = mejor
    v.SetPosition(nuevo)
    for t in tramos:
        b.Add(t)
    print(f'  {f.GetReference()}.{pad.GetNumber()} ({v.GetNetname()}): vía de ({mm(viejo.x):.3f}, {mm(viejo.y):.3f}) '
          f'a ({mm(nuevo.x):.3f}, {mm(nuevo.y):.3f}), {mm((nuevo - viejo).EuclideanNorm()):.2f} mm; '
          f'tramos: {", ".join(b.GetLayerName(t.GetLayer()) for t in tramos)}')

pcbnew.SaveBoard(pcb, b)
print('guardado')
