import pcbnew
P='v7m/BigDry_ESP32C6.kicad_pcb'
b=pcbnew.LoadBoard(P)
nd=pcbnew.NETINFO_ITEM(b,'/Q5_D'); b.Add(nd)
nb=b.FindNet('/BUZZER_NEG')
for p in b.FindFootprintByReference('R27').Pads():
  p.SetNet(nb if p.GetNumber()=='1' else nd); print(p.GetNumber(),p.GetPosition(),p.GetSize(),p.GetLayerName())
for p in b.FindFootprintByReference('Q5').Pads():
  if p.GetNumber()=='3': p.SetNet(nd)
b.Save(P)
