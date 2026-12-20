# v8: coloca y ruta en la placa el corte de la boya (Q6, R28, C13) y pone R6 a 1k.
# Todo en la cara de arriba, en el hueco entre J5 y Q1 (fuera de la franja de aislamiento).
# Uso (con el Python de KiCad): v8_boya_pcb.py pcb sch
import sys, re, os, pcbnew

pcb, sch = sys.argv[1], sys.argv[2]
FP = os.path.join(os.environ['LOCALAPPDATA'], r'Programs\KiCad\10.0\share\kicad\footprints')
t = open(sch, encoding='utf-8').read()
b = pcbnew.LoadBoard(pcb)
assert not any(f.GetReference() in ('Q6', 'R28', 'C13') for f in b.GetFootprints()), 'ya están'
MM = pcbnew.FromMM
P = lambda x, y: pcbnew.VECTOR2I(MM(x), MM(y))


def uuid_simbolo(ref):
    i = t.index(f'(property "Reference" "{ref}"')
    a = t.rfind('(symbol\n', 0, i)
    return re.search(r'\(uuid "([^"]+)"\)', t[a:i]).group(1)


def red(nombre):
    n = b.FindNet(nombre)
    if not n:
        n = pcbnew.NETINFO_ITEM(b, nombre)
        b.Add(n)
    return n


def colocar(ref, lib, nombre, valor, x, y, rot, redes):
    f = pcbnew.FootprintLoad(os.path.join(FP, lib + '.pretty'), nombre)
    f.SetParent(b)
    b.Add(f)
    f.SetFPIDAsString(f'{lib}:{nombre}')
    f.SetReference(ref)
    f.SetValue(valor)
    f.SetPosition(P(x, y))
    f.SetOrientationDegrees(rot)
    f.SetPath(pcbnew.KIID_PATH('/' + uuid_simbolo(ref)))
    f.Value().SetVisible(False)
    f.Reference().SetTextSize(P(0.8, 0.8))
    f.Reference().SetTextThickness(MM(0.12))
    for p in f.Pads():
        p.SetNet(red(redes[p.GetNumber()]))
    return f


def pad(f, n):
    return [p for p in f.Pads() if p.GetNumber() == n][0].GetPosition()


def pista(a, c, net, capa=pcbnew.F_Cu, ancho=0.25):
    s = pcbnew.PCB_TRACK(b)
    s.SetStart(a)
    s.SetEnd(c)
    s.SetLayer(capa)
    s.SetWidth(MM(ancho))
    s.SetNet(red(net))
    b.Add(s)


def via(pos, net, diam, taladro):
    v = pcbnew.PCB_VIA(b)
    v.SetPosition(pos)
    v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
    v.SetWidth(MM(diam))
    v.SetDrill(MM(taladro))
    v.SetNet(red(net))
    b.Add(v)


q6 = colocar('Q6', 'Package_TO_SOT_SMD', 'SOT-23', 'AO3400A', 14.0, 30.5, 0,
             {'1': '/Q6_G', '2': '/GND', '3': '/Q1_G'})
r28 = colocar('R28', 'Resistor_SMD', 'R_0805_2012Metric', '10k', 10.0, 29.8, 0,
              {'1': '/WATER_RAW', '2': '/Q6_G'})
c13 = colocar('C13', 'Capacitor_SMD', 'C_0805_2012Metric', '100nF', 10.0, 32.6, 180,
              {'1': '/Q6_G', '2': '/GND'})
for f, dx, dy in ((q6, 0, -2.3), (r28, 0, -1.5), (c13, 0, 1.5)):
    f.Reference().SetPosition(P(pcbnew.ToMM(f.GetPosition().x) + dx, pcbnew.ToMM(f.GetPosition().y) + dy))
    f.Reference().SetTextAngleDegrees(0)

j5 = [f for f in b.GetFootprints() if f.GetReference() == 'J5'][0]
J51, J52 = pad(j5, '1'), pad(j5, '2')

# WATER_RAW: J5.1 -> R28.1
pista(J51, pad(r28, '1'), '/WATER_RAW')
# Q6_G: R28.2 -> puerta de Q6 y -> C13.1
g = pad(q6, '1')
pista(pad(r28, '2'), g, '/Q6_G')
pista(pad(r28, '2'), pad(c13, '1'), '/Q6_G')
# GND: C13.2 -> J5.2 ; fuente de Q6 -> vía a las dos capas de masa
c2 = pad(c13, '2')
codo = P(pcbnew.ToMM(c2.x) - 1.16, pcbnew.ToMM(J52.y))
pista(c2, codo, '/GND')
pista(codo, J52, '/GND')
s = pad(q6, '2')
vg = P(pcbnew.ToMM(s.x), pcbnew.ToMM(s.y) + 1.4)
pista(s, vg, '/GND')
via(vg, '/GND', 0.6, 0.3)
# Q1_G: drenador de Q6 -> vía sobre la pista Q1_G que sale de Q1.1 (abajo)
d = pad(q6, '3')
x = 15.54
y_via = x + (37.575 - 14.893)        # sobre la diagonal Q1.1 (14.893, 37.575) -> (16.184, 38.867)
pista(d, P(x, pcbnew.ToMM(d.y) + (x - pcbnew.ToMM(d.x))), '/Q1_G')
pista(P(x, pcbnew.ToMM(d.y) + (x - pcbnew.ToMM(d.x))), P(x, y_via), '/Q1_G')
via(P(x, y_via), '/Q1_G', 0.5, 0.3)
q1 = [f for f in b.GetFootprints() if f.GetReference() == 'Q1'][0]
pista(P(x, y_via), pad(q1, '1'), '/Q1_G', pcbnew.B_Cu, 0.15)

# R6: 100R -> 1k
r6 = [f for f in b.GetFootprints() if f.GetReference() == 'R6'][0]
r6.SetValue('1k')

pcbnew.ZONE_FILLER(b).Fill(b.Zones())
pcbnew.SaveBoard(pcb, b)
for f in (q6, r28, c13):
    print(f.GetReference(), [(p.GetNumber(), p.GetNetname(), round(pcbnew.ToMM(p.GetPosition().x), 3),
                               round(pcbnew.ToMM(p.GetPosition().y), 3)) for p in f.Pads()])
print('ok')
