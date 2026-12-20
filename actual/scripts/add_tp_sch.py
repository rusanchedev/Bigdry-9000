import sys, uuid, re
sch=sys.argv[1]
t=open(sch).read()
lib=open('/usr/share/kicad/symbols/Connector.kicad_sym').read()
i=lib.find('(symbol "TestPoint"'); d=0
for j in range(i,len(lib)):
    if lib[j]=='(': d+=1
    elif lib[j]==')':
        d-=1
        if d==0: break
sym=lib[i:j+1].replace('(symbol "TestPoint"','(symbol "Connector:TestPoint"',1)
# indent one more tab level
sym='\t\t'+sym.replace('\n','\n\t')
ls=t.find('(lib_symbols')
nl=t.find('\n',ls)
assert '"Connector:TestPoint"' not in t
t=t[:nl+1]+sym+'\n'+t[nl+1:]
TPS=[('TP1','GND'),('TP2','DISP_RX_J7'),('TP3','DISP_TX_J7'),('TP4','+5V'),('TP5','RELAY_K1'),('TP6','RELAY_K2'),('TP7','RELAY_K3'),('TP8','TEMP_1W'),('TP9','I2C_SDA'),('TP10','I2C_SCL'),('TP11','+3V3'),('TP12','GND')]
root=re.search(r'\(uuid "([^"]+)"\)',t).group(1)
proj=re.search(r'\(project "([^"]+)"',t).group(1)
out=[]
for k,(ref,net) in enumerate(TPS):
    x=1120.14; y=101.6+25.4*k
    u=str(uuid.uuid4()); pu=str(uuid.uuid4()); lu=str(uuid.uuid4())
    out.append(f'''	(symbol
		(lib_id "Connector:TestPoint")
		(at {x:.2f} {y:.2f} 0)
		(unit 1)
		(exclude_from_sim no)
		(in_bom yes)
		(on_board yes)
		(dnp no)
		(fields_autoplaced no)
		(uuid "{u}")
		(property "Reference" "{ref}"
			(at {x+2.54:.2f} {y-6.0:.2f} 0)
			(effects
				(font
					(size 1.27 1.27)
				)
				(justify left)
			)
		)
		(property "Value" "TP {net}"
			(at {x+2.54:.2f} {y-3.5:.2f} 0)
			(effects
				(font
					(size 1.27 1.27)
				)
				(justify left)
			)
		)
		(property "Footprint" "TestPoint:TestPoint_Pad_D1.5mm"
			(at {x:.2f} {y:.2f} 0)
			(effects
				(font
					(size 1.27 1.27)
				)
				(hide yes)
			)
		)
		(property "Datasheet" ""
			(at {x:.2f} {y:.2f} 0)
			(effects
				(font
					(size 1.27 1.27)
				)
				(hide yes)
			)
		)
		(pin "1"
			(uuid "{pu}")
		)
		(instances
			(project "{proj}"
				(path "/{root}"
					(reference "{ref}")
					(unit 1)
				)
			)
		)
	)
	(label "{net}"
		(at {x:.2f} {y:.2f} 180)
		(effects
			(font
				(size 1.27 1.27)
			)
			(justify right bottom)
		)
		(uuid "{lu}")
	)
''')
k=t.rfind('\t(sheet_instances')
t=t[:k]+''.join(out)+t[k:]
open(sch,'w').write(t)
print('ok',len(TPS))
