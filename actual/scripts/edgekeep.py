import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
z=pcbnew.ZONE(b); z.SetIsRuleArea(True); z.SetZoneName('BORDE_USB')
z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True); z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False); z.SetDoNotAllowZoneFills(True)
ls=pcbnew.LSET(); ls.AddLayer(pcbnew.F_Cu); ls.AddLayer(pcbnew.B_Cu); z.SetLayerSet(ls)
o=z.Outline(); o.NewOutline()
for x,y in ((32.3,62.55),(118,62.55),(118,63),(32.3,63)): o.Append(M(x),M(y))
b.Add(z); b.Save(sys.argv[1]); print('ok')
