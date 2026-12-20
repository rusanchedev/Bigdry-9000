import unittest
import protocolo as P
from control import Control, Config
from simulador import Sistema
from zumbador import Zumbador
import nivel as N


VECTORES = {
    "ping": P.msg_ping(7),
    "set": P.msg_set(1, 50, 1),
    "set_ropa": P.msg_set(1, 50, 1, 1),
    "pair_start": P.msg_pair_start(),
    "state": P.msg_state(3, 1, 50, 1, 0, 655, -35, 0),
    "state_ropa": P.msg_state(3, 1, 35, 1, 0, 655, -35, 0, 1, 40),
    "pair_state": P.msg_pair_state(2),
}
VEC_PROG = {
    "time": P.msg_time(3 * 1440 + 905, 3),
    "prog_set": P.msg_prog_set(2, 1, 0b0011111, 480, 1320, 55, 1, 0),
    "prog_get": P.msg_prog_get(),
    "prog": P.msg_prog(0, 1, 0b1100000, 600, 1200, 45, 0, 1),
    "wifi_cfg": P.msg_wifi_cfg(),
    "wifi_state": P.msg_wifi_state(3, (192, 168, 4, 1), 4821, "K7mQ2xRt"),
}
VECTORES_HEX = {
    "ping": "7e010107b87a",
    "set": "7e040201320100a272",
    "set_ropa": "7e040201320101b253",
    "pair_start": "7e00032d6c",
    "state": "7e0d81030132010000ff028fffdd000089c8",
    "state_ropa": "7e0d8103012301000128028fffdd00001b45",
    "pair_state": "7e0183029525",
}


class TestProtocolo(unittest.TestCase):
    def test_crc_estandar(self):
        self.assertEqual(P.crc16(b"123456789"), 0x29B1)

    def test_ida_y_vuelta(self):
        an = P.Analizador()
        tr = P.msg_state(3, 1, 50, 1, 0, 655, -35, 0)
        got = []
        for b in tr:
            got += an.push(b)
        self.assertEqual(len(got), 1)
        self.assertEqual(got[0][0], P.T_STATE)
        d = P.decodificar_state(got[0][1])
        self.assertEqual((d["rh_x10"], d["temp_x10"], d["state"]), (655, -35, 3))

    def test_trama_corrupta_se_descarta(self):
        tr = bytearray(P.msg_set(1, 50, 0))
        tr[4] ^= 0x04
        an = P.Analizador()
        got = []
        for b in tr:
            got += an.push(b)
        self.assertEqual(got, [])

    def test_resincroniza_tras_basura_y_sof_falso(self):
        buen = P.msg_set(1, 45, 1)
        flujo = bytes([0x00, 0x7E, 0x05, 0x99]) + buen + bytes([0x7E]) + buen
        an = P.Analizador()
        got = []
        for b in flujo:
            got += an.push(b)
        self.assertEqual(len(got), 2)

    def test_0x7e_dentro_de_datos(self):
        tr = P.codificar(0x10, bytes([0x7E, 0x7E, 0x00]))
        an = P.Analizador()
        got = []
        for b in tr:
            got += an.push(b)
        self.assertEqual(got, [(0x10, bytes([0x7E, 0x7E, 0x00]))])

    def test_vectores_para_c(self):
        # estos mismos vectores se comprueban en test_c/test_main.c
        for nombre, trama in VECTORES.items():
            self.assertEqual(trama.hex(), VECTORES_HEX[nombre], nombre)


class TestZumbador(unittest.TestCase):
    def test_corto(self):
        z = Zumbador()
        self.assertFalse(z.paso(0))
        z.pedir(1, 1000)
        self.assertTrue(z.paso(1000))
        self.assertTrue(z.paso(1099))
        self.assertFalse(z.paso(1100))
        self.assertFalse(z.activo)

    def test_alarma_tres_pitidos_y_termina(self):
        z = Zumbador()
        z.pedir(3, 5000)
        esperado = {5100: True, 5250: False, 5400: True, 5600: False, 5800: True, 6000: False}
        for t, v in esperado.items():
            self.assertEqual(z.paso(t), v, t)
        self.assertFalse(z.activo)

    def test_aviso_menor_no_pisa_la_alarma(self):
        z = Zumbador()
        z.pedir(3, 9000)
        z.pedir(1, 9010)
        self.assertEqual(z.id, 3)

    def test_siempre_termina(self):
        z = Zumbador()
        z.pedir(3, 9000)
        self.assertFalse(z.paso(9000 + 3_600_000))
        self.assertFalse(z.activo)

    def test_el_control_pide_pitidos(self):
        c = Control()
        z = Zumbador()
        sonidos = []
        entrada = dict(rh_x10=700, temp_x10=240, boya_llena=False, power=True, objetivo=50,
                       ventilador_alto=False, modo=0)
        for t in range(0, 185_000, 100):
            o = c.paso(t, **entrada)
            z.pedir(o.pitido, t)
            sonidos.append(z.paso(t))
        self.assertTrue(any(sonidos), "al encender debe sonar")
        self.assertFalse(sonidos[-1])
        # al llenarse el depósito suena la alarma
        z = Zumbador()
        pitidos = []
        for t in range(185_000, 190_000, 100):
            o = c.paso(t, **dict(entrada, boya_llena=True))
            pitidos.append(o.pitido)
        self.assertIn(3, pitidos)


class TestNivel(unittest.TestCase):
    def test_trama_del_sensor(self):
        an = N.AnalizadorA02()
        res = [an.push(b) for b in N.trama_a02(1234)]
        self.assertEqual(res, [None, None, None, 1234])

    def test_suma_mala_se_descarta_y_resincroniza(self):
        an = N.AnalizadorA02()
        mala = bytearray(N.trama_a02(500)); mala[3] ^= 0x01
        flujo = bytes([0x12, 0xFF]) + bytes(mala) + N.trama_a02(700)
        hallados = [d for d in (an.push(b) for b in flujo) if d is not None]
        self.assertEqual(hallados, [700])

    def test_porcentaje(self):
        self.assertEqual(N.nivel_porcentaje(300), 0)     # vacío
        self.assertEqual(N.nivel_porcentaje(60), 100)    # lleno
        self.assertEqual(N.nivel_porcentaje(180), 50)
        self.assertEqual(N.nivel_porcentaje(40), 100)    # por encima del lleno: se recorta
        self.assertEqual(N.nivel_porcentaje(400), 0)     # por debajo del vacío: se recorta

    def test_medidas_invalidas_dan_sin_dato(self):
        self.assertEqual(N.nivel_porcentaje(10), N.SIN_DATO)       # zona ciega
        self.assertEqual(N.nivel_porcentaje(5000), N.SIN_DATO)
        self.assertEqual(N.nivel_porcentaje(None), N.SIN_DATO)
        self.assertEqual(N.nivel_porcentaje(100, vacio_mm=60, lleno_mm=300), N.SIN_DATO)  # calibración al revés

    def test_el_nivel_viaja_en_state_y_sube_con_el_agua(self):
        s = Sistema(rh=75.0, deposito_l=4.0)
        s.correr(2)
        s.pantalla.pedir(1, 40, 1)
        s.correr(3600)
        n1 = s.pantalla.estado["nivel"]
        s.correr(3600)
        n2 = s.pantalla.estado["nivel"]
        self.assertTrue(0 <= n1 <= n2 <= 100)
        self.assertGreater(n2, 0)

    def test_sin_sensor_el_estado_dice_sin_dato(self):
        s = Sistema()
        s.sin_sensor_nivel = True
        s.correr(5)
        self.assertEqual(s.pantalla.estado["nivel"], 255)


class TestModoRopa(unittest.TestCase):
    def test_modo_ropa_fija_objetivo_y_ventilador_alto(self):
        c = Control()
        e = dict(ENTRADA, rh_x10=450, objetivo=60, ventilador_alto=False, modo=1)
        o = correr(c, 0, 181_000, **e)           # con 45 %: en Auto (objetivo 60) no arrancaría
        self.assertTrue(o.k1, "en modo Ropa el objetivo es 35 %, así que 45 % pide secar")
        o = correr(c, 181_000, 183_000, **e)
        self.assertTrue(o.k3, "ventilador en alta")
        self.assertEqual(c.efectivos(60, False, 1), (35, True))
        self.assertEqual(c.efectivos(60, False, 0), (60, False))

    def test_modo_ropa_para_al_llegar_a_su_objetivo(self):
        c = Control()
        e = dict(ENTRADA, rh_x10=700, objetivo=60, modo=1)
        correr(c, 0, 181_000, **e)
        seco = dict(e, rh_x10=320)
        o = correr(c, 181_000, 250_000, **seco)
        self.assertFalse(o.k1)
        self.assertEqual(o.estado, P.IDLE)

    def test_modo_ropa_mantiene_las_protecciones(self):
        c = Control()
        e = dict(ENTRADA, rh_x10=700, modo=1)
        correr(c, 0, 181_000, **e)
        o = correr(c, 181_000, 184_000, **dict(e, boya_llena=True))
        self.assertFalse(o.k1 or o.k2)
        self.assertEqual(o.estado, P.TANK_FULL)

    def test_modo_ropa_en_el_sistema_seca_mas_que_auto(self):
        a = Sistema(rh=70.0)
        a.correr(2)
        a.pantalla.pedir(1, 60, 0, 0)
        a.correr(4 * 3600)
        r = Sistema(rh=70.0)
        r.correr(2)
        r.pantalla.pedir(1, 60, 0, 1)
        r.correr(4 * 3600)
        self.assertLess(r.hab.rh, a.hab.rh)
        self.assertLess(r.hab.rh, 40.0)
        self.assertEqual(r.pantalla.estado["modo"], 1)
        self.assertEqual(r.pantalla.estado["target"], 35)
        self.assertEqual(r.pantalla.estado["fan"], 1)


def correr(ctl, t0, t1, paso=100, **kw):
    out = None
    for t in range(t0, t1, paso):
        out = ctl.paso(t, **kw)
    return out


ENTRADA = dict(rh_x10=700, temp_x10=240, boya_llena=False, power=True, objetivo=50,
               ventilador_alto=False)


class TestControl(unittest.TestCase):
    def test_espera_de_seguridad_tras_encender(self):
        c = Control()
        o = correr(c, 0, 100_000, **ENTRADA)
        self.assertFalse(o.k1)
        self.assertEqual(o.estado, P.WAIT_RESTART)
        o = correr(c, 100_000, 181_000, **ENTRADA)
        self.assertTrue(o.k1)
        self.assertEqual(o.estado, P.COOLING)

    def test_histeresis_y_marcha_minima(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        e = dict(ENTRADA, rh_x10=400)
        o = c.paso(181_100, **e)
        self.assertTrue(o.k1, "marcha mínima de 60 s")
        o = correr(c, 181_200, 245_000, **e)
        self.assertFalse(o.k1)
        self.assertEqual(o.estado, P.IDLE)

    def test_no_rearranca_antes_de_180s(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        correr(c, 181_000, 245_000, **dict(ENTRADA, rh_x10=400))
        paro = c.ultimo_paro
        o = correr(c, 245_000, paro + 170_000, **ENTRADA)
        self.assertFalse(o.k1)
        o = correr(c, paro + 170_000, paro + 181_000, **ENTRADA)
        self.assertTrue(o.k1)

    def test_boya_para_todo(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        e = dict(ENTRADA, boya_llena=True)
        o = correr(c, 181_000, 184_000, **e)
        self.assertFalse(o.k1)
        self.assertFalse(o.k2)
        self.assertEqual(o.estado, P.TANK_FULL)
        self.assertTrue(o.fallos & P.F_TANK)

    def test_boya_rebote_corto_se_ignora(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        o = correr(c, 181_000, 182_000, **dict(ENTRADA, boya_llena=True))
        self.assertTrue(o.k1)

    def test_sin_sensor_fallo(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        o = correr(c, 181_000, 215_000, **dict(ENTRADA, rh_x10=None, temp_x10=None))
        self.assertFalse(o.k1)
        self.assertEqual(o.estado, P.FAULT)

    def test_temperatura_fuera_de_rango(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        o = c.paso(181_100, **dict(ENTRADA, temp_x10=450))
        self.assertFalse(o.k1)
        self.assertTrue(o.fallos & P.F_HOT)
        o = c.paso(181_200, **dict(ENTRADA, temp_x10=30))
        self.assertTrue(o.fallos & P.F_COLD)

    def test_desescarche_por_tiempo(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        t = 181_000
        visto = False
        while t < 181_000 + 50 * 60_000:
            o = c.paso(t, **ENTRADA)
            if o.estado == P.DEFROST:
                visto = True
                self.assertFalse(o.k1)
                break
            t += 1000
        self.assertTrue(visto)
        self.assertGreaterEqual(t - 181_000, 44 * 60_000)
        o = correr(c, t, t + 9 * 60_000, 1000, **ENTRADA)
        self.assertEqual(o.estado, P.DEFROST)
        self.assertTrue(o.k2)

    def test_k3_nunca_conmuta_con_k2_cerrado(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        k3_prev, k2_prev = c.out.k3, c.out.k2
        for t in range(181_000, 200_000, 50):
            alto = (t // 4000) % 2 == 0
            o = c.paso(t, **dict(ENTRADA, ventilador_alto=alto))
            if o.k3 != k3_prev:
                self.assertFalse(o.k2 or k2_prev, f"K3 conmutó con K2 cerrado en t={t}")
            k3_prev, k2_prev = o.k3, o.k2

    def test_apagar_apaga_todo(self):
        c = Control()
        correr(c, 0, 181_000, **ENTRADA)
        o = correr(c, 181_000, 182_000, **dict(ENTRADA, power=False))
        self.assertFalse(o.k1 or o.k2)
        self.assertEqual(o.estado, P.OFF)


class TestSistema(unittest.TestCase):
    def arrancar(self, **kw):
        s = Sistema(**kw)
        s.correr(2)
        s.pantalla.pedir(1, 50, 1)
        return s

    def test_pantalla_mueve_la_placa_y_baja_la_humedad(self):
        s = self.arrancar()
        s.correr(3 * 3600)
        self.assertTrue(s.placa.power)
        self.assertEqual(s.placa.objetivo, 50)
        self.assertLess(s.hab.rh, 55.0)
        self.assertFalse(s.pantalla.placa_caida(s.now))
        self.assertIsNotNone(s.pantalla.estado)

    def test_deposito_lleno_corta_el_compresor(self):
        s = self.arrancar(deposito_l=0.02)
        s.correr(2 * 3600)
        self.assertEqual(s.pantalla.estado["state"], P.TANK_FULL)
        self.assertFalse(s.placa.out.k1)

    def test_con_ruido_en_el_cable_sigue_funcionando(self):
        s = self.arrancar(prob_error=0.002)
        for _ in range(20):               # la pantalla reintenta el SET como haría el firmware
            s.correr(5)
            s.pantalla.pedir(1, 50, 1)
        s.correr(2 * 3600)
        self.assertEqual(s.placa.objetivo, 50)
        self.assertFalse(s.max_k1_con_boya)

    def test_pantalla_apagada_la_placa_sigue(self):
        s = self.arrancar()
        s.correr(600)
        s.pantalla.tx = type("Mudo", (), {"enviar": lambda self, d: None})()
        s.correr(900)
        self.assertTrue(s.placa.pantalla_caida)
        self.assertTrue(s.placa.power)


class TestProgramacion(unittest.TestCase):
    L_V = 0b0011111

    def prog(self, **kw):
        base = dict(on=1, dias=self.L_V, ini=8 * 60, fin=22 * 60, objetivo=50, modo=0, fan=1)
        base.update(kw)
        return base

    def test_periodo_normal(self):
        from programacion import prog_en
        p = [self.prog()]
        self.assertEqual(prog_en(p, 0 * 1440 + 8 * 60), 0)        # lunes 08:00
        self.assertEqual(prog_en(p, 0 * 1440 + 22 * 60), -1)      # lunes 22:00 ya fuera
        self.assertEqual(prog_en(p, 5 * 1440 + 12 * 60), -1)      # sábado
        self.assertEqual(prog_en([self.prog(on=0)], 9 * 60), -1)

    def test_cruza_medianoche(self):
        from programacion import prog_en
        p = [self.prog(dias=0b0000001, ini=22 * 60, fin=6 * 60)]  # solo lunes noche
        self.assertEqual(prog_en(p, 23 * 60), 0)                  # lunes 23:00
        self.assertEqual(prog_en(p, 1440 + 5 * 60), 0)            # martes 05:00 (continúa)
        self.assertEqual(prog_en(p, 1440 + 6 * 60), -1)
        self.assertEqual(prog_en(p, 5 * 60), -1)                  # lunes 05:00: la noche anterior era domingo
        self.assertEqual(prog_en(p, 10080 - 1), -1)               # domingo 23:59
        p = [self.prog(dias=0b1000000, ini=22 * 60, fin=6 * 60)]  # domingo noche -> lunes 05:00
        self.assertEqual(prog_en(p, 5 * 60), 0)

    def test_solo_actua_al_cambiar_de_periodo(self):
        from programacion import Planificador
        pl, p = Planificador(), [self.prog()]
        a = pl.paso(p, True, 9 * 60)
        self.assertEqual(a, dict(power=1, modo=0, objetivo=50, fan=1))
        self.assertIsNone(pl.paso(p, True, 9 * 60 + 1))           # un cambio manual se respeta
        self.assertIsNone(pl.paso(p, True, 21 * 60))
        self.assertEqual(pl.paso(p, True, 22 * 60), dict(power=0))
        self.assertIsNone(pl.paso(p, True, 23 * 60))

    def test_sin_hora_no_actua_y_tras_corte_retoma(self):
        from programacion import Planificador
        pl, p = Planificador(), [self.prog()]
        self.assertIsNone(pl.paso(p, False, 9 * 60))
        self.assertEqual(pl.paso(p, True, 9 * 60)["power"], 1)    # llega la hora: aplica lo que toca

    def test_sin_programas_activos_no_hace_nada(self):
        from programacion import Planificador
        pl = Planificador()
        self.assertIsNone(pl.paso([self.prog(on=0)], True, 9 * 60))

    def test_mensajes_ida_y_vuelta(self):
        import struct
        a = P.Analizador()
        tr = []
        for b in P.msg_time(3 * 1440 + 905, 3) + P.msg_prog_set(2, 1, 0b0011111, 480, 1320, 55, 1, 0) + P.msg_prog_get():
            tr += a.push(b)
        self.assertEqual([t for t, _ in tr], [0x04, 0x05, 0x06])
        self.assertEqual(tr[0][1], struct.pack(">HB", 3 * 1440 + 905, 3))
        self.assertEqual(len(tr[1][1]), 10)

    def test_vectores_programacion_para_c(self):
        for nombre, trama in VEC_PROG.items():
            print(nombre, trama.hex())


if __name__ == "__main__":
    unittest.main()
