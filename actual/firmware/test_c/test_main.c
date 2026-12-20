/* Prueba en PC del código C común. Compilar y ejecutar con ./ejecutar_tests.ps1
 * Los vectores son los mismos de referencia_python/test_bigdry.py. */
#include <stdio.h>
#include <string.h>
#include "../comun/bigdry_proto.h"
#include "../comun/bigdry_control.h"
#include "../comun/bigdry_sht40.h"
#include "../comun/bigdry_zumbador.h"
#include "../comun/bigdry_nivel.h"
#include "../comun/bigdry_prog.h"

static int fallos_total = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FALLO linea %d: %s\n", __LINE__, #cond); fallos_total++; } } while (0)

static void hex_a_bytes(const char *h, uint8_t *out, size_t *n)
{
    size_t k = 0;
    for (; h[0] && h[1]; h += 2) {
        unsigned v;
        sscanf(h, "%2x", &v);
        out[k++] = (uint8_t)v;
    }
    *n = k;
}

static void vector(const char *nombre, const uint8_t *tr, size_t n, const char *esperado)
{
    uint8_t e[64]; size_t ne;
    hex_a_bytes(esperado, e, &ne);
    if (n != ne || memcmp(tr, e, n) != 0) { printf("FALLO vector %s\n", nombre); fallos_total++; }
}

static void test_protocolo(void)
{
    uint8_t b[BD_TRAMA_MAX];
    CHECK(bd_crc16((const uint8_t *)"123456789", 9) == 0x29B1);

    size_t n = bd_msg_ping(7, b);          vector("ping", b, n, "7e010107b87a");
    n = bd_msg_set(1, 50, 1, 0, b);        vector("set", b, n, "7e040201320100a272");
    n = bd_msg_set(1, 50, 1, 1, b);        vector("set_ropa", b, n, "7e040201320101b253");
    n = bd_msg_pair_start(b);              vector("pair_start", b, n, "7e00032d6c");
    bd_state_t s = { 3, 1, 50, 1, 0, 0, 255, 655, -35, 0 };
    n = bd_msg_state(&s, b);               vector("state", b, n, "7e0d81030132010000ff028fffdd000089c8");
    bd_state_t sr = { 3, 1, 35, 1, 0, 1, 40, 655, -35, 0 };
    n = bd_msg_state(&sr, b);              vector("state_ropa", b, n, "7e0d8103012301000128028fffdd00001b45");
    n = bd_msg_pair_state(2, b);           vector("pair_state", b, n, "7e0183029525");

    /* ida y vuelta de STATE */
    n = bd_msg_state(&s, b);
    bd_analizador_t an; bd_analizador_init(&an);
    bd_trama_t t; int got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    CHECK(got == 1);
    bd_state_t r;
    CHECK(bd_leer_state(&t, &r));
    CHECK(r.rh_x10 == 655 && r.temp_x10 == -35 && r.state == 3 && r.modo == 0);

    /* trama corrupta */
    n = bd_msg_set(1, 50, 0, 0, b);
    b[4] ^= 0x04;
    bd_analizador_init(&an); got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    CHECK(got == 0);

    /* basura, SOF falso y dos tramas buenas seguidas */
    uint8_t buen[BD_TRAMA_MAX], flujo[96];
    size_t nb = bd_msg_set(1, 45, 1, 0, buen), m = 0;
    flujo[m++] = 0x00; flujo[m++] = 0x7E; flujo[m++] = 0x05; flujo[m++] = 0x99;
    memcpy(flujo + m, buen, nb); m += nb;
    flujo[m++] = 0x7E;
    memcpy(flujo + m, buen, nb); m += nb;
    bd_analizador_init(&an); got = 0;
    for (size_t i = 0; i < m; i++) got += bd_analizador_push(&an, flujo[i], &t);
    CHECK(got == 2);

    /* 0x7E dentro de los datos */
    uint8_t d[3] = { 0x7E, 0x7E, 0x00 };
    n = bd_codificar(0x10, d, 3, b);
    bd_analizador_init(&an); got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    CHECK(got == 1 && t.tipo == 0x10 && t.len == 3 && t.datos[0] == 0x7E);
}

static bd_entradas_t entrada(int32_t rh, int32_t temp)
{
    bd_entradas_t e = { true, rh, temp, false, true, 50, false, 0 };
    return e;
}

static const bd_salidas_t *correr(bd_control_t *c, int32_t t0, int32_t t1, int32_t paso, const bd_entradas_t *e)
{
    const bd_salidas_t *o = NULL;
    for (int32_t t = t0; t < t1; t += paso) o = bd_control_paso(c, t, e);
    return o;
}

static void test_control(void)
{
    bd_control_t c; bd_control_init(&c, NULL);
    bd_entradas_t e = entrada(700, 240);

    const bd_salidas_t *o = correr(&c, 0, 100000, 100, &e);
    CHECK(!o->k1 && o->estado == BD_WAIT_RESTART);
    o = correr(&c, 100000, 181000, 100, &e);
    CHECK(o->k1 && o->estado == BD_COOLING);

    /* marcha mínima y paro por humedad */
    bd_entradas_t seco = entrada(400, 240);
    o = bd_control_paso(&c, 181100, &seco);
    CHECK(o->k1);
    o = correr(&c, 181200, 245000, 100, &seco);
    CHECK(!o->k1 && o->estado == BD_IDLE);

    /* boya llena */
    bd_control_init(&c, NULL);
    correr(&c, 0, 181000, 100, &e);
    bd_entradas_t lleno = e; lleno.boya_llena = true;
    o = correr(&c, 181000, 184000, 100, &lleno);
    CHECK(!o->k1 && !o->k2 && o->estado == BD_TANK_FULL && (o->fallos & BD_F_TANK));

    /* sin sensor */
    bd_control_init(&c, NULL);
    correr(&c, 0, 181000, 100, &e);
    bd_entradas_t sin = e; sin.lectura_ok = false;
    o = correr(&c, 181000, 215000, 100, &sin);
    CHECK(!o->k1 && o->estado == BD_FAULT);

    /* K3 nunca conmuta con K2 cerrado */
    bd_control_init(&c, NULL);
    correr(&c, 0, 181000, 100, &e);
    bool k3p = c.out.k3, k2p = c.out.k2;
    for (int32_t t = 181000; t < 200000; t += 50) {
        bd_entradas_t x = e; x.ventilador_alto = ((t / 4000) % 2) == 0;
        o = bd_control_paso(&c, t, &x);
        if (o->k3 != k3p) CHECK(!(o->k2 || k2p));
        k3p = o->k3; k2p = o->k2;
    }
}

static void test_sht40(void)
{
    /* CRC de ejemplo de la hoja de datos de Sensirion: 0xBEEF -> 0x92 */
    const uint8_t ej[2] = { 0xBE, 0xEF };
    CHECK(sht40_crc8(ej, 2) == 0x92);

    /* T raw 0x6666 -> 25,0 °C ; RH raw 0x8000 -> 56,5 % */
    uint8_t b[6] = { 0x66, 0x66, 0, 0x80, 0x00, 0 };
    b[2] = sht40_crc8(&b[0], 2);
    b[5] = sht40_crc8(&b[3], 2);
    int32_t rh = 0, t = 0;
    CHECK(sht40_convertir(b, &rh, &t));
    CHECK(t == 250 && rh == 565);

    /* extremos: raw 0 y 0xFFFF; la humedad se recorta a 0..100 % */
    uint8_t c[6] = { 0x00, 0x00, 0, 0x00, 0x00, 0 };
    c[2] = sht40_crc8(&c[0], 2); c[5] = sht40_crc8(&c[3], 2);
    CHECK(sht40_convertir(c, &rh, &t) && t == -450 && rh == 0);
    uint8_t m[6] = { 0xFF, 0xFF, 0, 0xFF, 0xFF, 0 };
    m[2] = sht40_crc8(&m[0], 2); m[5] = sht40_crc8(&m[3], 2);
    CHECK(sht40_convertir(m, &rh, &t) && t == 1300 && rh == 1000);

    /* un CRC malo se rechaza */
    b[5] ^= 1;
    CHECK(!sht40_convertir(b, &rh, &t));
}

static void test_modo_ropa(void)
{
    bd_control_t c; bd_control_init(&c, NULL);
    bd_entradas_t e = entrada(450, 240);
    e.objetivo = 60; e.modo = 1;
    const bd_salidas_t *o = correr(&c, 0, 181000, 100, &e);
    CHECK(o->k1);                          /* 45 % > 35 % + 2 %: pide secar aunque el objetivo Auto sea 60 */
    o = correr(&c, 181000, 183000, 100, &e);
    CHECK(o->k3);                          /* ventilador en alta */
    uint8_t obj; bool alto;
    bd_control_efectivos(&c.cfg, 60, false, 1, &obj, &alto);
    CHECK(obj == 35 && alto);
    bd_control_efectivos(&c.cfg, 60, false, 0, &obj, &alto);
    CHECK(obj == 60 && !alto);
    bd_entradas_t seco = e; seco.rh_x10 = 320;
    o = correr(&c, 183000, 250000, 100, &seco);
    CHECK(!o->k1 && o->estado == BD_IDLE);
}

static void test_nivel(void)
{
    a02_analizador_t a; a02_init(&a);
    const uint8_t tr[4] = { 0xFF, 0x04, 0xD2, 0xD5 };          /* 1234 mm: suma (0xFF+0x04+0xD2)&0xFF = 0xD5 */
    uint16_t d = 0; int ok = 0;
    for (int i = 0; i < 4; i++) ok += a02_push(&a, tr[i], &d);
    CHECK(ok == 1 && d == 1234);

    /* suma mala, luego una buena: debe resincronizar */
    a02_init(&a);
    const uint8_t flujo[10] = { 0x12, 0xFF, 0x01, 0xF4, 0x00, 0xFF, 0x02, 0xBC, 0xBD, 0x00 };
    ok = 0; d = 0;
    for (int i = 0; i < 10; i++) { uint16_t x; if (a02_push(&a, flujo[i], &x)) { ok++; d = x; } }
    CHECK(ok == 1 && d == 700);

    CHECK(bd_nivel_porcentaje(300, 300, 60) == 0);
    CHECK(bd_nivel_porcentaje(60, 300, 60) == 100);
    CHECK(bd_nivel_porcentaje(180, 300, 60) == 50);
    CHECK(bd_nivel_porcentaje(40, 300, 60) == 100);
    CHECK(bd_nivel_porcentaje(400, 300, 60) == 0);
    CHECK(bd_nivel_porcentaje(10, 300, 60) == BD_NIVEL_SIN_DATO);
    CHECK(bd_nivel_porcentaje(5000, 300, 60) == BD_NIVEL_SIN_DATO);
    CHECK(bd_nivel_porcentaje(100, 60, 300) == BD_NIVEL_SIN_DATO);
}

static void test_zumbador(void)
{
    bd_zumbador_t z; bd_zumbador_init(&z);
    CHECK(!bd_zumbador_paso(&z, 0));

    /* corto: suena 100 ms y calla */
    bd_zumbador_pedir(&z, 1, 1000);
    CHECK(bd_zumbador_paso(&z, 1000));
    CHECK(bd_zumbador_paso(&z, 1099));
    CHECK(!bd_zumbador_paso(&z, 1100));
    CHECK(!z.activo);

    /* alarma: tres pitidos de 200 ms con 150 ms de pausa y termina */
    bd_zumbador_pedir(&z, 3, 5000);
    CHECK(bd_zumbador_paso(&z, 5100));
    CHECK(!bd_zumbador_paso(&z, 5250));
    CHECK(bd_zumbador_paso(&z, 5400));
    CHECK(!bd_zumbador_paso(&z, 5600));
    CHECK(bd_zumbador_paso(&z, 5800));
    CHECK(!bd_zumbador_paso(&z, 6000));
    CHECK(!z.activo);

    /* un aviso menor no pisa a la alarma en curso */
    bd_zumbador_pedir(&z, 3, 9000);
    bd_zumbador_pedir(&z, 1, 9010);
    CHECK(z.id == 3);

    /* siempre termina, aunque el tiempo salte mucho */
    CHECK(!bd_zumbador_paso(&z, 9000 + 3600000));
    CHECK(!z.activo);
}

static void test_programacion(void)
{
    uint8_t b[BD_TRAMA_MAX];
    bd_prog_t ps = { 1, 0x1F, 480, 1320, 55, 1, 0 };
    size_t n = bd_msg_time(3 * 1440 + 905, 3, b);  vector("time", b, n, "7e03041469032b5d");
    n = bd_msg_prog_set(2, &ps, b);                vector("prog_set", b, n, "7e0a0502011f01e0052837010010ed");
    n = bd_msg_prog_get(b);                        vector("prog_get", b, n, "7e00067dc9");
    bd_prog_t pl = { 1, 0x60, 600, 1200, 45, 0, 1 };
    n = bd_msg_prog(0, &pl, b);                    vector("prog", b, n, "7e0a84000160025804b02d00019699");

    bd_analizador_t an; bd_analizador_init(&an);
    bd_trama_t t; int got = 0;
    n = bd_msg_time(3 * 1440 + 905, 3, b);
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    uint16_t w; uint8_t f;
    CHECK(got == 1 && bd_leer_time(&t, &w, &f) && w == 3 * 1440 + 905 && f == 3);
    n = bd_msg_prog_set(2, &ps, b); got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    uint8_t idx; bd_prog_t q;
    CHECK(got == 1 && bd_leer_prog(&t, &idx, &q) && idx == 2 && q.dias == 0x1F && q.ini == 480 && q.fin == 1320 && q.objetivo == 55 && q.modo == 1);
    bd_prog_t mal = ps; mal.objetivo = 99;
    n = bd_msg_prog_set(0, &mal, b); got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    CHECK(got == 1 && !bd_leer_prog(&t, &idx, &q));

    n = bd_msg_wifi_cfg(b);                        vector("wifi_cfg", b, n, "7e00076de8");
    bd_wifi_t wf = { BD_WIFI_AP, { 192, 168, 4, 1 }, 4821, { 'K','7','m','Q','2','x','R','t' } };
    n = bd_msg_wifi_state(&wf, b);                 vector("wifi_state", b, n, "7e0f8503c0a8040112d54b376d51327852746d13");
    got = 0;
    for (size_t i = 0; i < n; i++) got += bd_analizador_push(&an, b[i], &t);
    bd_wifi_t wr;
    CHECK(got == 1 && bd_leer_wifi(&t, &wr) && wr.estado == BD_WIFI_AP && wr.ip[3] == 1 && wr.ap_n == 4821 && wr.ap_clave[7] == 't');

    /* periodos */
    bd_prog_t p1[1] = { { 1, 0x1F, 480, 1320, 50, 0, 1 } };
    CHECK(bd_prog_en(p1, 1, 480) == 0 && bd_prog_en(p1, 1, 1320) == -1 && bd_prog_en(p1, 1, 5 * 1440 + 720) == -1);
    bd_prog_t p2[1] = { { 1, 0x01, 1320, 360, 50, 0, 1 } };   /* lunes noche -> martes 06:00 */
    CHECK(bd_prog_en(p2, 1, 1380) == 0 && bd_prog_en(p2, 1, 1440 + 300) == 0 && bd_prog_en(p2, 1, 1440 + 360) == -1 && bd_prog_en(p2, 1, 300) == -1);

    /* solo actúa al cambiar de periodo */
    bd_prog_sched_t sc; bd_prog_sched_init(&sc);
    bd_prog_accion_t a;
    CHECK(!bd_prog_sched_paso(&sc, p1, 1, false, 540, &a));
    CHECK(bd_prog_sched_paso(&sc, p1, 1, true, 540, &a) && a.power == 1 && a.objetivo == 50 && a.fan == 1);
    CHECK(!bd_prog_sched_paso(&sc, p1, 1, true, 541, &a));
    CHECK(bd_prog_sched_paso(&sc, p1, 1, true, 1320, &a) && a.power == 0);
    CHECK(!bd_prog_sched_paso(&sc, p1, 1, true, 1400, &a));
}

/* El reloj de ms en int32 da la vuelta a los 24,8 días. El control debe comportarse igual
 * justo antes, durante y después de la vuelta. Los tiempos se suman en uint32 (con vuelta). */
#define T(base, ms) ((int32_t)((uint32_t)(base) + (uint32_t)(ms)))
static const bd_salidas_t *correr_w(bd_control_t *c, int32_t base, int32_t t0, int32_t t1, int32_t paso,
                                    const bd_entradas_t *e)
{
    const bd_salidas_t *o = NULL;
    for (int32_t t = t0; t < t1; t += paso) o = bd_control_paso(c, T(base, t), e);
    return o;
}

static void test_vuelta_reloj(void)
{
    const int32_t base = (int32_t)(0x7FFFFFFFu - 120000u);   /* la vuelta llega a los 120 s */
    bd_control_t c; bd_control_init(&c, NULL);
    bd_entradas_t e = entrada(700, 240);

    /* espera de 3 min aunque la vuelta caiga en medio */
    const bd_salidas_t *o = correr_w(&c, base, 0, 179000, 100, &e);
    CHECK(!o->k1 && o->estado == BD_WAIT_RESTART);
    o = correr_w(&c, base, 179000, 181000, 100, &e);
    CHECK(o->k1 && o->estado == BD_COOLING);

    /* paro por humedad tras la marcha mínima; el ventilador sigue 30 s y luego para */
    bd_entradas_t seco = entrada(400, 240);
    o = correr_w(&c, base, 181000, 245000, 100, &seco);
    CHECK(!o->k1 && o->estado == BD_IDLE);
    o = correr_w(&c, base, 245000, 300000, 100, &seco);
    CHECK(!o->k2);

    /* sin lecturas: fallo de sensor a los 30 s, también tras la vuelta */
    bd_entradas_t sin = seco; sin.lectura_ok = false;
    o = correr_w(&c, base, 300000, 335000, 100, &sin);
    CHECK(o->estado == BD_FAULT && (o->fallos & BD_F_SENSOR));

    /* parado mucho tiempo (más de 24,8 días): ni espera falsa ni fallo que se borre solo */
    bd_control_init(&c, NULL);
    correr_w(&c, 0, 0, 200000, 1000, &seco);                 /* arranca y queda en reposo */
    int32_t t = 200000;
    for (int i = 0; i < 40; i++) { t = T(t, 86400000); bd_control_paso(&c, t, &seco); }   /* 40 días, paso de 1 día */
    o = correr_w(&c, t, 0, 1000, 100, &e);
    CHECK(o->k1 && o->estado == BD_COOLING);                 /* ya esperó de sobra: arranca enseguida */
    bd_control_init(&c, NULL);
    correr_w(&c, 0, 0, 200000, 1000, &e);
    t = 200000;
    for (int i = 0; i < 40; i++) { t = T(t, 86400000); o = bd_control_paso(&c, t, &sin); }
    CHECK(!o->k1 && o->estado == BD_FAULT);                  /* 40 días sin sensor: sigue en fallo */
}

int main(void)
{
    test_vuelta_reloj();
    test_modo_ropa();
    test_nivel();
    test_zumbador();
    test_sht40();
    test_protocolo();
    test_programacion();
    test_control();
    if (fallos_total) { printf("%d fallos\n", fallos_total); return 1; }
    printf("OK: todas las pruebas en C pasan\n");
    return 0;
}
