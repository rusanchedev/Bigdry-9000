import random
import unittest
import ds18b20 as D


class TestCrcYTemperatura(unittest.TestCase):
    def test_crc_ejemplo_de_maxim(self):
        # ROM de ejemplo de la nota AN27 de Maxim: 02 1C B8 01 00 00 00 -> A2
        self.assertEqual(D.crc8(bytes([0x02, 0x1C, 0xB8, 0x01, 0x00, 0x00, 0x00])), 0xA2)

    def test_crc_de_trama_completa_es_cero(self):
        rom = D.rom_valida(0x28, 0x123456)
        self.assertEqual(D.crc8(rom), 0)

    def test_valores_de_la_hoja_de_datos(self):
        # tabla de la hoja de datos: +25,0625 -> 0x0191 ; -10,125 -> 0xFF5E ; -55 -> 0xFC90
        self.assertEqual(D.temp_x10(D.memoria(0x0191)), 251)
        self.assertEqual(D.temp_x10(D.memoria(-0x00A2)), -101)
        self.assertEqual(D.temp_x10(D.memoria(0xFC90 - 0x10000)), -550)
        self.assertEqual(D.temp_x10(D.memoria(0x07D0)), 1250)
        self.assertEqual(D.temp_x10(D.memoria(0)), 0)

    def test_85_grados_es_valor_de_encendido(self):
        self.assertIsNone(D.temp_x10(D.memoria(0x0550)))

    def test_crc_mal_se_rechaza(self):
        m = bytearray(D.memoria(0x0191))
        m[0] ^= 1
        self.assertIsNone(D.temp_x10(bytes(m)))


class TestBusqueda(unittest.TestCase):
    def test_sin_dispositivos(self):
        self.assertEqual(D.buscar_todas(D.BusSimulado([])), ([], 0))

    def test_un_dispositivo(self):
        r = D.rom_valida(0x28, 0xABCDEF)
        hallados, err = D.buscar_todas(D.BusSimulado([r]))
        self.assertEqual((hallados, err), ([r], 0))

    def test_dos_dispositivos_como_en_la_placa(self):
        a = D.rom_valida(0x28, 0x1111111111)
        b = D.rom_valida(0x28, 0x2222222222)
        hallados, err = D.buscar_todas(D.BusSimulado([a, b]))
        self.assertEqual(err, 0)
        self.assertEqual(sorted(hallados), sorted([a, b]))

    def test_muchos_dispositivos_aleatorios(self):
        rng = random.Random(5)
        for _ in range(30):
            n = rng.randint(1, 6)
            roms = list({D.rom_valida(0x28, rng.getrandbits(48)) for _ in range(n)})
            hallados, err = D.buscar_todas(D.BusSimulado(roms))
            self.assertEqual(err, 0)
            self.assertEqual(sorted(hallados), sorted(roms))

    def test_rom_con_crc_malo_da_error(self):
        r = bytearray(D.rom_valida(0x28, 0x777))
        r[7] ^= 0xFF
        hallados, err = D.buscar_todas(D.BusSimulado([bytes(r)]))
        self.assertEqual(hallados, [])
        self.assertEqual(err, 1)


if __name__ == "__main__":
    unittest.main()
