import re, sys, pcbnew
pcb, sch, netf = sys.argv[1:4]
t=open(sch).read(); nt=open(netf).read()
root=re.search(r'\(uuid "([^"]+)"\)',t).group(1)
uu={}
for m in re.finditer(r'\n\t\(symbol\n\t\t\(lib_id "[^"]+"\).*?\n\t\t\(uuid "([^"]+)"\).*?\(property "Reference" "([^"]+)"',t,re.S):
    uu[m.group(2)]=m.group(1)
fp={}
for m in re.finditer(r'\(comp\s+\(ref "([^"]+)"\)(.*?)\n\t\t\)',nt,re.S):
    f=re.search(r'\(footprint "([^"]*)"\)',m.group(2)); fp[m.group(1)]=f.group(1) if f else ''
b=pcbnew.LoadBoard(pcb); n=0
for f in b.GetFootprints():
    r=str(f.GetReference())
    if r in uu:
        f.SetPath(pcbnew.KIID_PATH('/'+uu[r])); n+=1
        if fp.get(r): f.SetFPIDAsString(fp[r])
        f.SetSheetname('Root') if hasattr(f,'SetSheetname') else None
        if hasattr(f,'SetSheetfile'): f.SetSheetfile('BigDry_ESP32C6.kicad_sch')
    elif r.startswith('H'):
        f.SetBoardOnly(True)
    else: print('sin símbolo:',r)
pcbnew.SaveBoard(pcb,b); print('enlazadas',n)
