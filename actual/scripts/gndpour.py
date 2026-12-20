import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
for L in (pcbnew.F_Cu,pcbnew.B_Cu):
    z=pcbnew.ZONE(b); z.SetLayer(L); z.SetNet(b.FindNet('/GND')); z.SetZoneName('GND')
    o=z.Outline(); o.NewOutline()
    for x,y in ((0,0),(118,0),(118,63),(0,63)): o.Append(M(x),M(y))
    z.SetLocalClearance(M(0.3)); z.SetMinThickness(M(0.25)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(M(0.3)); z.SetThermalReliefSpokeWidth(M(0.4)); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    b.Add(z)
f=pcbnew.ZONE_FILLER(b); f.Fill(b.Zones())
b.Save(sys.argv[1]); print('ok')
