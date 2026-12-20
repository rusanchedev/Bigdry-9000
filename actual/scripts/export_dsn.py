import sys, pcbnew
b=pcbnew.LoadBoard(sys.argv[1])
print('pistas',len(b.GetTracks()),'dsn',pcbnew.ExportSpecctraDSN(b,sys.argv[2]))
