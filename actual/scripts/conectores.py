import json, sys, matplotlib
matplotlib.use('Agg'); import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, FancyBboxPatch
P={p['ref']:p for p in json.load(open(sys.argv[1]))}
HV='#c0392b'; LV='#1f6fb2'; TPC='#7d3c98'
INFO={
 'J1':('Fase entrada (L)','Faston 6,3',HV),
 'J3':('Fase al compresor','Faston 6,3',HV),
 'J4':('Ventilador: 1 baja · 2 alta · 3 vacío · 4 neutro','JST VH 4',HV),
 'J2':('Neutro entrada (N)','Faston 6,3',HV),
 'J14':('Neutro al compresor','Faston 6,3',HV),
 'J5':('Boya depósito agua','JST VH 2',LV),
 'J6':('Sensor humedad SHT40','JST XH 4',LV),
 'J7':('Pantalla táctil Waveshare 2.8C','JST XH 4',LV),
 'J10':('Sensor nivel ultrasónico A02YYUW','JST XH 4',LV),
 'J8':('Sonda temp. evaporador DS18B20','JST XH 3',LV),
 'J9':('Sonda temp. condensador DS18B20','JST XH 3',LV),
 'J11':('USB-C: programar / alimentar ESP32','USB-C',LV),
}
# label positions (x,y) in mm, outside the board where possible
LAB={'J1':(-22,-12),'J3':(18,-26),'J4':(58,-12),'J2':(100,-26),'J14':(142,-12),
     'J5':(-38,22),'J6':(-38,42),
     'J7':(140,8),'J10':(140,22),'J8':(140,58),'J9':(140,72),'J11':(40,80)}
fig,ax=plt.subplots(figsize=(16,10),dpi=130)
ax.add_patch(Rectangle((0,0),118,63,fc='#e9efe9',ec='#2d4d35',lw=2.5))
for r,p in P.items():
    x0,y0,x1,y1=p['box']
    if p['side']=='F' and r not in INFO and not r.startswith('TP'):
        ax.add_patch(Rectangle((x0,y0),x1-x0,y1-y0,fc='#cfd8cf',ec='#9aa79a',lw=.6))
        if r in ('K1','K2','K3','PS1','U1','F1','F2','RV1','CX1','BZ1'):
            ax.text((x0+x1)/2,(y0+y1)/2,{'U1':'ESP32','PS1':'Fuente 5 V'}.get(r,r),ha='center',va='center',fontsize=8,color='#55625a')
for r,(desc,typ,col) in INFO.items():
    p=P[r]; x0,y0,x1,y1=p['box']
    ax.add_patch(Rectangle((x0,y0),x1-x0,y1-y0,fc=col,ec='k',lw=1,alpha=.85))
    ax.text((x0+x1)/2,(y0+y1)/2,r,ha='center',va='center',color='white',fontsize=10,weight='bold')
    pin1=[q for q in p['pads'] if q[0] in ('1','A1')]
    if pin1 and r!='J11': ax.plot(pin1[0][1],pin1[0][2],'o',ms=4,mfc='yellow',mec='k',zorder=5)
    lx,ly=LAB[r]
    ax.annotate(f'{r} · {typ}\n{desc}',xy=((x0+x1)/2,(y0+y1)/2),xytext=(lx,ly),fontsize=9.5,color=col,weight='bold',
                ha='center' if -30<lx<135 else ('right' if lx<0 else 'left'),va='center',
                arrowprops=dict(arrowstyle='-',color=col,lw=1.2),bbox=dict(boxstyle='round,pad=.3',fc='white',ec=col,lw=1))
# test points
tps=sorted([p for r,p in P.items() if r.startswith('TP')],key=lambda p:p['pads'][0][2])
for p in tps:
    q=p['pads'][0]; ax.plot(q[1],q[2],'o',ms=7,mfc=TPC,mec='k',zorder=6)
lab={'GND':'GND','DISP_RX_J7':'RX pantalla','DISP_TX_J7':'TX pantalla','+5V':'5 V','RELAY_K1':'orden relé K1 (compresor)','RELAY_K2':'orden relé K2 (vent. on/off)','RELAY_K3':'orden relé K3 (baja/alta)','TEMP_1W':'bus sondas DS18B20','I2C_SDA':'I2C SDA (SHT40)','I2C_SCL':'I2C SCL (SHT40)','+3V3':'3,3 V'}
txt='\n'.join(f"TP{i+1}  {lab.get(p['pads'][0][3],p['pads'][0][3])}" for i,p in enumerate(tps))
ax.annotate('PUNTOS DE TEST (TP1–TP12, de arriba abajo)\n'+txt,xy=(116,61),xytext=(98,100),fontsize=8.5,color=TPC,va='center',ha='left',family='monospace',
            arrowprops=dict(arrowstyle='-',color=TPC,lw=1.2),bbox=dict(boxstyle='round,pad=.4',fc='white',ec=TPC))
ax.plot([],[],'s',color=HV,label='230 V — peligroso con la placa enchufada'); ax.plot([],[],'s',color=LV,label='Baja tensión (3,3 / 5 V)')
ax.plot([],[],'o',mfc='yellow',mec='k',color='w',label='Pin 1 del conector'); ax.plot([],[],'o',mfc=TPC,mec='k',color='w',label='Punto de test')
ax.legend(loc='lower left',bbox_to_anchor=(-.02,-.02),fontsize=9,frameon=True)
ax.set_xlim(-75,205); ax.set_ylim(125,-34); ax.set_aspect('equal'); ax.axis('off')
ax.set_title('BigDry 9000 · placa v6 vista desde arriba · conectores',fontsize=14,weight='bold')
plt.tight_layout(); plt.savefig(sys.argv[2])
