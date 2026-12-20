/* Enlace UART con la placa (protocolo en ../../../comun/bigdry_proto.h, ver PROTOCOLO_UART.md). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bigdry_proto.h"

typedef struct {
    bd_state_t st;      /* último STATE recibido */
    bool viva;          /* true si llegó un STATE hace menos de 3 s */
    bool hubo_estado;   /* true si ya se recibió alguno desde el arranque */
    uint8_t pair;       /* último PAIR_STATE */
    bd_prog_t progs[4]; /* programas tal como los guarda la placa (llegan con PROG) */
    uint8_t progs_mask; /* bit i = ya se recibió el programa i */
    bd_wifi_t wifi;     /* último WIFI_STATE (estado BD_WIFI_SIN_CONFIG si la placa aún no lo ha enviado) */
} enlace_estado_t;

void enlace_iniciar(void);
void enlace_leer(enlace_estado_t *out);
void enlace_set(uint8_t power, uint8_t target, uint8_t fan, uint8_t modo);
void enlace_pair_start(void);
void enlace_time(uint16_t semmin, uint8_t fuente);       /* manda la hora a la placa */
void enlace_prog_set(uint8_t idx, const bd_prog_t *p);   /* guarda un programa en la placa */
void enlace_prog_get(void);                              /* pide los 4 programas */
void enlace_wifi_cfg(void);                              /* pide a la placa abrir el punto de acceso de configuración */
