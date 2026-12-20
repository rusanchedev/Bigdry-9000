import sys, json, subprocess, pcbnew
pcb, rep = sys.argv[1:3]
BAD={'clearance','shorting_items','track_dangling','solder_mask_bridge','hole_clearance','via_dangling','tracks_crossing'}
for it in range(8):
    subprocess.run(['kicad-cli','pcb','drc','--severity-all','--format','json','-o',rep,pcb],capture_output=True)
    d=json.load(open(rep))
    uu=set()
    for v in d['violations']:
        if v['type'] in BAD:
            for i in v['items']:
                if i['description'].startswith(('Track','Via','Arc')): uu.add(i['uuid'])
    if not uu: break
    b=pcbnew.LoadBoard(pcb); n=0
    for t in list(b.GetTracks()):
        if str(t.m_Uuid.AsString()) in uu: b.Remove(t); n+=1
    pcbnew.SaveBoard(pcb,b); print('pasada',it,'pistas quitadas',n)
import collections
print({k:dict(collections.Counter(v['type'] for v in d.get(k,[]))) for k in ('violations','unconnected_items')})
