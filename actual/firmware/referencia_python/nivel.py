"""Sensor de nivel A02YYUW (UART 9600 baudios). Port de comun/bigdry_nivel.c.

Trama del sensor: 0xFF, distancia alta, distancia baja, suma. La suma es (0xFF + alta + baja) & 0xFF.
La distancia es la que hay del sensor a la superficie del agua, en milímetros.
"""

SIN_DATO = 255
DIST_MIN_MM = 30       # zona ciega del sensor
DIST_MAX_MM = 4500
# VALORES DE PRUEBA: hay que medirlos en el depósito real (distancia con el depósito vacío y lleno)
VACIO_MM_DEFECTO = 300
LLENO_MM_DEFECTO = 60


class AnalizadorA02:
    def __init__(self):
        self.buf = bytearray()

    def push(self, byte):
        """Devuelve la distancia en mm cuando se completa una trama válida, si no None."""
        self.buf.append(byte)
        while True:
            while self.buf and self.buf[0] != 0xFF:
                del self.buf[0]
            if len(self.buf) < 4:
                return None
            if ((0xFF + self.buf[1] + self.buf[2]) & 0xFF) == self.buf[3]:
                d = (self.buf[1] << 8) | self.buf[2]
                del self.buf[:4]
                return d
            del self.buf[0]


def nivel_porcentaje(dist_mm, vacio_mm=VACIO_MM_DEFECTO, lleno_mm=LLENO_MM_DEFECTO):
    """0..100 %, o SIN_DATO si la medida no es válida o la calibración no tiene sentido."""
    if dist_mm is None or dist_mm < DIST_MIN_MM or dist_mm > DIST_MAX_MM:
        return SIN_DATO
    if vacio_mm <= lleno_mm:
        return SIN_DATO
    n = (vacio_mm - dist_mm) * 100 // (vacio_mm - lleno_mm)
    return max(0, min(100, n))


def trama_a02(dist_mm):
    h, l = dist_mm >> 8, dist_mm & 0xFF
    return bytes([0xFF, h, l, (0xFF + h + l) & 0xFF])
