import sys,pcbnew
b=pcbnew.LoadBoard(sys.argv[1]); print('import',pcbnew.ImportSpecctraSES(b,sys.argv[2])); print('pistas',len(b.GetTracks())); b.Save(sys.argv[1])
