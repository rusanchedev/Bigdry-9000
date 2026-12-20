# Coste real de comprar sueltas todas las piezas de un BOM (precios y mínimos del catálogo de JLCPCB/LCSC).
# Uso: python jlc_coste_piezas.py BOM.csv [placas] [extra_csv ...]
# Para cada pieza compra: max(mínimo de compra, cantidad*placas + reserva), con reserva de 2 en piezas pequeñas SMD.
import csv, json, sys, time, urllib.request

URL = 'https://jlcpcb.com/api/overseas-pcb-order/v1/shoppingCart/smtGood/selectSmtComponentList'


def buscar(codigo):
    r = urllib.request.Request(URL, data=json.dumps({'keyword': codigo, 'currentPage': 1, 'pageSize': 5}).encode(),
                               headers={'Content-Type': 'application/json', 'User-Agent': 'bom-check'})
    d = json.load(urllib.request.urlopen(r, timeout=30))
    for c in (d.get('data') or {}).get('componentPageInfo', {}).get('list') or []:
        if c.get('componentCode') == codigo:
            return c
    return None


def precio(c, n):
    tramos = sorted(c.get('buyComponentPrices') or c.get('componentPrices') or [], key=lambda t: t['startNumber'])
    p = tramos[0]['productPrice']
    for t in tramos:
        if n >= t['startNumber']:
            p = t['productPrice']
    return p


placas = int(sys.argv[2]) if len(sys.argv) > 2 else 1
filas = list(csv.DictReader(open(sys.argv[1], encoding='utf-8-sig')))
for extra in sys.argv[3:]:
    filas += list(csv.DictReader(open(extra, encoding='utf-8-sig')))
total = 0.0
print(f"{'LCSC':<11} {'Compra':>6} {'Min':>5} {'Stock':>8} {'Precio':>8} {'Total $':>8}  Pieza")
for f in filas:
    cod = f['LCSC Part #'].strip()
    n = int(f['Qty']) * placas
    c = buscar(cod)
    if not c:
        print(f"{cod:<11} NO ENCONTRADA  {f['Comment']}")
        continue
    pequeña = (f.get('Footprint') or '').startswith(('R_0805', 'C_0805', 'R_1206', 'Fuse_1206', 'D_SOD', 'D_SMA', 'SOT-23'))
    compra = n + (2 if pequeña else 0)
    compra = max(compra, c.get('minPurchaseNum') or 1)
    p = precio(c, compra)
    t = p * compra
    total += t
    print(f"{cod:<11} {compra:>6} {c.get('minPurchaseNum') or 1:>5} {c.get('stockCount') or 0:>8} {p:>8.4f} {t:>8.2f}  {f['Comment']} ({f['Designator']})")
    time.sleep(0.3)
print(f"TOTAL piezas para {placas} placa(s): {total:.2f} $")
