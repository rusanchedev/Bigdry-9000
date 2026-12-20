import pcbnew, sys
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
F,B=pcbnew.F_Cu,pcbnew.B_Cu
def path(net,w,layer,pts):
    n=b.FindNet('/'+net); assert n, net
    for (x1,y1),(x2,y2) in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(x1),M(y1))); t.SetEnd(pcbnew.VECTOR2I(M(x2),M(y2)))
        t.SetWidth(M(w)); t.SetLayer(layer); t.SetNet(n); t.SetLocked(True); b.Add(t)
def via(net,x,y,d,dr):
    v=pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(M(x),M(y))); v.SetDrill(M(dr)); v.SetWidth(pcbnew.F_Cu,M(d)) if False else v.SetWidth(M(d))
    v.SetNet(b.FindNet('/'+net)); v.SetLocked(True); b.Add(v)
s=0.15
# USB D- : A7 via down to B, B7 via, U2 pad1
path('USB_DN',s,F,[(47.7,61.82),(47.7,60.6)]); via('USB_DN',47.7,60.6,0.45,0.2)
path('USB_DN',s,F,[(48.7,61.82),(48.7,59.6),(48.95,59.35)]); via('USB_DN',48.95,59.35,0.45,0.2)
path('USB_DN',s,B,[(47.7,60.6),(48.95,59.35),(48.95,57.0),(49.7,56.25),(49.7,54.4),(49.25,53.95),(48.71,53.95)])
# USB D+ : B6 + A6 joined on F, via, U2 pad4
path('USB_DP',s,F,[(47.2,61.82),(47.2,60.0),(48.2,60.0),(48.2,61.82)])
path('USB_DP',s,F,[(47.7,60.0),(47.7,58.9)]); via('USB_DP',47.7,58.9,0.45,0.2)
path('USB_DP',s,B,[(47.7,58.9),(46.44,57.64),(46.44,55.85)])
# CC1 -> R4.1 ; CC2 -> R5.1
path('CC1',s,F,[(49.2,61.82),(49.2,60.0)]); via('CC1',49.2,60.0,0.45,0.2)
path('CC1',s,B,[(49.2,60.0),(50.5,58.7),(56.5,58.7),(57.12,59.32)])
path('CC2',s,F,[(46.2,61.82),(46.2,60.2),(46.45,59.95)]); via('CC2',46.45,59.95,0.45,0.2)
path('CC2',s,B,[(46.45,59.95),(46.45,61.3),(47.4,62.25),(60.5,62.25),(61.62,61.13),(61.62,59.98)])
# VBUS: both pads joined on F, via to B, U2 pad5
path('USB_VBUS',0.3,F,[(45.49,61.82),(45.49,61.2),(45.75,60.94),(45.75,57.4)])
path('USB_VBUS',0.3,F,[(50.4,61.82),(50.4,61.2),(50.1,60.9),(50.1,57.4)])
path('USB_VBUS',0.4,F,[(45.75,57.4),(50.1,57.4)])
path('USB_VBUS',0.4,F,[(45.75,57.4),(44.9,56.4)]); via('USB_VBUS',44.9,56.4,0.6,0.3)
path('USB_VBUS',0.4,B,[(44.9,56.4),(44.9,54.9),(46.44,54.9)])
b.Save(sys.argv[1]); print('ok')
