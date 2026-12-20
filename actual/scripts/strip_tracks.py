import sys, pcbnew
b=pcbnew.LoadBoard(sys.argv[1])
ts=list(b.GetTracks())
for t in ts: b.Remove(t)
pcbnew.SaveBoard(sys.argv[1],b); print('quitadas',len(ts))
