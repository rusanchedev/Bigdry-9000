"""Protocolo UART BigDry (ver ../PROTOCOLO_UART.md). Referencia ejecutable."""
import struct

SOF = 0x7E
MAX_DATOS = 32

T_PING, T_SET, T_PAIR_START = 0x01, 0x02, 0x03
T_STATE, T_PAIR_STATE = 0x81, 0x83

# estados
OFF, IDLE, WAIT_RESTART, COOLING, DEFROST, TANK_FULL, FAULT = range(7)
# modos
M_AUTO, M_ROPA = 0, 1
# fallos
F_SENSOR, F_TANK, F_HOT, F_COLD = 0x01, 0x02, 0x04, 0x08


def crc16(datos, crc=0xFFFF):
    for b in datos:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def codificar(tipo, datos=b""):
    if len(datos) > MAX_DATOS:
        raise ValueError("datos demasiado largos")
    cuerpo = bytes([len(datos), tipo]) + bytes(datos)
    return bytes([SOF]) + cuerpo + crc16(cuerpo).to_bytes(2, "big")


class Analizador:
    """Recibe bytes de uno en uno y devuelve tramas completas (tipo, datos)."""

    def __init__(self):
        self.buf = bytearray()
        self.descartadas = 0

    def push(self, byte):
        self.buf.append(byte)
        salida = []
        while True:
            while self.buf and self.buf[0] != SOF:
                del self.buf[0]
            if len(self.buf) < 2:
                break
            n = self.buf[1]
            if n > MAX_DATOS:
                del self.buf[0]
                self.descartadas += 1
                continue
            total = 1 + 2 + n + 2
            if len(self.buf) < total:
                break
            cuerpo = bytes(self.buf[1:3 + n])
            if crc16(cuerpo) == int.from_bytes(self.buf[3 + n:total], "big"):
                salida.append((self.buf[2], bytes(self.buf[3:3 + n])))
                del self.buf[:total]
            else:
                del self.buf[0]
                self.descartadas += 1
        return salida


# ---- mensajes ----
def msg_ping(seq):
    return codificar(T_PING, bytes([seq & 0xFF]))


def msg_set(power, target_rh, fan, modo=0):
    return codificar(T_SET, bytes([1 if power else 0, target_rh, 1 if fan else 0, modo]))


def msg_pair_start():
    return codificar(T_PAIR_START)


def msg_state(state, power, target, fan, faults, rh_x10, temp_x10, wait_s, modo=0, nivel=255):
    return codificar(T_STATE, struct.pack(">BBBBBBBHhH", state, power, target, fan, faults,
                                          modo, nivel, rh_x10, temp_x10, wait_s))


def msg_pair_state(pair):
    return codificar(T_PAIR_STATE, bytes([pair]))


def decodificar_state(datos):
    if len(datos) != 13:
        raise ValueError("STATE de longitud incorrecta")
    s, p, t, f, fl, m, nv, rh, tmp, w = struct.unpack(">BBBBBBBHhH", datos)
    return dict(state=s, power=p, target=t, fan=f, faults=fl, modo=m, nivel=nv, rh_x10=rh,
                temp_x10=tmp, wait_s=w)


def decodificar_set(datos):
    if len(datos) != 4:
        raise ValueError("SET de longitud incorrecta")
    return dict(power=datos[0], target=datos[1], fan=datos[2], modo=datos[3])


# ---- hora y programación semanal ----
T_TIME, T_PROG_SET, T_PROG_GET, T_PROG = 0x04, 0x05, 0x06, 0x84
T_WIFI_CFG, T_WIFI_STATE = 0x07, 0x85
WIFI_SIN_CONFIG, WIFI_CONECTANDO, WIFI_CONECTADO, WIFI_AP, WIFI_FALLO = range(5)
HORA_MANUAL, HORA_RTC, HORA_ZIGBEE = 1, 2, 3


def msg_time(semmin, fuente=HORA_MANUAL):
    return codificar(T_TIME, struct.pack(">HB", semmin, fuente))


def msg_prog_set(idx, on, dias, ini, fin, objetivo, modo, fan, tipo=T_PROG_SET):
    return codificar(tipo, struct.pack(">BBBHHBBB", idx, 1 if on else 0, dias, ini, fin, objetivo, modo, 1 if fan else 0))


def msg_prog_get():
    return codificar(T_PROG_GET)


def msg_prog(idx, on, dias, ini, fin, objetivo, modo, fan):
    return msg_prog_set(idx, on, dias, ini, fin, objetivo, modo, fan, tipo=T_PROG)


def msg_wifi_cfg():
    return codificar(T_WIFI_CFG)


def msg_wifi_state(estado, ip=(0, 0, 0, 0), ap_n=0, clave=""):
    c = clave.encode("ascii")[:8].ljust(8, b"\0")
    return codificar(T_WIFI_STATE, struct.pack(">B4BH", estado, *ip, ap_n) + c)
