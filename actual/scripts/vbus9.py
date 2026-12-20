import pcbnew,sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
net=b.FindNet('/USB_VBUS')
def T(pts,layer,w=0.5):
    for a,c in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(a[0]),M(a[1]))); t.SetEnd(pcbnew.VECTOR2I(M(c[0]),M(c[1])))
        t.SetWidth(M(w)); t.SetLayer(layer); t.SetNet(net); t.SetLocked(True); b.Add(t)
def V(x,y):
    v=pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(M(x),M(y))); v.SetWidth(M(0.6)); v.SetDrill(M(0.3)); v.SetNet(net); v.SetLocked(True); b.Add(v)
exec(open(sys.argv[2]).read())
b.Save(sys.argv[1])
