#ifndef DS18_DRV_H
#define DS18_DRV_H

#include <stdbool.h>
#include <stdint.h>

/* Bus 1-Wire en GPIO23 con R20 de 4,7 k a 3,3 V (J8 evaporador, J9 condensador).
 * Una tarea propia lee las sondas cada 2 s; no bloquea el control. */
typedef struct {
    int sondas;                 /* cuántas se han encontrado */
    bool evap_ok, cond_ok;      /* hay lectura válida y reciente (menos de 10 s) */
    int32_t evap_x10, cond_x10; /* °C x10 */
} ds18_lecturas_t;

bool ds18_drv_init(void);
ds18_lecturas_t ds18_drv_lecturas(int32_t now_ms);

#endif
