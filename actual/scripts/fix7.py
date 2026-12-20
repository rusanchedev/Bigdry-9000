import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
def path(net,w,layer,pts):
    n=b.FindNet(net)
    for (x1,y1),(x2,y2) in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(x1),M(y1))); t.SetEnd(pcbnew.VECTOR2I(M(x2),M(y2))); t.SetWidth(M(w)); t.SetLayer(layer); t.SetNet(n); b.Add(t)
path('/+5V',0.5,pcbnew.B_Cu,[(31.77,35.27),(31.77,40.09)])
path('/GND',0.3,pcbnew.B_Cu,[(52.27,55.62),(52.27,56.73)])
for t in list(b.GetTracks()):
    if t.Type()==pcbnew.PCB_TRACE_T and t.GetLength()<M(0.02) and t.GetNetname() in ('/CC1','/USB_DP','/USB_DN'): b.Remove(t)
b.Save(sys.argv[1]); print('ok')
