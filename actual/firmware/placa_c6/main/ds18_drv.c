#include "ds18_drv.h"
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bigdry_ds18b20.h"

#define PIN_1W   23
#define TAG      "ds18"
#define MAX_SONDAS 2
#define VALIDEZ_MS 10000

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_rom[MAX_SONDAS][8];
static int s_n;
static int32_t s_t[MAX_SONDAS];
static int32_t s_t_ms[MAX_SONDAS];
static bool s_hay[MAX_SONDAS];

/* ---- bit a bit, con las interrupciones desactivadas solo durante cada ranura ---- */
static bool ow_reset(void *c)
{
    (void)c;
    gpio_set_level(PIN_1W, 0);
    esp_rom_delay_us(480);
    portENTER_CRITICAL(&s_mux);
    gpio_set_level(PIN_1W, 1);
    esp_rom_delay_us(70);
    int presente = gpio_get_level(PIN_1W) == 0;
    portEXIT_CRITICAL(&s_mux);
    esp_rom_delay_us(410);
    return presente;
}

static void ow_escribir_bit(void *c, int bit)
{
    (void)c;
    portENTER_CRITICAL(&s_mux);
    gpio_set_level(PIN_1W, 0);
    esp_rom_delay_us(bit ? 6 : 60);
    gpio_set_level(PIN_1W, 1);
    esp_rom_delay_us(bit ? 64 : 10);
    portEXIT_CRITICAL(&s_mux);
}

static int ow_leer_bit(void *c)
{
    (void)c;
    portENTER_CRITICAL(&s_mux);
    gpio_set_level(PIN_1W, 0);
    esp_rom_delay_us(6);
    gpio_set_level(PIN_1W, 1);
    esp_rom_delay_us(9);
    int v = gpio_get_level(PIN_1W);
    portEXIT_CRITICAL(&s_mux);
    esp_rom_delay_us(55);
    return v;
}

static const ds18_bus_t BUS = { NULL, ow_reset, ow_escribir_bit, ow_leer_bit };

static int cmp_rom(const void *a, const void *b) { return memcmp(a, b, 8); }

static void buscar(void)
{
    ds18_busqueda_t b; ds18_busqueda_init(&b);
    uint8_t rom[8], tmp[MAX_SONDAS][8];
    int n = 0, r;
    while (n < MAX_SONDAS && (r = ds18_buscar_siguiente(&BUS, &b, rom)) == 1) {
        memcpy(tmp[n++], rom, 8);
    }
    /* Orden provisional por número de ROM: la primera es el evaporador (J8) y la segunda el
     * condensador (J9). Hay que confirmarlo calentando una sonda y viendo cuál sube. */
    qsort(tmp, (size_t)n, 8, cmp_rom);
    memcpy(s_rom, tmp, sizeof(s_rom));
    if (n != s_n) ESP_LOGI(TAG, "sondas encontradas: %d", n);
    s_n = n;
}

static bool leer_una(const uint8_t rom[8], int32_t *t)
{
    if (!ow_reset(NULL)) return false;
    ds18_escribir_byte(&BUS, DS18_CMD_ELEGIR_ROM);
    for (int i = 0; i < 8; i++) ds18_escribir_byte(&BUS, rom[i]);
    ds18_escribir_byte(&BUS, DS18_CMD_LEER_MEMORIA);
    uint8_t sp[9];
    for (int i = 0; i < 9; i++) sp[i] = ds18_leer_byte(&BUS);
    return ds18_temp_x10(sp, t);
}

static void tarea(void *arg)
{
    (void)arg;
    int ciclos = 0;
    for (;;) {
        if (s_n == 0 || ++ciclos % 30 == 0) buscar();
        if (s_n > 0 && ow_reset(NULL)) {
            ds18_escribir_byte(&BUS, DS18_CMD_SALTAR_ROM);
            ds18_escribir_byte(&BUS, DS18_CMD_CONVERTIR);
            vTaskDelay(pdMS_TO_TICKS(800));            /* 12 bits: hasta 750 ms */
            for (int i = 0; i < s_n; i++) {
                int32_t t;
                if (leer_una(s_rom[i], &t)) {
                    s_t[i] = t;
                    s_t_ms[i] = (int32_t)(esp_timer_get_time() / 1000);
                    s_hay[i] = true;
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1200));
    }
}

bool ds18_drv_init(void)
{
    gpio_config_t c = {
        .pin_bit_mask = 1ULL << PIN_1W,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,       /* drenador abierto; el pull-up es R20 */
        .pull_up_en = GPIO_PULLUP_DISABLE,
    };
    if (gpio_config(&c) != ESP_OK) return false;
    gpio_set_level(PIN_1W, 1);
    return xTaskCreate(tarea, "ds18", 3072, NULL, 3, NULL) == pdPASS;
}

ds18_lecturas_t ds18_drv_lecturas(int32_t now_ms)
{
    ds18_lecturas_t l = { .sondas = s_n };
    /* diferencias en uint32: aguantan la vuelta del reloj de ms (24,8 días) */
    for (int i = 0; i < MAX_SONDAS && i < s_n; i++)
        if (s_hay[i] && (int32_t)((uint32_t)now_ms - (uint32_t)s_t_ms[i]) >= VALIDEZ_MS) s_hay[i] = false;
    if (s_n > 0 && s_hay[0]) { l.evap_ok = true; l.evap_x10 = s_t[0]; }
    if (s_n > 1 && s_hay[1]) { l.cond_ok = true; l.cond_x10 = s_t[1]; }
    return l;
}
