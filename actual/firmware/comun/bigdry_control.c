#include "bigdry_control.h"
#include <string.h>

#define NUNCA (-1000000000)

/* Tiempo en ms con int32: da la vuelta a los 24,8 días. Todas las cuentas son diferencias
 * (DT) hechas en uint32, que no tienen comportamiento indefinido y aguantan la vuelta, y las
 * marcas antiguas se «saturan» (SAT) para que una diferencia nunca pase de un límite pequeño.
 * Así el control sigue bien aunque el aparato lleve meses encendido. */
#define DT(a, b) ((int32_t)((uint32_t)(a) - (uint32_t)(b)))
static void sat(int32_t now, int32_t *marca, int32_t limite)
{
    if (DT(now, *marca) > limite) *marca = (int32_t)((uint32_t)now - (uint32_t)limite);
}

void bd_cfg_defecto(bd_cfg_t *c)
{
    c->hist_x10 = 20;
    c->min_off_ms = 180000;
    c->min_on_ms = 60000;
    c->desescarche_tras_ms = 45 * 60000;
    c->desescarche_dur_ms = 10 * 60000;
    c->ventilador_post_ms = 30000;
    c->boya_filtro_ms = 2000;
    c->sensor_timeout_ms = 30000;
    c->temp_min_x10 = 50;
    c->temp_max_x10 = 400;
    c->rele_pausa_ms = 200;
    c->ropa_rh = 35;
}

void bd_control_init(bd_control_t *c, const bd_cfg_t *cfg)
{
    memset(c, 0, sizeof(*c));
    if (cfg) c->cfg = *cfg; else bd_cfg_defecto(&c->cfg);
    c->comp_cambio = NUNCA;
    c->fan_post = false;
    c->estado_prev = BD_OFF;
}

static void comp_set(bd_control_t *c, int32_t now, bool on)
{
    if (on == c->comp) return;
    c->comp = on;
    c->comp_cambio = now;
    if (!on) c->ultimo_paro = now;
}

void bd_control_efectivos(const bd_cfg_t *cfg, uint8_t objetivo, bool ventilador_alto, uint8_t modo,
                          uint8_t *obj_ef, bool *alto_ef)
{
    if (modo == 1) { *obj_ef = (uint8_t)cfg->ropa_rh; *alto_ef = true; }
    else { *obj_ef = objetivo; *alto_ef = ventilador_alto; }
}

const bd_salidas_t *bd_control_paso(bd_control_t *c, int32_t now, const bd_entradas_t *in_orig)
{
    const bd_cfg_t *cf = &c->cfg;
    bd_entradas_t ef = *in_orig;
    bd_control_efectivos(cf, in_orig->objetivo, in_orig->ventilador_alto, in_orig->modo,
                         &ef.objetivo, &ef.ventilador_alto);
    const bd_entradas_t *in = &ef;
    if (!c->iniciado) {
        c->iniciado = true;
        c->ultimo_paro = now;      /* la espera de seguridad cuenta desde el arranque */
        c->ult_lectura = now;
        c->k2_off_desde = now;
        c->k3_cambio = now;
        c->t_prev = now;
    }
    int32_t dt = DT(now, c->t_prev);
    if (dt < 0) dt = 0;
    c->t_prev = now;

    /* marcas antiguas: se acercan a "now" sin cambiar ninguna comparación (ver DT/SAT) */
    sat(now, &c->ultimo_paro, cf->min_off_ms);
    sat(now, &c->ult_lectura, cf->sensor_timeout_ms);
    sat(now, &c->k2_off_desde, cf->rele_pausa_ms);
    sat(now, &c->k3_cambio, cf->rele_pausa_ms);
    if (c->comp) sat(now, &c->comp_cambio, cf->min_on_ms);
    if (c->tiene_boya_desde) sat(now, &c->boya_desde, cf->boya_filtro_ms);
    if (c->tiene_defrost) sat(now, &c->defrost_ini, cf->desescarche_dur_ms);

    /* boya con filtro en ambos sentidos */
    if (in->boya_llena != c->boya_llena) {
        if (!c->tiene_boya_desde) { c->tiene_boya_desde = true; c->boya_desde = now; }
        if (DT(now, c->boya_desde) >= cf->boya_filtro_ms) {
            c->boya_llena = in->boya_llena;
            c->tiene_boya_desde = false;
        }
    } else {
        c->tiene_boya_desde = false;
    }

    /* sensor: sin lectura nueva se usa la última conocida hasta el tiempo límite */
    int32_t rh = c->ult_rh, temp = c->ult_temp;
    if (in->lectura_ok) {
        c->ult_lectura = now;
        c->ult_rh = rh = in->rh_x10;
        c->ult_temp = temp = in->temp_x10;
        c->tiene_lectura = true;
    }
    uint8_t fallos = 0;
    if (DT(now, c->ult_lectura) >= cf->sensor_timeout_ms) fallos |= BD_F_SENSOR;
    if (in->lectura_ok) {
        if (temp > cf->temp_max_x10) fallos |= BD_F_HOT;
        if (temp < cf->temp_min_x10) fallos |= BD_F_COLD;
    }
    if (c->boya_llena) fallos |= BD_F_TANK;

    uint8_t estado = BD_OFF;
    uint16_t espera = 0;
    bool fan_quiere = false;

    if (!in->power) {
        comp_set(c, now, false);
        c->tiene_defrost = false;
        c->acum_marcha = 0;
        c->fan_post = false;
    } else if (fallos) {
        comp_set(c, now, false);
        c->tiene_defrost = false;
        c->fan_post = false;
        estado = (fallos & BD_F_TANK) ? BD_TANK_FULL : BD_FAULT;
    } else if (!c->tiene_lectura) {
        comp_set(c, now, false);   /* aún no hay ninguna lectura: esperar */
        estado = BD_IDLE;
    } else {
        estado = BD_IDLE;
        if (c->comp) c->acum_marcha += dt;
        if (c->tiene_defrost) {
            estado = BD_DEFROST;
            fan_quiere = true;
            if (DT(now, c->defrost_ini) >= cf->desescarche_dur_ms) {
                c->tiene_defrost = false;
                c->acum_marcha = 0;
                estado = BD_IDLE;
            }
        }
        if (!c->tiene_defrost) {
            int32_t alto = (int32_t)in->objetivo * 10 + cf->hist_x10;
            int32_t bajo = (int32_t)in->objetivo * 10 - cf->hist_x10;
            if (c->comp) {
                if (c->acum_marcha >= cf->desescarche_tras_ms) {
                    comp_set(c, now, false);
                    c->tiene_defrost = true;
                    c->defrost_ini = now;
                    estado = BD_DEFROST;
                    fan_quiere = true;
                } else if (rh <= bajo && DT(now, c->comp_cambio) >= cf->min_on_ms) {
                    comp_set(c, now, false);
                    c->fan_post = true;
                c->fan_post_hasta = (int32_t)((uint32_t)now + (uint32_t)cf->ventilador_post_ms);
                } else {
                    estado = BD_COOLING;
                }
            } else if (rh >= alto) {
                int32_t falta = cf->min_off_ms - DT(now, c->ultimo_paro);
                if (falta > 0) {
                    estado = BD_WAIT_RESTART;
                    espera = (uint16_t)((falta + 999) / 1000);
                } else {
                    comp_set(c, now, true);
                    estado = BD_COOLING;
                }
            }
        }
    }
    if (estado == BD_COOLING) fan_quiere = true;
    if (c->fan_post) {
        if (DT(now, c->fan_post_hasta) < 0) { if (in->power) fan_quiere = true; }
        else c->fan_post = false;
    }

    /* ventilador: K2 abre antes de mover K3 y cierra después */
    bool k2 = c->out.k2, k3 = c->out.k3;
    if (!fan_quiere) k2 = false;
    else if (k3 != in->ventilador_alto) k2 = false;
    else if (DT(now, c->k3_cambio) >= cf->rele_pausa_ms) k2 = true;
    if (c->out.k2 && !k2) c->k2_off_desde = now;
    if (!k2 && k3 != in->ventilador_alto && DT(now, c->k2_off_desde) >= cf->rele_pausa_ms) {
        k3 = in->ventilador_alto;
        c->k3_cambio = now;
    }

    uint8_t pitido = 0;
    if (in->power != c->power_prev) pitido = 1;
    if (estado != c->estado_prev && (estado == BD_TANK_FULL || estado == BD_FAULT)) pitido = 3;
    c->power_prev = in->power;
    c->estado_prev = estado;

    c->out.k1 = c->comp;
    c->out.k2 = k2;
    c->out.k3 = k3;
    c->out.estado = estado;
    c->out.fallos = fallos;
    c->out.espera_s = espera;
    c->out.pitido = pitido;
    return &c->out;
}
