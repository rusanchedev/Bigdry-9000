#include "nivel_drv.h"
#include "driver/uart.h"
#include "bigdry_nivel.h"

#define UART_NIVEL   UART_NUM_0
#define PIN_NIVEL_TX 4
#define PIN_NIVEL_RX 5
#define VALIDEZ_MS   5000

static a02_analizador_t s_an;
static int32_t s_dist_filtrada;      /* mm, filtro exponencial */
static int32_t s_ult_ms;
static bool s_hay;

bool nivel_drv_init(void)
{
    uart_config_t cfg = { .baud_rate = 9600, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                          .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
                          .source_clk = UART_SCLK_DEFAULT };
    if (uart_driver_install(UART_NIVEL, 256, 0, 0, NULL, 0) != ESP_OK) return false;
    if (uart_param_config(UART_NIVEL, &cfg) != ESP_OK) return false;
    if (uart_set_pin(UART_NIVEL, PIN_NIVEL_TX, PIN_NIVEL_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK)
        return false;
    a02_init(&s_an);
    return true;
}

void nivel_drv_actualizar(int32_t now)
{
    uint8_t b;
    while (uart_read_bytes(UART_NIVEL, &b, 1, 0) == 1) {
        uint16_t d;
        if (!a02_push(&s_an, b, &d)) continue;
        if (d < A02_DIST_MIN_MM || d > A02_DIST_MAX_MM) continue;
        /* el agua se mueve con las vibraciones: se suaviza (1/4 de la medida nueva) */
        s_dist_filtrada = s_hay ? (s_dist_filtrada * 3 + (int32_t)d) / 4 : (int32_t)d;
        s_hay = true;
        s_ult_ms = now;
    }
}

uint8_t nivel_drv_porcentaje(int32_t now)
{
    /* diferencia en uint32: aguanta la vuelta del reloj de ms (24,8 días) */
    if (s_hay && (int32_t)((uint32_t)now - (uint32_t)s_ult_ms) > VALIDEZ_MS) s_hay = false;
    if (!s_hay) return BD_NIVEL_SIN_DATO;
    return bd_nivel_porcentaje((uint16_t)s_dist_filtrada, BD_NIVEL_VACIO_MM, BD_NIVEL_LLENO_MM);
}
