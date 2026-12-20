"""Programación semanal (referencia de comun/bigdry_prog.c). Minuto de la semana: 0 = lunes 00:00."""


def prog_en(progs, w):
    """progs: lista de dicts con on, dias (máscara bit0=lunes), ini, fin (min), objetivo, modo, fan.
    Devuelve el índice del programa activo o -1."""
    w %= 10080
    d, m = divmod(w, 1440)
    for i, q in enumerate(progs):
        if not q["on"]:
            continue
        if q["ini"] < q["fin"]:
            if (q["dias"] >> d) & 1 and q["ini"] <= m < q["fin"]:
                return i
        elif ((q["dias"] >> d) & 1 and m >= q["ini"]) or ((q["dias"] >> ((d + 6) % 7)) & 1 and m < q["fin"]):
            return i
    return -1


class Planificador:
    """Solo actúa cuando cambia el periodo; sin hora no hace nada."""

    def __init__(self):
        self.ultimo = -2

    def reevaluar(self):
        self.ultimo = -2

    def paso(self, progs, hora_ok, w):
        if not any(q["on"] for q in progs):
            self.ultimo = -2
            return None
        if not hora_ok:
            return None
        act = prog_en(progs, w)
        if act == self.ultimo:
            return None
        self.ultimo = act
        if act >= 0:
            q = progs[act]
            return dict(power=1, modo=q["modo"], objetivo=q["objetivo"], fan=q["fan"])
        return dict(power=0)
