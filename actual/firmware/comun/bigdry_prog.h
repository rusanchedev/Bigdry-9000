/* Programación semanal: periodos de funcionamiento por días y horas. C puro.
 * Dentro de un periodo el aparato está encendido con los ajustes del programa; fuera, apagado.
 * Se decide por la hora actual, así tras un corte de luz retoma lo que toca.
 * Solo actúa cuando CAMBIA el periodo: un cambio manual vale hasta el siguiente cambio.
 * Sin hora conocida no actúa. Misma lógica que referencia_python/programacion.py y el prototipo. */
#ifndef BIGDRY_PROG_H
#define BIGDRY_PROG_H

#include <stdbool.h>
#include "bigdry_proto.h"

#define BD_PROG_N 4

/* Índice del programa activo en el minuto de la semana w (0 = lunes 00:00), o -1 si ninguno. */
int bd_prog_en(const bd_prog_t *pr, int n, int w);

typedef struct { int8_t ultimo; } bd_prog_sched_t;   /* -2 = aún no evaluado */

typedef struct { uint8_t power, objetivo, modo, fan; } bd_prog_accion_t;

void bd_prog_sched_init(bd_prog_sched_t *s);
/* Fuerza reevaluar (p. ej. tras editar un programa). */
void bd_prog_sched_reevaluar(bd_prog_sched_t *s);
/* Devuelve true y rellena *a si hay que aplicar algo ahora. hora_ok=false: no hace nada. */
bool bd_prog_sched_paso(bd_prog_sched_t *s, const bd_prog_t *pr, int n, bool hora_ok, int w, bd_prog_accion_t *a);

#endif
