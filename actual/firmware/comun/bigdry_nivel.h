/* Sensor de nivel A02YYUW (UART 9600). Trama: 0xFF, alta, baja, suma. C puro. */
#ifndef BIGDRY_NIVEL_H
#define BIGDRY_NIVEL_H

#include <stdint.h>
#include <stdbool.h>

#define BD_NIVEL_SIN_DATO   255
#define A02_DIST_MIN_MM     30      /* zona ciega del sensor */
#define A02_DIST_MAX_MM     4500
/* VALORES DE PRUEBA: medir en el depósito real (distancia con el depósito vacío y con el lleno) */
#define BD_NIVEL_VACIO_MM   300
#define BD_NIVEL_LLENO_MM   60

typedef struct { uint8_t buf[4]; uint8_t n; } a02_analizador_t;

void a02_init(a02_analizador_t *p);
/* true si con este byte se completó una trama válida; la distancia sale en *dist_mm */
bool a02_push(a02_analizador_t *p, uint8_t byte, uint16_t *dist_mm);

/* 0..100 %, o BD_NIVEL_SIN_DATO si la medida o la calibración no son válidas */
uint8_t bd_nivel_porcentaje(uint16_t dist_mm, uint16_t vacio_mm, uint16_t lleno_mm);

#endif
