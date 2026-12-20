import pcbnew
M=pcbnew.FromMM
f=pcbnew.FootprintLoad('/usr/share/kicad/footprints/Resistor_SMD.pretty','R_1206_3216Metric')
P='v7m/BigDry_ESP32C6.kicad_pcb'
b=pcbnew.LoadBoard(P)
for t in [t for t in b.Tracks() if t.GetNetname()=='/BUZZER_NEG']: b.Remove(t)
f.SetReference('R27'); f.SetValue('22R 1206')
f.SetFPIDAsString('Resistor_SMD:R_1206_3216Metric')
f.SetPosition(pcbnew.VECTOR2I(M(34.6),M(57.05)))
b.Add(f); f.SetLayerAndFlip(pcbnew.B_Cu); f.SetOrientationDegrees(270)
f.SetPath(pcbnew.KIID_PATH('/a33af090-edbc-493e-85d9-9c9e278e3026'))
b.Save(P)
