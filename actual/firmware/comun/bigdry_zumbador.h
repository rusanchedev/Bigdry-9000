/* Patrones del zumbador. C puro. Todos los patrones son finitos: el zumbador nunca se queda
 * encendido (con GPIO11 fijo en alto no suena y R27 se calienta). */
#ifndef BIGDRY_ZUMBADOR_H
#define BIGDRY_ZUMBADOR_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    const uint16_t *seg;   /* duraciones en ms: encendido, apagado, encendido, ... */
    uint8_t n, idx, id;
    int32_t t_ini;
    bool activo;
} bd_zumbador_t;

void bd_zumbador_init(bd_zumbador_t *z);
/* pitido: 1 corto, 2 largo, 3 alarma, 0 nada. Un aviso de menor prioridad no pisa a uno mayor. */
void bd_zumbador_pedir(bd_zumbador_t *z, uint8_t pitido, int32_t now_ms);
/* Devuelve true si el zumbador debe sonar ahora. */
bool bd_zumbador_paso(bd_zumbador_t *z, int32_t now_ms);

#endif
