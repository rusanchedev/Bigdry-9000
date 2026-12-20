import pcbnew,sys
def hv(f):
    b=pcbnew.LoadBoard(f); s=set()
    for t in b.GetTracks():
        n=t.GetNetname()
        if any(k in n for k in ('AC_','PSU_L','K2_NO','FAN_')):
            s.add((n,t.GetLayer(),round(t.GetStart().x/1e5),round(t.GetStart().y/1e5),round(t.GetEnd().x/1e5),round(t.GetEnd().y/1e5),t.GetWidth()))
    return s
a=hv(sys.argv[1]); c=hv(sys.argv[2]); print('HV orig',len(a),'nuevo',len(c),'iguales',len(a&c))
