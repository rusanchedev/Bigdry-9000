/* Placa BigDry (ESP32-C6). Compila; sin probar en hardware.
 * Pines según actual/kicad_v7/PERIFERICOS_BigDry.md y CONTEXTO_PARA_CLAUDE.md.
 * Tiempos en ms con int32 (da la vuelta a los 24,8 días): se compila con -fwrapv y todas las
 * cuentas de tiempo son diferencias, así que la vuelta no afecta. */
#include <stdbool.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bigdry_proto.h"
#include "bigdry_control.h"
#include "bigdry_prog.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_ota_ops.h"
#include "sht40_drv.h"
#include "ds18_drv.h"
#include "nivel_drv.h"
#include "zumbador_drv.h"
#include "bigdry_zumbador.h"
#include "freertos/semphr.h"
#include "app_api.h"
#include "red.h"
#include "zigbee_ha.h"

#define PIN_DISP_TX   2
#define PIN_DISP_RX   3
#define PIN_BOYA     10
/* Esquema v7: J5 pin 1 -> R21 1k -> GPIO10, R22 10k a 3V3, C11 a masa, J5 pin 2 a masa.
 * Contacto cerrado = GPIO10 en bajo. Contacto abierto o J5 desconectado = GPIO10 en alto.
 * "Lleno" = ALTO. Boya medida (20 dic 2026): cerrada con el depósito puesto y sin llenar;
 * abierta con el depósito lleno y también sin depósito. Un cable suelto también da ALTO,
 * así que el compresor para. En la v8, Q6 corta además K1 por hardware con el mismo contacto. */
#define BOYA_LLENO_NIVEL 1
#define PIN_K1       18      /* compresor */
#define PIN_K2       19      /* ventilador on */
#define PIN_K3       20      /* ventilador alta */
#define UART_DISP    UART_NUM_1

static uint8_t g_power, g_objetivo = 50, g_fan, g_modo, g_pair;

/* ---- interfaz con la web y MQTT (app_api.h): instantánea del estado y órdenes pendientes ---- */
static SemaphoreHandle_t g_mtx;
static app_estado_t g_snap;
static struct { int power, objetivo, fan, modo; bool hay; } g_ped = { -1, -1, -1, -1, false };
void app_leer_estado(app_estado_t *out)
{
    xSemaphoreTake(g_mtx, portMAX_DELAY); *out = g_snap; xSemaphoreGive(g_mtx);
}
void app_orden(int power, int objetivo, int fan, int modo)
{
    xSemaphoreTake(g_mtx, portMAX_DELAY);
    if (power >= 0) g_ped.power = power ? 1 : 0;
    if (objetivo >= 0) g_ped.objetivo = objetivo < 30 ? 30 : (objetivo > 80 ? 80 : objetivo);
    if (fan >= 0) g_ped.fan = fan ? 1 : 0;
    if (modo >= 0) g_ped.modo = modo ? 1 : 0;
    g_ped.hay = true;
    xSemaphoreGive(g_mtx);
}

/* Ajustes guardados en la memoria de la placa: tras un corte de luz retoma donde estaba
 * (encendido o apagado, objetivo, ventilador y modo). El compresor aun así espera sus
 * 3 minutos de seguridad tras el arranque (lo impone el control, no esto). */
static bool g_sucio;
static int32_t g_sucio_desde;
static void ajustes_cargar(void)
{
    nvs_handle_t h;
    if (nvs_open("bigdry", NVS_READONLY, &h) != ESP_OK) return;   /* primer arranque: valores por defecto */
    uint8_t v[4]; size_t n = sizeof v;
    if (nvs_get_blob(h, "ajustes", v, &n) == ESP_OK && n == 4 && v[0] <= 1 && v[1] >= 30 && v[1] <= 80 && v[2] <= 1 && v[3] <= 1) {
        g_power = v[0]; g_objetivo = v[1]; g_fan = v[2]; g_modo = v[3];
    }
    nvs_close(h);
}
/* ---- hora y programación semanal ----
 * La hora no se guarda: la pantalla (reloj propio / Zigbee) la manda por TIME y aquí corre sola
 * con el reloj interno. Sin hora conocida la programación no actúa. Los programas sí se guardan. */
static bd_prog_t g_prog[BD_PROG_N];
static bd_prog_sched_t g_sched;
static bool g_hora_ok, g_prog_sucio;
static uint16_t g_hora_base;      /* minuto de la semana en el momento g_hora_t0 */
static int32_t g_hora_t0;         /* ms */
static int32_t g_prog_sucio_desde;

static void progs_defecto(void)
{
    for (int i = 0; i < BD_PROG_N; i++) {
        bd_prog_t d = { 0, 0, 480, 1320, 50, 0, 1 };      /* hueco sin usar: dias = 0 */
        g_prog[i] = d;
    }
}
static void progs_cargar(void)
{
    progs_defecto();
    nvs_handle_t h;
    if (nvs_open("bigdry", NVS_READONLY, &h) != ESP_OK) return;
    uint8_t v[BD_PROG_N * 10]; size_t n = sizeof v;
    if (nvs_get_blob(h, "progs", v, &n) == ESP_OK && n == sizeof v) {
        for (int i = 0; i < BD_PROG_N; i++) {
            const uint8_t *q = &v[i * 10];
            uint8_t d[10] = { (uint8_t)i, q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8] };
            bd_trama_t t = { BD_T_PROG, 10, {0} };
            for (int k = 0; k < 10; k++) t.datos[k] = d[k];
            uint8_t idx; bd_prog_t p;
            if (bd_leer_prog(&t, &idx, &p) && idx == i) g_prog[i] = p;
        }
    }
    nvs_close(h);
}
static void progs_guardar(void)
{
    nvs_handle_t h;
    if (nvs_open("bigdry", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t v[BD_PROG_N * 10];
    for (int i = 0; i < BD_PROG_N; i++) {
        const bd_prog_t *p = &g_prog[i]; uint8_t *q = &v[i * 10];
        q[0] = p->on; q[1] = p->dias; q[2] = (uint8_t)(p->ini >> 8); q[3] = (uint8_t)p->ini;
        q[4] = (uint8_t)(p->fin >> 8); q[5] = (uint8_t)p->fin; q[6] = p->objetivo; q[7] = p->modo; q[8] = p->fan; q[9] = 0;
    }
    nvs_set_blob(h, "progs", v, sizeof v);
    nvs_commit(h);
    nvs_close(h);
}
static int hora_semana(int32_t now)
{
    /* rebase cada pocos minutos: la diferencia nunca crece tanto como para dar la vuelta */
    uint32_t min = ((uint32_t)now - (uint32_t)g_hora_t0) / 60000u;
    if (min >= 10) {
        g_hora_base = (uint16_t)((g_hora_base + min) % 10080u);
        g_hora_t0 = (int32_t)((uint32_t)g_hora_t0 + min * 60000u);
        min = 0;
    }
    return (int)((g_hora_base + min) % 10080u);
}

static void ajustes_guardar(void)
{
    nvs_handle_t h;
    if (nvs_open("bigdry", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t v[4] = { g_power, g_objetivo, g_fan, g_modo };
    nvs_set_blob(h, "ajustes", v, sizeof v);
    nvs_commit(h);
    nvs_close(h);
}

/* Una lectura nueva por segundo. Devuelve true solo en el paso en que hay un dato nuevo y
 * válido; el control mantiene la última lectura hasta su tiempo límite. */
static bool leer_sht40(int32_t now, int32_t *rh_x10, int32_t *temp_x10)
{
    static int32_t ultimo = -100000;
    if (now - ultimo < 1000) return false;
    ultimo = now;
    return sht40_drv_leer(rh_x10, temp_x10);
}

static void enviar(const uint8_t *b, size_t n) { uart_write_bytes(UART_DISP, (const char *)b, n); }

static void salidas_a_pines(const bd_salidas_t *o)
{
    gpio_set_level(PIN_K1, o->k1);
    gpio_set_level(PIN_K2, o->k2);
    gpio_set_level(PIN_K3, o->k3);
}

void app_main(void)
{
    /* relés abiertos antes de configurar los pines como salida (R7/R9/R11 ya los tienen a masa) */
    gpio_set_level(PIN_K1, 0); gpio_set_level(PIN_K2, 0); gpio_set_level(PIN_K3, 0);
    gpio_config_t sal = { .pin_bit_mask = (1ULL << PIN_K1) | (1ULL << PIN_K2) | (1ULL << PIN_K3),
                          .mode = GPIO_MODE_OUTPUT };
    gpio_config(&sal);
    gpio_set_level(PIN_K1, 0); gpio_set_level(PIN_K2, 0); gpio_set_level(PIN_K3, 0);
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); nvs_flash_init(); }
    g_mtx = xSemaphoreCreateMutex();
    ajustes_cargar();
    progs_cargar();
    bd_prog_sched_init(&g_sched);
    gpio_set_level(PIN_K1, 0); gpio_set_level(PIN_K2, 0); gpio_set_level(PIN_K3, 0);
    gpio_config_t ent = { .pin_bit_mask = 1ULL << PIN_BOYA, .mode = GPIO_MODE_INPUT };
    gpio_config(&ent);

    uart_config_t cfg = { .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                          .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
                          .source_clk = UART_SCLK_DEFAULT };
    uart_driver_install(UART_DISP, 256, 256, 0, NULL, 0);
    uart_param_config(UART_DISP, &cfg);
    uart_set_pin(UART_DISP, PIN_DISP_TX, PIN_DISP_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    zb_iniciar();       /* Zigbee: dispositivo final; sin red hasta que se pulse «Vincular Zigbee» */
    red_iniciar();      /* WiFi + web (+ MQTT si está configurado); el control no depende de que la red funcione */
    sht40_drv_init();   /* si falla, el control declara fallo de sensor a los 30 s */
    zumbador_drv_init();
    nivel_drv_init();   /* si no hay sensor, la pantalla recibe «sin dato» (255) */
    ds18_drv_init();    /* de momento solo se leen: el control no las usa */
    int32_t ult_log = 0;
    bd_zumbador_t zum; bd_zumbador_init(&zum);
    bool zum_estado = false;

    bd_control_t ctl; bd_control_init(&ctl, NULL);
    bd_analizador_t an; bd_analizador_init(&an);
    int32_t ult_state = -100000;
    bool enviar_ya = false, enviar_wifi = false;
    int32_t ult_wifi = -100000;

    /* Vigilante: si este bucle deja de pasar 5 s (cuelgue), la placa se reinicia. Al reiniciar
     * los pines de los relés quedan sin mandar y las resistencias de 10 k abren los relés. */
    esp_task_wdt_add(NULL);

    for (;;) {
        int32_t now = (int32_t)(esp_timer_get_time() / 1000);

        uint8_t byte;
        while (uart_read_bytes(UART_DISP, &byte, 1, 0) == 1) {
            bd_trama_t t;
            if (!bd_analizador_push(&an, byte, &t)) continue;
            uint8_t p, tg, f, m;
            if (t.tipo == BD_T_SET && bd_leer_set(&t, &p, &tg, &f, &m)) {
                uint8_t obj = tg < 30 ? 30 : (tg > 80 ? 80 : tg);
                if (p != g_power || obj != g_objetivo || f != g_fan || m != g_modo) { g_sucio = true; g_sucio_desde = now; }
                g_power = p; g_fan = f; g_modo = m; g_objetivo = obj;
                enviar_ya = true;
            } else if (t.tipo == BD_T_TIME) {
                uint16_t w; uint8_t fu;
                if (bd_leer_time(&t, &w, &fu)) { g_hora_base = w; g_hora_t0 = now; g_hora_ok = true; }
            } else if (t.tipo == BD_T_PROG_SET) {
                uint8_t idx; bd_prog_t pr;
                if (bd_leer_prog(&t, &idx, &pr)) {
                    g_prog[idx] = pr;
                    g_prog_sucio = true; g_prog_sucio_desde = now;
                    bd_prog_sched_reevaluar(&g_sched);
                    uint8_t b[BD_TRAMA_MAX];
                    enviar(b, bd_msg_prog(idx, &g_prog[idx], b));     /* confirmación */
                }
            } else if (t.tipo == BD_T_PROG_GET) {
                for (int i = 0; i < BD_PROG_N; i++) { uint8_t b[BD_TRAMA_MAX]; enviar(b, bd_msg_prog((uint8_t)i, &g_prog[i], b)); }
            } else if (t.tipo == BD_T_WIFI_CFG) {
                red_abrir_ap();
                enviar_wifi = true;
            } else if (t.tipo == BD_T_PING) {
                enviar_ya = true;
            } else if (t.tipo == BD_T_PAIR_START) {
                zb_vincular();
                g_pair = 1;
                uint8_t b[BD_TRAMA_MAX];
                enviar(b, bd_msg_pair_state(g_pair, b));
            }
        }

        /* órdenes llegadas por la web o MQTT: solo ajustes del usuario, ya limitados a su rango */
        xSemaphoreTake(g_mtx, portMAX_DELAY);
        if (g_ped.hay) {
            if (g_ped.power >= 0) g_power = (uint8_t)g_ped.power;
            if (g_ped.objetivo >= 0) g_objetivo = (uint8_t)g_ped.objetivo;
            if (g_ped.fan >= 0) g_fan = (uint8_t)g_ped.fan;
            if (g_ped.modo >= 0) g_modo = (uint8_t)g_ped.modo;
            g_ped.power = g_ped.objetivo = g_ped.fan = g_ped.modo = -1; g_ped.hay = false;
            g_sucio = true; g_sucio_desde = now; enviar_ya = true;
        }
        xSemaphoreGive(g_mtx);

        /* Guarda 3 s después del último cambio: arrastrar el aro no gasta escrituras de flash */
        if (g_sucio && now - g_sucio_desde >= 3000) { g_sucio = false; ajustes_guardar(); }

        if (g_prog_sucio && now - g_prog_sucio_desde >= 3000) { g_prog_sucio = false; progs_guardar(); }

        /* programación: actúa solo al cambiar de periodo (un cambio manual vale hasta el siguiente) */
        static int32_t ult_prog = -100000;
        if (now - ult_prog >= 1000) {
            ult_prog = now;
            bd_prog_accion_t ac;
            if (bd_prog_sched_paso(&g_sched, g_prog, BD_PROG_N, g_hora_ok, g_hora_ok ? hora_semana(now) : 0, &ac)) {
                g_power = ac.power;
                if (ac.modo != 0xFF) { g_modo = ac.modo; g_objetivo = ac.objetivo; g_fan = ac.fan; }
                g_sucio = true; g_sucio_desde = now;
                enviar_ya = true;
            }
        }

        nivel_drv_actualizar(now);
        bd_entradas_t in = { .power = g_power, .objetivo = g_objetivo, .ventilador_alto = g_fan, .modo = g_modo,
                             .boya_llena = gpio_get_level(PIN_BOYA) == BOYA_LLENO_NIVEL };
        in.lectura_ok = leer_sht40(now, &in.rh_x10, &in.temp_x10);
        const bd_salidas_t *o = bd_control_paso(&ctl, now, &in);
        salidas_a_pines(o);

        if (now - ult_log >= 10000) {
            ult_log = now;
            ds18_lecturas_t d = ds18_drv_lecturas(now);
            ESP_LOGI("placa", "sondas=%d evap=%s%ld cond=%s%ld (décimas de °C)  RH=%ld T=%ld",
                     d.sondas, d.evap_ok ? "" : "SIN_DATO ", (long)d.evap_x10,
                     d.cond_ok ? "" : "SIN_DATO ", (long)d.cond_x10,
                     (long)ctl.ult_rh, (long)ctl.ult_temp);
        }

        bd_zumbador_pedir(&zum, o->pitido, now);
        bool suena = bd_zumbador_paso(&zum, now);
        if (suena != zum_estado) { zum_estado = suena; zumbador_drv_set(suena); }

        if (enviar_ya || now - ult_state >= 1000) {
            enviar_ya = false; ult_state = now;
            uint8_t obj_ef; bool alto_ef;
            bd_control_efectivos(&ctl.cfg, g_objetivo, g_fan, g_modo, &obj_ef, &alto_ef);
            bd_state_t s = { o->estado, g_power, obj_ef, alto_ef, o->fallos, g_modo, nivel_drv_porcentaje(now),
                             (uint16_t)ctl.ult_rh, (int16_t)ctl.ult_temp, o->espera_s };
            uint8_t b[BD_TRAMA_MAX];
            enviar(b, bd_msg_state(&s, b));
            xSemaphoreTake(g_mtx, portMAX_DELAY);
            g_snap = (app_estado_t){ .state = o->estado, .power = g_power, .target = obj_ef, .fan = alto_ef, .modo = g_modo,
                                     .faults = o->fallos, .nivel = nivel_drv_porcentaje(now), .rh_x10 = (int16_t)ctl.ult_rh,
                                     .temp_x10 = (int16_t)ctl.ult_temp, .wait_s = o->espera_s, .hora_ok = g_hora_ok };
            xSemaphoreGive(g_mtx);
        }
        if (enviar_wifi || now - ult_wifi >= 2000) {          /* estado del WiFi para la pantalla */
            enviar_wifi = false; ult_wifi = now;
            bd_wifi_t w; red_estado(&w);
            uint8_t b[BD_TRAMA_MAX];
            enviar(b, bd_msg_wifi_state(&w, b));
            /* estado de Zigbee: se repite cada 2 s para que la pantalla vea el final de la vinculación */
            g_pair = zb_estado();
            enviar(b, bd_msg_pair_state(g_pair, b));
        }
        /* Versión nueva tras un OTA: se da por buena cuando el control lleva 60 s funcionando.
         * Si se cuelga o reinicia antes, el cargador vuelve a la versión anterior. */
        static bool app_confirmada;
        if (!app_confirmada && now >= 60000) { app_confirmada = true; esp_ota_mark_app_valid_cancel_rollback(); }

        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
