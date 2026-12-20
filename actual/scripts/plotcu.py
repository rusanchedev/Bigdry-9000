import pcbnew,sys
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
b=pcbnew.LoadBoard(sys.argv[1]); x0,x1,y0,y1=map(float,sys.argv[3:7])
fig,ax=plt.subplots(figsize=(16,16*(y1-y0)/(x1-x0)))
for t in b.GetTracks():
    s,e=t.GetStart(),t.GetEnd()
    if t.GetClass()=='PCB_VIA': ax.add_patch(plt.Circle((s.x/1e6,s.y/1e6),0.3,color='k'));continue
    c='r' if t.GetLayer()==pcbnew.F_Cu else 'b'
    ax.plot([s.x/1e6,e.x/1e6],[s.y/1e6,e.y/1e6],c,lw=t.GetWidth()/1e6*16*72/(x1-x0)*0.9,alpha=0.5,solid_capstyle='round')
for f in b.GetFootprints():
    for p in f.Pads():
        q=p.GetPosition(); sz=p.GetSize()
        col='g' if p.GetAttribute()==pcbnew.PAD_ATTRIB_PTH else ('m' if f.IsFlipped() else 'orange')
        ax.add_patch(plt.Rectangle((q.x/1e6-sz.x/2e6,q.y/1e6-sz.y/2e6),sz.x/1e6,sz.y/1e6,color=col,alpha=0.6))
    q=f.GetPosition(); (ax.text(q.x/1e6,q.y/1e6,f.GetReference(),fontsize=7) if x0<q.x/1e6<x1 and y0<q.y/1e6<y1 else None)
ax.set_xlim(x0,x1); ax.set_ylim(y1,y0); ax.set_aspect('equal'); ax.grid(True,lw=0.3); ax.set_xticks(range(int(x0),int(x1)+1,2)); ax.set_yticks(range(int(y0),int(y1)+1,2)); ax.tick_params(labelsize=6)
plt.savefig(sys.argv[2],dpi=90,bbox_inches='tight')
