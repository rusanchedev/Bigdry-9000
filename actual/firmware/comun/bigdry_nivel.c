#include "bigdry_nivel.h"
#include <string.h>

void a02_init(a02_analizador_t *p) { p->n = 0; }

bool a02_push(a02_analizador_t *p, uint8_t byte, uint16_t *dist_mm)
{
    p->buf[p->n++] = byte;       /* n < 4 al volver, así que nunca desborda */
    for (;;) {
        uint8_t i = 0;
        while (i < p->n && p->buf[i] != 0xFF) i++;
        if (i > 0) {
            memmove(p->buf, p->buf + i, (size_t)(p->n - i));
            p->n = (uint8_t)(p->n - i);
        }
        if (p->n < 4) return false;
        if ((uint8_t)(0xFF + p->buf[1] + p->buf[2]) == p->buf[3]) {
            *dist_mm = (uint16_t)((p->buf[1] << 8) | p->buf[2]);
            p->n = 0;
            return true;
        }
        memmove(p->buf, p->buf + 1, 3);
        p->n = 3;
    }
}

uint8_t bd_nivel_porcentaje(uint16_t dist_mm, uint16_t vacio_mm, uint16_t lleno_mm)
{
    if (dist_mm < A02_DIST_MIN_MM || dist_mm > A02_DIST_MAX_MM) return BD_NIVEL_SIN_DATO;
    if (vacio_mm <= lleno_mm) return BD_NIVEL_SIN_DATO;
    int32_t n = ((int32_t)vacio_mm - (int32_t)dist_mm) * 100 / ((int32_t)vacio_mm - (int32_t)lleno_mm);
    if (n < 0) n = 0;
    if (n > 100) n = 100;
    return (uint8_t)n;
}
