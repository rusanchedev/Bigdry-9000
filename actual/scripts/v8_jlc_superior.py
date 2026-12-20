import csv, sys, os
j = sys.argv[1]
SUP = ['U1', 'J11', 'SW4', 'SW5', 'Q6', 'R28', 'C13']
cpl = list(csv.reader(open(os.path.join(j, 'CPL_completo_BigDry_v8.csv'), encoding='utf-8-sig')))
filas = [f for f in cpl[1:] if f[0] in SUP]
assert all(f[3] == 'Top' for f in filas) and len(filas) == len(SUP), filas
with open(os.path.join(j, 'CPL_cara_superior_BigDry_v8.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh); w.writerow(cpl[0]); w.writerows(filas)
bom = list(csv.DictReader(open(os.path.join(j, 'BOM_completo_JLC_BigDry_v8.csv'), encoding='utf-8-sig')))
out = []
for b in bom:
    refs = [r for r in b['Designator'].split(',') if r in SUP]
    if refs:
        out.append([b['Comment'], ','.join(refs), b['Footprint'], b['LCSC Part #'], len(refs)])
assert sum(o[4] for o in out) == len(SUP), out
with open(os.path.join(j, 'BOM_cara_superior_JLC_BigDry_v8.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh); w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #', 'Qty']); w.writerows(out)
for o in out: print(o)