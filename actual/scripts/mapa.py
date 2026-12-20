import json, sys, numpy as np, matplotlib
matplotlib.use('Agg'); import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Polygon
d=json.load(open(sys.argv[1])); occ=np.load(sys.argv[2])
fig,ax=plt.subplots(figsize=(14,8),dpi=130)
ax.add_patch(Rectangle((0,0),118,63,fc='#3a3a3a',ec='k',lw=2))
# free cells
R=0.5
free=(occ==0)
ax.imshow(np.where(free,1,np.nan),extent=(0,118,63,0),cmap='Greens',vmin=0,vmax=1.25,alpha=.95,zorder=1)
ax.add_patch(Polygon(d['band'],closed=True,fc='#ffcc00',ec='#b38f00',alpha=.45,hatch='//',zorder=2,label='Franja de aislamiento 8 mm (sin pistas)'))
for f in d['fp']:
    x0,y0,x1,y1=f['box']
    if f['side']=='B':
        continue
    col='#d9534f' if f['hv'] else '#4a90d9'
    ax.add_patch(Rectangle((x0,y0),x1-x0,y1-y0,fc=col,ec='white',alpha=.75 if f['miss'] else .5,lw=2 if f['miss'] else .8,ls='--' if f['miss'] else '-',zorder=3))
    if (x1-x0)*(y1-y0)>20 or f['ref'].startswith(('J','K','F','PS','U1','BZ','RV','CX','H')):
        ax.text((x0+x1)/2,(y0+y1)/2,f['ref'],ha='center',va='center',color='white',fontsize=9,weight='bold',zorder=4)
ax.set_xlim(-2,120); ax.set_ylim(65,-2); ax.set_aspect('equal')
from matplotlib.patches import Patch
ax.legend(handles=[Patch(fc='#d9534f',alpha=.75,label='Pieza con 230 V'),Patch(fc='#4a90d9',alpha=.6,label='Pieza de baja tensión'),Patch(fc='white',ec='k',ls='--',label='Borde discontinuo = no salía en el render 3D'),Patch(fc='#ffcc00',alpha=.45,hatch='//',label='Franja de aislamiento 8 mm'),Patch(fc='#4fb34f',label='Hueco libre de verdad (cara superior)')],loc='upper center',bbox_to_anchor=(.5,-0.04),ncol=3,fontsize=9,frameon=False)
ax.set_title('BigDry v5 — mapa de ocupación de la cara superior (mm)',fontsize=12)
ax.set_xticks(range(0,119,10)); ax.set_yticks(range(0,64,10)); ax.grid(alpha=.15)
plt.tight_layout(); plt.savefig(sys.argv[3])
