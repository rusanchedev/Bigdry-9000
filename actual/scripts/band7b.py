import pcbnew, sys
from shapely.geometry import Polygon, box
M=pcbnew.FromMM
P=Polygon([(11.5,0),(106.2,0),(106.2,17.8),(84.4,17.8),(74.6,27.6),(74.6,43.2),(68.3,43.2),(68.3,29.4),(40.0,29.4),(36.9,26.3),(36.9,21.6),(22.9,21.6),(22.9,18.8),(11.5,18.8)])
band=P.buffer(8.1,quad_segs=8).intersection(box(0,0,118,63)).difference(P).simplify(0.05)
assert band.geom_type=='Polygon' and not band.interiors
b=pcbnew.LoadBoard(sys.argv[1])
z=[z for z in b.Zones() if z.GetZoneName()=='AISLAMIENTO_8mm'][0]
o=z.Outline(); o.RemoveAllContours(); o.NewOutline()
for x,y in list(band.exterior.coords)[:-1]: o.Append(M(x),M(y))
b.Save(sys.argv[1]); print('band ok')
