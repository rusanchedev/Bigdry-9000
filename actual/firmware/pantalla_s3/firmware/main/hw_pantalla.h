/* Hardware de la Waveshare ESP32-S3-Touch-LCD-2.1: panel ST7701 RGB, táctil CST820, retroiluminación.
 * Pines y secuencia tomados del demo oficial de Waveshare. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_lcd_panel_ops.h"

#define PANTALLA_RES 480

void hw_iniciar(void);                         /* I2C, expansor, panel, táctil, retroiluminación */
esp_lcd_panel_handle_t hw_panel(void);
bool hw_tactil_leer(uint16_t *x, uint16_t *y); /* true si hay un toque */
void hw_brillo(uint8_t porcentaje);            /* 0..100 */

/* Reloj PCF85063 de la pantalla (guarda día de la semana y hora; la fecha no se usa).
 * semmin = minutos desde el lunes 00:00 (0..10079). Sin pila de reloj se pierde al cortarse la luz. */
bool hw_rtc_leer(uint16_t *semmin, uint8_t *segundos);   /* false si no hay hora válida (pérdida de alimentación) */
bool hw_rtc_escribir(uint16_t semmin);
