#include "enlace.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

#define UART_ENLACE UART_NUM_1
#define PIN_TX 43     /* TXD de la cabecera: va al RX de la placa (J7 pin 4) */
#define PIN_RX 44     /* RXD de la cabecera: viene del TX de la placa (J7 pin 3) */
#define MUERTA_US (3 * 1000000LL)

static SemaphoreHandle_t mtx;
static enlace_estado_t est;
static int64_t ultimo_state_us;
static uint8_t ult_set[4];
static bool hay_set;

static void enviar(const uint8_t *b, size_t n) { uart_write_bytes(UART_ENLACE, (const char *)b, n); }

void enlace_leer(enlace_estado_t *out)
{
    xSemaphoreTake(mtx, portMAX_DELAY);
    est.viva = est.hubo_estado && (esp_timer_get_time() - ultimo_state_us) < MUERTA_US;
    *out = est;
    xSemaphoreGive(mtx);
}

void enlace_set(uint8_t power, uint8_t target, uint8_t fan, uint8_t modo)
{
    uint8_t t[BD_TRAMA_MAX];
    xSemaphoreTake(mtx, portMAX_DELAY);
    ult_set[0] = power; ult_set[1] = target; ult_set[2] = fan; ult_set[3] = modo; hay_set = true;
    xSemaphoreGive(mtx);
    size_t n = bd_msg_set(power, target, fan, modo, t);
    if (n) enviar(t, n);
}

void enlace_time(uint16_t semmin, uint8_t fuente)
{
    uint8_t t[BD_TRAMA_MAX];
    size_t n = bd_msg_time(semmin, fuente, t);
    if (n) enviar(t, n);
}

void enlace_prog_set(uint8_t idx, const bd_prog_t *p)
{
    uint8_t t[BD_TRAMA_MAX];
    size_t n = bd_msg_prog_set(idx, p, t);
    if (n) enviar(t, n);
}

void enlace_prog_get(void)
{
    uint8_t t[BD_TRAMA_MAX];
    size_t n = bd_msg_prog_get(t);
    if (n) enviar(t, n);
}

void enlace_wifi_cfg(void)
{
    uint8_t t[BD_TRAMA_MAX];
    size_t n = bd_msg_wifi_cfg(t);
    if (n) enviar(t, n);
}

void enlace_pair_start(void)
{
    uint8_t t[BD_TRAMA_MAX];
    size_t n = bd_msg_pair_start(t);
    if (n) enviar(t, n);
}

static void tarea(void *arg)
{
    bd_analizador_t an; bd_analizador_init(&an);
    uint8_t seq = 0, b;
    int64_t prox_ping = 0, prox_set = 0;
    for (;;) {
        while (uart_read_bytes(UART_ENLACE, &b, 1, pdMS_TO_TICKS(20)) == 1) {
            bd_trama_t tr;
            if (!bd_analizador_push(&an, b, &tr)) continue;
            xSemaphoreTake(mtx, portMAX_DELAY);
            if (tr.tipo == BD_T_STATE) {
                bd_state_t s;
                if (bd_leer_state(&tr, &s)) { est.st = s; est.hubo_estado = true; ultimo_state_us = esp_timer_get_time(); }
            } else if (tr.tipo == BD_T_PAIR_STATE && tr.len == 1) {
                est.pair = tr.datos[0];
            } else if (tr.tipo == BD_T_WIFI_STATE) {
                bd_wifi_t w;
                if (bd_leer_wifi(&tr, &w)) est.wifi = w;
            } else if (tr.tipo == BD_T_PROG) {
                uint8_t idx; bd_prog_t p;
                if (bd_leer_prog(&tr, &idx, &p)) { est.progs[idx] = p; est.progs_mask |= (uint8_t)(1u << idx); }
            }
            xSemaphoreGive(mtx);
        }
        int64_t ahora = esp_timer_get_time();
        if (ahora >= prox_ping) {                 /* latido cada 1 s: la placa nos da por vivos 10 s */
            uint8_t t[BD_TRAMA_MAX]; size_t n = bd_msg_ping(seq++, t); if (n) enviar(t, n);
            prox_ping = ahora + 1000000;
        }
        if (ahora >= prox_set) {                  /* reenvío de la última orden cada 5 s (idempotente) */
            prox_set = ahora + 5000000;
            xSemaphoreTake(mtx, portMAX_DELAY);
            bool hay = hay_set; uint8_t s4[4]; memcpy(s4, ult_set, 4);
            xSemaphoreGive(mtx);
            if (hay) { uint8_t t[BD_TRAMA_MAX]; size_t n = bd_msg_set(s4[0], s4[1], s4[2], s4[3], t); if (n) enviar(t, n); }
        }
    }
}

void enlace_iniciar(void)
{
    mtx = xSemaphoreCreateMutex();
    uart_config_t c = { .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT };
    ESP_ERROR_CHECK(uart_driver_install(UART_ENLACE, 512, 512, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_ENLACE, &c));
    ESP_ERROR_CHECK(uart_set_pin(UART_ENLACE, PIN_TX, PIN_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    xTaskCreate(tarea, "enlace", 4096, NULL, 5, NULL);
}
