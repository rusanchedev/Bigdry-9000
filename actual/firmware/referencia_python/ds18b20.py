"""DS18B20. Port de comun/bigdry_ds18b20.c, con un bus 1-Wire simulado para probar la búsqueda."""


def crc8(datos):
    crc = 0
    for b in datos:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8C if crc & 1 else crc >> 1
    return crc


def temp_x10(sp):
    if len(sp) != 9 or crc8(sp[:8]) != sp[8]:
        return None
    raw = int.from_bytes(sp[0:2], "little", signed=True)
    if raw == 0x0550:
        return None
    # división entera hacia cero, como en C
    n = raw * 10 + (8 if raw >= 0 else -8)
    return int(n / 16)


def memoria(raw):
    """Memoria de 9 bytes de un sensor que mide `raw` (1/16 °C), para las pruebas."""
    b = bytearray(raw.to_bytes(2, "little", signed=True)) + bytearray([0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10])
    return bytes(b) + bytes([crc8(b)])


def rom_valida(familia, serie):
    base = bytes([familia]) + serie.to_bytes(6, "little")
    return base + bytes([crc8(base)])


class BusSimulado:
    """Varios dispositivos en el mismo cable. Responden a la búsqueda de ROM como en el chip real."""

    def __init__(self, roms):
        self.roms = [bytes(r) for r in roms]
        self.activos = []
        self.pos = 0
        self.fase = "idle"
        self.cmd = 0
        self.bits_cmd = 0
        self.sub = 0

    def _bit_rom(self, rom, n):
        return (rom[n // 8] >> (n % 8)) & 1

    def reset(self):
        self.activos = list(self.roms)
        self.fase = "cmd"
        self.cmd, self.bits_cmd, self.pos, self.sub = 0, 0, 0, 0
        return bool(self.roms)

    def escribir_bit(self, bit):
        if self.fase == "cmd":
            self.cmd |= bit << self.bits_cmd
            self.bits_cmd += 1
            if self.bits_cmd == 8:
                self.fase = "buscar" if self.cmd == 0xF0 else "otro"
        elif self.fase == "buscar" and self.sub == 2:
            # el maestro dice qué bit sigue: se quedan los que coinciden
            self.activos = [r for r in self.activos if self._bit_rom(r, self.pos) == bit]
            self.pos += 1
            self.sub = 0

    def leer_bit(self):
        if self.fase != "buscar":
            return 1
        if self.sub == 0:
            self.sub = 1
            if not self.activos:
                return 1
            v = 1
            for r in self.activos:
                v &= self._bit_rom(r, self.pos)
            return v
        self.sub = 2
        if not self.activos:
            return 1
        v = 1
        for r in self.activos:
            v &= 1 - self._bit_rom(r, self.pos)
        return v


def buscar_todas(bus, maximo=16):
    """Algoritmo de búsqueda de ROM (Maxim AN187). Devuelve (lista de ROM, errores)."""
    ult_disc, ultimo, rom = 0, False, bytearray(8)
    hallados, errores = [], 0
    for _ in range(maximo):
        if ultimo:
            break
        if not bus.reset():
            break
        for i in range(8):
            bus.escribir_bit((0xF0 >> i) & 1)
        num_bit, ult_cero, num_byte, mascara = 1, 0, 0, 1
        error = False
        while num_byte < 8:
            bit = bus.leer_bit()
            comp = bus.leer_bit()
            if bit and comp:
                error = True
                break
            if bit != comp:
                d = bit
            else:
                if num_bit < ult_disc:
                    d = 1 if rom[num_byte] & mascara else 0
                else:
                    d = 1 if num_bit == ult_disc else 0
                if not d:
                    ult_cero = num_bit
            if d:
                rom[num_byte] |= mascara
            else:
                rom[num_byte] &= ~mascara & 0xFF
            bus.escribir_bit(d)
            num_bit += 1
            mascara = (mascara << 1) & 0xFF
            if mascara == 0:
                num_byte += 1
                mascara = 1
        if error:
            errores += 1
            break
        ult_disc = ult_cero
        if ult_cero == 0:
            ultimo = True
        if crc8(rom) != 0:
            errores += 1
            break
        hallados.append(bytes(rom))
    return hallados, errores
