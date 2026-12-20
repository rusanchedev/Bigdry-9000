/* Interfaz entre main.c (control) y los módulos de red (web, MQTT). Los módulos de red solo pueden
 * LEER el estado y PEDIR cambios de los ajustes del usuario (encendido, objetivo, ventilador, modo).
 * Las protecciones (boya, sensor, temperatura, esperas del compresor) las impone siempre el control. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t state, power, target, fan, modo, faults, nivel;   /* nivel 255 = sin dato */
    int16_t rh_x10, temp_x10;
    uint16_t wait_s;
    bool hora_ok;
} app_estado_t;

void app_leer_estado(app_estado_t *out);                      /* seguro desde cualquier tarea */
/* Pide un cambio; -1 = no tocar ese campo. Se limita a rangos válidos y lo aplica el bucle de control. */
void app_orden(int power, int objetivo, int fan, int modo);
