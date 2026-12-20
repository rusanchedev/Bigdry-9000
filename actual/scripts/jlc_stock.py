# Comprueba en JLCPCB el stock y el precio de cada pieza de un BOM (columna "LCSC Part #").
# Uso: python jlc_stock.py BOM.csv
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


filas = list(csv.DictReader(open(sys.argv[1], encoding='utf-8-sig')))
print(f"{'LCSC':<11} {'Cant':>4} {'Stock':>8} {'Tipo':<9} {'Precio $':>8}  Pieza (refs)")
avisos = []
for f in filas:
    cod, n = f['LCSC Part #'].strip(), int(f['Qty'])
    try:
        c = buscar(cod)
    except Exception as e:
        c, err = None, str(e)
    if not c:
        print(f"{cod:<11} {n:>4} {'?':>8} {'':<9} {'':>8}  {f['Comment']} ({f['Designator']})  <- NO ENCONTRADA")
        avisos.append(cod)
        continue
    stock = c.get('stockCount') or 0
    tipo = c.get('componentLibraryType') or ''
    precio = (c.get('componentPrices') or [{}])[0].get('productPrice')
    marca = '  <- POCO STOCK' if stock < 5 * n else ''
    if marca: avisos.append(cod)
    print(f"{cod:<11} {n:>4} {stock:>8} {tipo:<9} {precio!s:>8}  {f['Comment']} ({f['Designator']}){marca}")
    time.sleep(0.4)
print('avisos:', ', '.join(avisos) if avisos else 'ninguno')
