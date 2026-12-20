import pcbnew
M=pcbnew.FromMM; P='v7m/BigDry_ESP32C6.kicad_pcb'
b=pcbnew.LoadBoard(P); n=b.FindNet('/Q5_D')
pts=[(34.6,58.5125),(34.6,61.3),(35.4338,62.1338),(37.0392,62.1338),(38.7819,60.3911),(38.7819,53.3806),(39.8625,52.3)]
for a,c in zip(pts,pts[1:]):
  t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(a[0]),M(a[1]))); t.SetEnd(pcbnew.VECTOR2I(M(c[0]),M(c[1])))
  t.SetWidth(M(0.15)); t.SetLayer(pcbnew.B_Cu); t.SetNet(n); t.SetLocked(True); b.Add(t)
b.Save(P)
