import json,sys,urllib.request
def q(k,n=15):
    r=urllib.request.Request('https://jlcpcb.com/api/overseas-pcb-order/v1/shoppingCart/smtGood/selectSmtComponentList',data=json.dumps({"keyword":k,"currentPage":1,"pageSize":n}).encode(),headers={'Content-Type':'application/json'})
    d=json.load(urllib.request.urlopen(r,timeout=30))
    L=(d.get('data') or {}).get('componentPageInfo',{}).get('list') or []
    print('==',k,len(L))
    for c in L:
        p=c.get('componentPrices') or [{}]
        print(' ',c.get('componentCode'),c.get('componentModelEn'),'|',c.get('erpComponentName'),'|',c.get('componentSpecificationEn'),'| stock',c.get('stockCount'),c.get('componentLibraryType'),'| $',p[0].get('productPrice'))
for k in sys.argv[1:]: q(k)
