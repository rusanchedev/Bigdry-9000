#ifndef NIVEL_DRV_H
#define NIVEL_DRV_H

#include <stdbool.h>
#include <stdint.h>

/* A02YYUW en J10: sensor TX -> divisor -> GPIO5 (RX de la placa). GPIO4 (TX de la placa) no se usa:
 * el sensor emite solo. Usa UART0 a 9600; la consola va por USB-Serial-JTAG (ver sdkconfig.defaults). */
bool nivel_drv_init(void);
void nivel_drv_actualizar(int32_t now_ms);          /* llamar a menudo: lee y filtra lo que haya llegado */
uint8_t nivel_drv_porcentaje(int32_t now_ms);       /* 0..100, o 255 si no hay lectura de menos de 5 s */

#endif
