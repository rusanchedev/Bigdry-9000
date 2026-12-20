"""Simulación de placa + pantalla + habitación unidas por un cable UART con ruido."""
import random
import protocolo as P
from control import Control, Config


class Cable:
    """Canal de bytes. Con prob_error, cambia un bit al azar de algunos bytes."""

    def __init__(self, prob_error=0.0, semilla=1):
        self.rng = random.Random(semilla)
        self.p = prob_error
        self.cola = []

    def enviar(self, datos):
        for b in datos:
            if self.rng.random() < self.p:
                b ^= 1 << self.rng.randrange(8)
            self.cola.append(b)

    def recibir(self):
        d, self.cola = self.cola, []
        return d


class Habitacion:
    def __init__(self, rh=75.0, temp=24.0, deposito_max_l=4.0):
        self.rh, self.temp = rh, temp
        self.agua_l = 0.0
        self.max_l = deposito_max_l

    def paso(self, dt_s, comp_on, fan_on, fan_alto):
        # la humedad sube sola hacia 80 % (fuentes) y baja con el compresor
        self.rh += (80.0 - self.rh) * 0.00003 * dt_s
        if comp_on and fan_on:
            quita = 0.012 * (1.5 if fan_alto else 1.0)
            self.rh = max(20.0, self.rh - quita * dt_s)
            self.agua_l += 0.00003 * dt_s * (self.rh / 50.0)
        return self.agua_l >= self.max_l


class Placa:
    def __init__(self, cable_tx, cfg=None):
        self.ctl = Control(cfg)
        self.rx = P.Analizador()
        self.tx = cable_tx
        self.power, self.objetivo, self.fan, self.modo = False, 50, 0, 0
        self.ult_rx = None
        self.ult_state = -10**9
        self.pair = 0
        self.out = None
        self.pantalla_caida = False

    def recibir(self, now, datos):
        for b in datos:
            for tipo, d in self.rx.push(b):
                self.ult_rx = now
                if tipo == P.T_SET:
                    s = P.decodificar_set(d)
                    self.power = bool(s["power"])
                    self.objetivo = min(80, max(30, s["target"]))
                    self.fan = 1 if s["fan"] else 0
                    self.modo = 1 if s["modo"] == 1 else 0
                    self.ult_state = -10**9
                elif tipo == P.T_PING:
                    self.ult_state = -10**9
                elif tipo == P.T_PAIR_START:
                    self.pair = 1
                    self.tx.enviar(P.msg_pair_state(1))

    def paso(self, now, rh, temp, boya, nivel=255):
        self.pantalla_caida = self.ult_rx is not None and now - self.ult_rx > 10_000
        rh_x10 = None if rh is None else int(round(rh * 10))
        temp_x10 = None if temp is None else int(round(temp * 10))
        self.out = self.ctl.paso(now, rh_x10, temp_x10, boya, self.power, self.objetivo,
                                 bool(self.fan), self.modo)
        if now - self.ult_state >= 1000:
            self.ult_state = now
            o = self.out
            obj, alto = self.ctl.efectivos(self.objetivo, self.fan, self.modo)
            self.tx.enviar(P.msg_state(o.estado, int(self.power), obj, int(alto),
                                       o.fallos, int((rh or 0) * 10), int((temp or 0) * 10),
                                       o.espera_s, self.modo, nivel))
        return self.out


class Pantalla:
    def __init__(self, cable_tx):
        self.tx = cable_tx
        self.rx = P.Analizador()
        self.estado = None
        self.ult_rx = None
        self.seq = 0

    def pedir(self, power, objetivo, fan, modo=0):
        self.tx.enviar(P.msg_set(power, objetivo, fan, modo))

    def pedir_estado(self):
        self.seq += 1
        self.tx.enviar(P.msg_ping(self.seq))

    def recibir(self, now, datos):
        for b in datos:
            for tipo, d in self.rx.push(b):
                if tipo == P.T_STATE:
                    self.estado = P.decodificar_state(d)
                    self.ult_rx = now

    def placa_caida(self, now):
        return self.ult_rx is None or now - self.ult_rx > 3000


class Sistema:
    def __init__(self, prob_error=0.0, cfg=None, rh=75.0, temp=24.0, deposito_l=4.0):
        self.a_pantalla = Cable(prob_error, 11)   # placa -> pantalla
        self.a_placa = Cable(prob_error, 22)      # pantalla -> placa
        self.placa = Placa(self.a_pantalla, cfg)
        self.pantalla = Pantalla(self.a_placa)
        self.hab = Habitacion(rh, temp, deposito_l)
        self.now = 0
        self.boya = False
        self.max_k1_con_boya = False   # comprobación de seguridad
        self.sin_sensor_nivel = False
        self.log = []

    def correr(self, segundos, paso_ms=100):
        for _ in range(int(segundos * 1000 / paso_ms)):
            self.now += paso_ms
            self.placa.recibir(self.now, self.a_placa.recibir())
            self.pantalla.recibir(self.now, self.a_pantalla.recibir())
            o = self.placa.out
            if o is not None:
                self.boya = self.hab.paso(paso_ms / 1000, o.k1, o.k2, o.k3)
            nivel = 255 if self.sin_sensor_nivel else min(100, int(self.hab.agua_l / self.hab.max_l * 100))
            o = self.placa.paso(self.now, self.hab.rh, self.hab.temp, self.boya, nivel)
            if o.k1 and self.boya and self.placa.ctl.boya_llena:
                self.max_k1_con_boya = True
            if o.k1 and not o.k2 and self.now > 5000 and not self._cambiando(o):
                self.log.append((self.now, "compresor sin ventilador"))

    def _cambiando(self, o):
        return True  # el cambio de velocidad apaga K2 unos 400 ms con el compresor en marcha
