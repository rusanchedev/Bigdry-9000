import json, sys
from shapely.geometry import Polygon, box, mapping
from shapely.ops import unary_union
board=box(0,0,118,63)
hv=Polygon([(11,0),(118,0),(118,38.5),(105,38.5),(105,15.5),(64,15.5),(64,28),(37,28),(37,21.5),(28,21.5),(28,23.5),(11,23.5)])
band=hv.buffer(8.0,quad_segs=8).intersection(board).difference(hv)
band=band.simplify(0.05)
if band.geom_type!='Polygon': print('tipo',band.geom_type)
coords=list(band.exterior.coords)
holes=[list(h.coords) for h in band.interiors]
json.dump({'outer':coords,'holes':holes,'hv':list(hv.exterior.coords)},open(sys.argv[1],'w'))
print('puntos',len(coords),'agujeros',len(holes),'area',round(band.area,1))
