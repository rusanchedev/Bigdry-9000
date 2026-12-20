import pcbnew, sys
from shapely.geometry import Polygon, box
M=pcbnew.FromMM
b=pcbnew.LoadBoard(sys.argv[1])
for t in list(b.GetTracks()): b.Remove(t)
F,B=pcbnew.F_Cu,pcbnew.B_Cu
def path(net,w,layer,pts):
    n=b.FindNet('/'+net); assert n, net
    for (x1,y1),(x2,y2) in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(b); t.SetStart(pcbnew.VECTOR2I(M(x1),M(y1))); t.SetEnd(pcbnew.VECTOR2I(M(x2),M(y2)))
        t.SetWidth(M(w)); t.SetLayer(layer); t.SetNet(n); t.SetLocked(True); b.Add(t)
HV,HF=1.5,1.0
path('AC_L_IN',HV,F,[(18.46,4.2),(13,9.66),(13,17.5)])
path('AC_L',HV,F,[(18.08,17.5),(20.3,15.28),(24.27,15.28),(31.77,15.28)])
path('AC_COMP',HV,F,[(24.27,10.28),(31.77,10.28),(33.46,8.59),(33.46,4.2)])
path('AC_L',HV,B,[(31.77,15.28),(40.5,15.28),(65.5,15.28),(67.5,17.3),(78,17.3),(79,16.3),(79,8),(82.5,4.5),(90,4.5)])
path('AC_L',HV,B,[(40.5,15.28),(41.5,16.28),(41.5,26.5),(42.99,27.99),(45.83,27.99)])
path('AC_L',HV,B,[(89.5,4.5),(89.5,12.5)])
path('AC_N',HV,F,[(69.96,4.2),(69.96,12.5),(69.96,16.2),(69.96,29.0),(70,30.7)])
path('AC_N',HV,F,[(69.96,16.2),(104.5,16.2),(104.5,12.5),(101.0,9.0),(98.13,6.13),(97.5,6.13)])
path('AC_N',HV,B,[(60.48,9),(68.5,9),(69.96,10.46),(69.96,12.5)])
path('PSU_L',HF,B,[(84.08,8),(84.08,15.92),(73.8,26.2),(73.8,39.6),(71.95,41.45),(70,41.45)])
path('FAN_HIGH',HF,F,[(59.52,20.37),(64,15.89),(64,5.6),(49.6,5.6),(48.6,6.6),(48.6,9)])
path('FAN_LOW',HF,F,[(51.91,22.91),(52.56,22.26),(52.56,9)])
path('K2_NO',HF,B,[(45.83,20.37),(47.7,18.5),(55.7,18.5),(55.7,26.5),(57.19,27.99),(59.52,27.99)])
P=Polygon([(11.5,0),(106.2,0),(106.2,17.8),(84.4,17.8),(74.6,27.6),(74.6,43.2),(68.3,43.2),(68.3,29.4),(40.0,29.4),(36.9,26.3),(36.9,21.6),(22.9,21.6),(22.9,18.8),(11.5,18.8)])
band=P.buffer(8.1,quad_segs=8).intersection(box(0,0,118,63)).difference(P).simplify(0.05)
assert band.geom_type=='Polygon' and not band.interiors
z=[z for z in b.Zones() if z.GetZoneName()=='AISLAMIENTO_8mm'][0]
o=z.Outline(); o.RemoveAllContours(); o.NewOutline()
for x,y in list(band.exterior.coords)[:-1]: o.Append(M(x),M(y))
b.Save(sys.argv[1]); print('ok')
