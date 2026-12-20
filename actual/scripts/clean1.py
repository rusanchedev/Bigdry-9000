import sys, json, pcbnew
pcb, rep = sys.argv[1:3]
BAD={'clearance','shorting_items','track_dangling','solder_mask_bridge','hole_clearance','via_dangling','tracks_crossing'}
d=json.load(open(rep)); uu=set()
for v in d['violations']:
    if v['type'] in BAD:
        for i in v['items']:
            if i['description'].startswith(('Track','Via','Arc')): uu.add(i['uuid'])
b=pcbnew.LoadBoard(pcb); n=0
for t in list(b.GetTracks()):
    if str(t.m_Uuid.AsString()) in uu: b.Remove(t); n+=1
pcbnew.SaveBoard(pcb,b); print(n)
