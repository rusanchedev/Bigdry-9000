"""Patrones del zumbador. Port de comun/bigdry_zumbador.c. Todos los patrones son finitos."""

P_CORTO = (100,)
P_LARGO = (500,)
P_ALARMA = (200, 150, 200, 150, 200)


class Zumbador:
    def __init__(self):
        self.seg = ()
        self.idx = 0
        self.id = 0
        self.t_ini = 0
        self.activo = False

    def pedir(self, pitido, now):
        if pitido < 1 or pitido > 3:
            return
        if self.activo and self.id > pitido:
            return
        self.seg = {1: P_CORTO, 2: P_LARGO}.get(pitido, P_ALARMA)
        self.id = pitido
        self.idx = 0
        self.t_ini = now
        self.activo = True

    def paso(self, now):
        if not self.activo:
            return False
        while self.idx < len(self.seg) and now - self.t_ini >= self.seg[self.idx]:
            self.t_ini += self.seg[self.idx]
            self.idx += 1
        if self.idx >= len(self.seg):
            self.activo = False
            return False
        return self.idx % 2 == 0
