/* Lógica de control de la placa. Sin hardware: recibe lecturas y devuelve salidas.
 * Tiempos en ms, humedad en % x10, temperatura en °C x10. Port de referencia_python/control.py */
#ifndef BIGDRY_CONTROL_H
#define BIGDRY_CONTROL_H

#include <stdint.h>
#include <stdbool.h>
#include "bigdry_proto.h"

typedef struct {
    int32_t hist_x10;
    int32_t min_off_ms, min_on_ms;
    int32_t desescarche_tras_ms, desescarche_dur_ms;
    int32_t ventilador_post_ms;
    int32_t boya_filtro_ms, sensor_timeout_ms;
    int32_t temp_min_x10, temp_max_x10;
    int32_t rele_pausa_ms;
    int32_t ropa_rh;          /* objetivo fijo del modo Ropa (%) */
} bd_cfg_t;

typedef struct {
    bool k1, k2, k3;      /* compresor, ventilador on, ventilador alta */
    uint8_t estado;       /* BD_OFF ... BD_FAULT */
    uint8_t fallos;       /* BD_F_* */
    uint16_t espera_s;
    uint8_t pitido;       /* 0 nada, 1 corto, 2 largo, 3 alarma (solo un paso) */
} bd_salidas_t;

typedef struct {
    bd_cfg_t cfg;
    bd_salidas_t out;
    bool iniciado, comp, boya_llena, power_prev, tiene_lectura, tiene_defrost, tiene_boya_desde;
    bool fan_post;        /* el ventilador sigue un rato tras parar el compresor (hasta fan_post_hasta) */
    int32_t comp_cambio, ultimo_paro, acum_marcha, t_prev, defrost_ini, fan_post_hasta;
    int32_t k2_off_desde, k3_cambio, ult_lectura, boya_desde;
    int32_t ult_rh, ult_temp;
    uint8_t estado_prev;
} bd_control_t;

typedef struct {
    bool lectura_ok;       /* false si el SHT40 no dio lectura nueva */
    int32_t rh_x10, temp_x10;
    bool boya_llena;
    bool power;
    uint8_t objetivo;
    bool ventilador_alto;
    uint8_t modo;          /* 0 Auto, 1 Ropa: objetivo fijo y ventilador alto */
} bd_entradas_t;

void bd_cfg_defecto(bd_cfg_t *c);
void bd_control_init(bd_control_t *c, const bd_cfg_t *cfg);
/* Ajustes que de verdad se aplican (el modo Ropa fija objetivo y ventilador alto). */
void bd_control_efectivos(const bd_cfg_t *cfg, uint8_t objetivo, bool ventilador_alto, uint8_t modo,
                          uint8_t *obj_ef, bool *alto_ef);
const bd_salidas_t *bd_control_paso(bd_control_t *c, int32_t now_ms, const bd_entradas_t *in);

#endif
