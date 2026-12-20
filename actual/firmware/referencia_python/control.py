"""Lógica de control de la placa. Sin hardware: recibe lecturas, devuelve salidas.
Tiempos en milisegundos, humedad en % x10, temperatura en °C x10."""
from dataclasses import dataclass
from protocolo import (OFF, IDLE, WAIT_RESTART, COOLING, DEFROST, TANK_FULL, FAULT,
                       F_SENSOR, F_TANK, F_HOT, F_COLD)

NUNCA = -10**9


@dataclass
class Config:
    hist_x10: int = 20            # histéresis +-2 %
    min_off_ms: int = 180_000     # parada mínima del compresor
    min_on_ms: int = 60_000       # marcha mínima
    desescarche_tras_ms: int = 45 * 60_000
    desescarche_dur_ms: int = 10 * 60_000
    ventilador_post_ms: int = 30_000
    boya_filtro_ms: int = 2_000
    sensor_timeout_ms: int = 30_000
    temp_min_x10: int = 50
    temp_max_x10: int = 400
    rele_pausa_ms: int = 200
    ropa_rh: int = 35             # objetivo fijo del modo Ropa (%)


@dataclass
class Salidas:
    k1: bool = False      # compresor
    k2: bool = False      # ventilador encendido
    k3: bool = False      # ventilador: False = baja, True = alta
    estado: int = OFF
    fallos: int = 0
    espera_s: int = 0
    pitido: int = 0       # 0 nada, 1 corto, 2 largo, 3 alarma (solo un paso)


class Control:
    def __init__(self, cfg=None):
        self.cfg = cfg or Config()
        self.iniciado = False
        self.out = Salidas()
        self.comp = False
        self.comp_cambio = NUNCA
        self.ultimo_paro = None
        self.acum_marcha = 0
        self.t_prev = None
        self.defrost_ini = None
        self.fan_post_hasta = NUNCA
        self.k2_off_desde = NUNCA
        self.k3_cambio = NUNCA
        self.ult_lectura = None
        self.ult_rh = None
        self.ult_temp = None
        self.boya_desde = None
        self.boya_llena = False
        self.power_prev = False
        self.estado_prev = OFF

    # --- compresor ---
    def _comp_set(self, now, on):
        if on == self.comp:
            return
        self.comp = on
        self.comp_cambio = now
        if not on:
            self.ultimo_paro = now

    def efectivos(self, objetivo, ventilador_alto, modo):
        """Ajustes que de verdad se aplican: el modo Ropa fija objetivo y ventilador alto."""
        if modo == 1:
            return self.cfg.ropa_rh, True
        return objetivo, bool(ventilador_alto)

    def paso(self, now, rh_x10, temp_x10, boya_llena, power, objetivo, ventilador_alto, modo=0):
        c = self.cfg
        objetivo, ventilador_alto = self.efectivos(objetivo, ventilador_alto, modo)
        if not self.iniciado:
            self.iniciado = True
            self.ultimo_paro = now          # la espera de seguridad cuenta desde el arranque
            self.ult_lectura = now
            self.k2_off_desde = now
            self.k3_cambio = now
            self.t_prev = now
        dt = now - self.t_prev
        self.t_prev = now

        # boya con filtro en ambos sentidos
        if boya_llena != self.boya_llena:
            if self.boya_desde is None:
                self.boya_desde = now
            if now - self.boya_desde >= c.boya_filtro_ms:
                self.boya_llena = boya_llena
                self.boya_desde = None
        else:
            self.boya_desde = None

        # sensor
        lectura_ok = rh_x10 is not None and temp_x10 is not None
        if lectura_ok:
            self.ult_lectura = now
            self.ult_rh, self.ult_temp = rh_x10, temp_x10
        else:
            # sin lectura nueva se usa la última conocida hasta que salte el tiempo límite
            rh_x10, temp_x10 = self.ult_rh, self.ult_temp
        fallos = 0
        if now - self.ult_lectura >= c.sensor_timeout_ms:
            fallos |= F_SENSOR
        if lectura_ok:
            if temp_x10 > c.temp_max_x10:
                fallos |= F_HOT
            if temp_x10 < c.temp_min_x10:
                fallos |= F_COLD
        if self.boya_llena:
            fallos |= F_TANK

        estado = OFF
        espera = 0
        fan_quiere = False
        parada_normal = False

        if not power:
            self._comp_set(now, False)
            self.defrost_ini = None
            self.acum_marcha = 0
            self.fan_post_hasta = NUNCA
        elif fallos:
            self._comp_set(now, False)
            self.defrost_ini = None
            self.fan_post_hasta = NUNCA
            estado = TANK_FULL if fallos & F_TANK else FAULT
        elif rh_x10 is None:
            self._comp_set(now, False)      # aún no hay ninguna lectura: esperar
            estado = IDLE
        else:
            estado = IDLE
            if self.comp:
                self.acum_marcha += dt
            if self.defrost_ini is not None:
                estado = DEFROST
                fan_quiere = True
                if now - self.defrost_ini >= c.desescarche_dur_ms:
                    self.defrost_ini = None
                    self.acum_marcha = 0
                    estado = IDLE
            if self.defrost_ini is None:
                alto = objetivo * 10 + c.hist_x10
                bajo = objetivo * 10 - c.hist_x10
                if self.comp:
                    if self.acum_marcha >= c.desescarche_tras_ms:
                        self._comp_set(now, False)
                        self.defrost_ini = now
                        estado = DEFROST
                        fan_quiere = True
                    elif rh_x10 <= bajo and now - self.comp_cambio >= c.min_on_ms:
                        self._comp_set(now, False)
                        parada_normal = True
                        self.fan_post_hasta = now + c.ventilador_post_ms
                    else:
                        estado = COOLING
                else:
                    if rh_x10 >= alto:
                        falta = c.min_off_ms - (now - self.ultimo_paro)
                        if falta > 0:
                            estado = WAIT_RESTART
                            espera = (falta + 999) // 1000
                        else:
                            self._comp_set(now, True)
                            estado = COOLING
        if estado == COOLING:
            fan_quiere = True
        if now < self.fan_post_hasta and power:
            fan_quiere = True

        # --- ventilador: K2 abre antes de mover K3 y cierra después ---
        o = self.out
        k2, k3 = o.k2, o.k3
        if not fan_quiere:
            k2 = False
        elif k3 != ventilador_alto:
            k2 = False
        elif now - self.k3_cambio >= c.rele_pausa_ms:
            k2 = True
        if o.k2 and not k2:
            self.k2_off_desde = now
        if not k2 and k3 != ventilador_alto and now - self.k2_off_desde >= c.rele_pausa_ms:
            k3 = ventilador_alto
            self.k3_cambio = now

        # pitidos por eventos
        pitido = 0
        if power != self.power_prev:
            pitido = 1
        if estado != self.estado_prev and estado in (TANK_FULL, FAULT):
            pitido = 3
        self.power_prev = power
        self.estado_prev = estado

        self.out = Salidas(k1=self.comp, k2=k2, k3=k3, estado=estado, fallos=fallos,
                           espera_s=espera, pitido=pitido)
        return self.out
