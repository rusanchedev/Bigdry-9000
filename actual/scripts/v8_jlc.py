# v8: BOM y CPL de JLCPCB a partir de los de la v7 y de la exportación de posiciones de KiCad.
# Cambios: R6 100R -> 1k; nuevas Q6 (AO3400A), R28 (10k) y C13 (100nF), todas SMD en la cara de arriba.
# Uso: v8_jlc.py carpeta_jlcpcb_v7 carpeta_jlcpcb_v8 pos_v8.csv
import csv, re, sys, os

v7, v8, pos = sys.argv[1], sys.argv[2], sys.argv[3]
NUEVAS = {'Q6': 'AO3400A', 'R28': '10k', 'C13': '100nF'}
MOVER = {'R6': ('100R', '1k')}


def orden(ref):
    m = re.match(r'([A-Z]+)(\d+)', ref)
    return (m.group(1), int(m.group(2)))


def bom(nombre_v7, nombre_v8):
    filas = list(csv.reader(open(os.path.join(v7, nombre_v7), encoding='utf-8-sig')))
    cab, filas = filas[0], filas[1:]
    i_c, i_d, i_q = cab.index('Comment'), cab.index('Designator'), cab.index('Qty')
    for f in filas:
        refs = [r for r in f[i_d].split(',') if r]
        for ref, (de, a) in MOVER.items():
            if f[i_c] == de and ref in refs:
                refs.remove(ref)
            if f[i_c] == a and ref not in refs:
                refs.append(ref)
        for ref, valor in NUEVAS.items():
            if f[i_c] == valor and ref not in refs:
                refs.append(ref)
        refs.sort(key=orden)
        f[i_d] = ','.join(refs)
        f[i_q] = str(len(refs))
    # comprobar que todo lo nuevo ha encontrado su línea
    todas = ','.join(f[i_d] for f in filas).split(',')
    for ref in list(NUEVAS) + list(MOVER):
        assert todas.count(ref) == 1, (nombre_v8, ref)
    with open(os.path.join(v8, nombre_v8), 'w', newline='', encoding='utf-8') as fh:
        w = csv.writer(fh)
        w.writerow(cab)
        w.writerows(filas)
    return sum(int(f[i_q]) for f in filas)


def cpl(nombre_v7, nombre_v8):
    filas = list(csv.reader(open(os.path.join(v7, nombre_v7), encoding='utf-8-sig')))
    cab, filas = filas[0], filas[1:]
    kicad = {r['Ref']: r for r in csv.DictReader(open(pos, encoding='utf-8-sig'))}
    # las posiciones de la v7 no cambian: se comprueban contra la placa v8
    for f in filas:
        k = kicad[f[0]]
        assert abs(float(k['PosX']) - float(f[1][:-2])) < 0.01 and abs(float(k['PosY']) - float(f[2][:-2])) < 0.01, f[0]
    for ref in NUEVAS:
        k = kicad[ref]
        filas.append([ref, f"{float(k['PosX']):.6f}mm", f"{float(k['PosY']):.6f}mm",
                      'Top' if k['Side'] == 'top' else 'Bottom', f"{float(k['Rot']):.6f}"])
    filas.sort(key=lambda f: orden(f[0]))
    with open(os.path.join(v8, nombre_v8), 'w', newline='', encoding='utf-8') as fh:
        w = csv.writer(fh)
        w.writerow(cab)
        w.writerows(filas)
    return len(filas)


print('BOM completo', bom('BOM_completo_JLC_BigDry_v7.csv', 'BOM_completo_JLC_BigDry_v8.csv'))
print('CPL completo', cpl('CPL_completo_BigDry_v7.csv', 'CPL_completo_BigDry_v8.csv'))
print('BOM SMD', bom('BOM_SMD_JLC_BigDry_v7.csv', 'BOM_SMD_JLC_BigDry_v8.csv'))
print('CPL SMD', cpl('CPL_BigDry_v7.csv', 'CPL_SMD_BigDry_v8.csv'))
