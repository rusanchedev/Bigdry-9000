import sys, re, pcbnew
pcb, sch = sys.argv[1], sys.argv[2]
t=open(sch).read()
syms={}
for m in re.finditer(r'\(lib_id "Connector:TestPoint"\).*?\(uuid "([^"]+)"\).*?\(property "Reference" "(TP\d+)"',t,re.S):
    syms[m.group(2)]=m.group(1)
b=pcbnew.LoadBoard(pcb)
ex=[f for f in b.GetFootprints() if f.GetReference()=='U1'][0]
print('ejemplo path', ex.GetPath().AsString())
NAMES={'TP1':('GND','GND'),'TP2':('DISP_RX_J7','RX'),'TP3':('DISP_TX_J7','TX'),'TP4':('+5V','5V'),'TP5':('RELAY_K1','K1'),'TP6':('RELAY_K2','K2'),'TP7':('RELAY_K3','K3'),'TP8':('TEMP_1W','1W'),'TP9':('I2C_SDA','SDA'),'TP10':('I2C_SCL','SCL'),'TP11':('+3V3','3V3'),'TP12':('GND','GND')}
X=116.0

for k in range(1,13):
    ref='TP%d'%k; net,lab=NAMES[ref]
    y=33.0+2.54*(k-1)
    f=pcbnew.FootprintLoad('/usr/share/kicad/footprints/TestPoint.pretty','TestPoint_Pad_D1.5mm')
    f.SetParent(b)
    b.Add(f)
    f.SetReference(ref); f.SetValue('TP '+net)
    f.SetFPIDAsString('TestPoint:TestPoint_Pad_D1.5mm')
    f.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(X),pcbnew.FromMM(y)))
    f.SetPath(pcbnew.KIID_PATH('/'+syms[ref]))
    f.Reference().SetLayer(pcbnew.F_Fab); f.Reference().SetVisible(False)
    f.Value().SetLayer(pcbnew.F_Fab); f.Value().SetVisible(False)
    n=b.FindNet('/'+net); assert n, net
    for p in f.Pads(): p.SetNet(n)
    txt=pcbnew.PCB_TEXT(b)
    txt.SetText(lab); txt.SetLayer(pcbnew.F_SilkS)
    txt.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(0.9),pcbnew.FromMM(0.9))); txt.SetTextThickness(pcbnew.FromMM(0.15))
    txt.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    txt.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(X-1.25),pcbnew.FromMM(y)))
    b.Add(txt)
# título de la fila
t2=pcbnew.PCB_TEXT(b); t2.SetText('TEST'); t2.SetLayer(pcbnew.F_SilkS)
t2.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(0.9),pcbnew.FromMM(0.9))); t2.SetTextThickness(pcbnew.FromMM(0.15))
t2.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(115.2),pcbnew.FromMM(31.0))); b.Add(t2)
pcbnew.SaveBoard(pcb,b)
print('añadidos', len(syms))
