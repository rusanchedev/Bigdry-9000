# v8: corte de la boya por hardware en el esquema.
#   Q6 (AO3400A): puerta = Q6_G, drenador = Q1_G, fuente = GND.
#   R28 10k: WATER_RAW -> Q6_G.  C13 100nF: Q6_G -> GND (filtro y protección de la puerta).
#   R6 pasa de 100R a 1k.
# Boya abierta (lleno o cable suelto): WATER_RAW sube a 3,3 V por R22+R21, Q6 conduce,
# Q1_G a masa y K1 (compresor) no puede cerrar aunque el ESP32 falle.
# Uso: python v8_boya_sch.py ruta\BigDry_ESP32C6.kicad_sch   (sobre una copia del de la v7)
import sys, re, uuid

sch = sys.argv[1]
t = open(sch, encoding='utf-8').read()
assert '"Q6"' not in t, 'Q6 ya existe'


def bloque(texto, inicio):
    d = 0
    for j in range(inicio, len(texto)):
        if texto[j] == '(':
            d += 1
        elif texto[j] == ')':
            d -= 1
            if d == 0:
                return inicio, j + 1
    raise ValueError('paréntesis sin cerrar')


def instancia(ref):
    i = t.index(f'(property "Reference" "{ref}"')
    a = t.rfind('(symbol\n', 0, i)
    return bloque(t, a)


def nuevo_uuid(texto):
    return re.sub(r'\(uuid "[^"]+"\)', lambda m: f'(uuid "{uuid.uuid4()}")', texto)


def copia(ref_origen, ref_nueva, x, y, valor=None):
    """Copia la instancia de ref_origen en (x, y) con otra referencia y otro valor."""
    a, b = instancia(ref_origen)
    s = nuevo_uuid(t[a:b])
    m = re.search(r'\(at ([\d\.\-]+) ([\d\.\-]+) ', s)
    dx, dy = x - float(m.group(1)), y - float(m.group(2))

    def mover(mm):
        return f'(at {float(mm.group(1)) + dx:.2f} {float(mm.group(2)) + dy:.2f}{mm.group(3)}'
    s = re.sub(r'\(at ([\d\.\-]+) ([\d\.\-]+)([ \d\.\)]*)', mover, s)
    s = s.replace(f'(property "Reference" "{ref_origen}"', f'(property "Reference" "{ref_nueva}"')
    s = s.replace(f'(reference "{ref_origen}")', f'(reference "{ref_nueva}")')
    if valor:
        s = re.sub(r'\(property "Value" "[^"]*"', f'(property "Value" "{valor}"', s, count=1)
    assert s.count(f'"{ref_nueva}"') == 2
    return s


# Plantilla de etiqueta: la primera etiqueta local del esquema.
m = re.search(r'\(label "[^"]+"\s*\(at ', t)
pa, pb = bloque(t, m.start())
PLANTILLA = t[pa:pb]


def etiqueta(nombre, x, y, ang=0):
    e = nuevo_uuid(PLANTILLA)
    e = re.sub(r'\(label "[^"]+"', f'(label "{nombre}"', e, count=1)
    e = re.sub(r'\(at [\d\.\-]+ [\d\.\-]+ \d+\)', f'(at {x:.2f} {y:.2f} {ang})', e, count=1)
    return e


nuevos = []
# Q6 (patas del AO3400A: G en x-5,08; D en x+2,54 y-5,08; S en x+2,54 y+5,08).
QX, QY = 939.80, 769.62
nuevos.append(copia('Q1', 'Q6', QX, QY))
nuevos += [etiqueta('Q6_G', QX - 5.08, QY, 180),
           etiqueta('Q1_G', QX + 2.54, QY - 5.08),
           etiqueta('GND', QX + 2.54, QY + 5.08)]
# R28 y C13 (Device:R y Device:C verticales: pata 1 en y-3,81, pata 2 en y+3,81).
RX, RY = 1050.29, 769.62
nuevos.append(copia('R21', 'R28', RX, RY, '10k'))
nuevos += [etiqueta('WATER_RAW', RX, RY - 3.81), etiqueta('Q6_G', RX, RY + 3.81)]
CX, CY = 1120.14, 769.62
nuevos.append(copia('C11', 'C13', CX, CY, '100nF'))
nuevos += [etiqueta('Q6_G', CX, CY - 3.81), etiqueta('GND', CX, CY + 3.81)]

nota = f'''(text "CORTE DE LA BOYA (v8): Q6, R28 y C13. Boya abierta = deposito lleno o cable suelto:\\nWATER_RAW sube a 3,3 V (R22 + R21), Q6 conduce, Q1_G a masa y K1 (compresor) no puede\\ncerrar aunque el ESP32 falle. R28/C13 filtran y protegen la puerta. R6 pasa a 1k para no forzar GPIO18."
		(exclude_from_sim no)
		(at {QX - 10.16:.2f} {QY + 17.78:.2f} 0)
		(effects
			(font
				(size 1.27 1.27)
			)
			(justify left bottom)
		)
		(uuid "{uuid.uuid4()}")
	)'''

# R6: 100R -> 1k
a, b = instancia('R6')
r6 = t[a:b]
assert '(property "Value" "100R"' in r6
t = t[:a] + r6.replace('(property "Value" "100R"', '(property "Value" "1k"') + t[b:]

# Cajetín
t = t.replace('(title "BigDry 9000 - Placa principal ESP32-C6 (v5)")',
              '(title "BigDry 9000 - Placa principal ESP32-C6 (v8)")')
t = re.sub(r'(\(title_block\s*\(title [^\n]*\n\s*)\(date "[^"]*"\)\s*\(rev "[^"]*"\)',
           lambda m: m.group(1) + '(date "2026-12-20")\n\t\t(rev "v8")', t, count=1)

k = t.rfind('\t(sheet_instances')
t = t[:k] + ''.join('\t' + s + '\n' for s in nuevos) + '\t' + nota + '\n' + t[k:]
open(sch, 'w', encoding='utf-8', newline='\n').write(t)
print('ok: Q6, R28 y C13 añadidos; R6 = 1k')
