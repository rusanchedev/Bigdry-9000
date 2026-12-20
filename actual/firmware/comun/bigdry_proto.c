#include "bigdry_proto.h"
#include <string.h>

uint16_t bd_crc16(const uint8_t *d, size_t n)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)d[i] << 8;
        for (int k = 0; k < 8; k++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

size_t bd_codificar(uint8_t tipo, const uint8_t *datos, uint8_t len, uint8_t *out)
{
    if (len > BD_MAX_DATOS) return 0;
    out[0] = BD_SOF;
    out[1] = len;
    out[2] = tipo;
    if (len) memcpy(&out[3], datos, len);
    uint16_t crc = bd_crc16(&out[1], (size_t)2 + len);
    out[3 + len] = (uint8_t)(crc >> 8);
    out[4 + len] = (uint8_t)(crc & 0xFF);
    return (size_t)5 + len;
}

void bd_analizador_init(bd_analizador_t *p) { p->n = 0; }

int bd_analizador_push(bd_analizador_t *p, uint8_t byte, bd_trama_t *t)
{
    p->buf[p->n++] = byte;       /* nunca desborda: ver el bucle, n < BD_TRAMA_MAX al volver */
    for (;;) {
        uint8_t i = 0;
        while (i < p->n && p->buf[i] != BD_SOF) i++;
        if (i > 0) {
            memmove(p->buf, p->buf + i, (size_t)(p->n - i));
            p->n = (uint8_t)(p->n - i);
        }
        if (p->n < 2) return 0;
        uint8_t len = p->buf[1];
        if (len > BD_MAX_DATOS) {
            memmove(p->buf, p->buf + 1, (size_t)(p->n - 1));
            p->n--;
            continue;
        }
        uint8_t total = (uint8_t)(5 + len);
        if (p->n < total) return 0;
        uint16_t crc = bd_crc16(&p->buf[1], (size_t)2 + len);
        uint16_t rx = (uint16_t)((p->buf[3 + len] << 8) | p->buf[4 + len]);
        if (crc == rx) {
            t->tipo = p->buf[2];
            t->len = len;
            memcpy(t->datos, &p->buf[3], len);
            memmove(p->buf, p->buf + total, (size_t)(p->n - total));
            p->n = (uint8_t)(p->n - total);
            return 1;
        }
        memmove(p->buf, p->buf + 1, (size_t)(p->n - 1));
        p->n--;
    }
}

size_t bd_msg_ping(uint8_t seq, uint8_t *out) { return bd_codificar(BD_T_PING, &seq, 1, out); }

size_t bd_msg_set(uint8_t power, uint8_t target, uint8_t fan, uint8_t modo, uint8_t *out)
{
    uint8_t d[4] = { power ? 1 : 0, target, fan ? 1 : 0, modo };
    return bd_codificar(BD_T_SET, d, 4, out);
}

size_t bd_msg_pair_start(uint8_t *out) { return bd_codificar(BD_T_PAIR_START, NULL, 0, out); }

size_t bd_msg_state(const bd_state_t *s, uint8_t *out)
{
    uint8_t d[13] = { s->state, s->power, s->target, s->fan, s->faults, s->modo, s->nivel,
                      (uint8_t)(s->rh_x10 >> 8), (uint8_t)(s->rh_x10 & 0xFF),
                      (uint8_t)((uint16_t)s->temp_x10 >> 8), (uint8_t)((uint16_t)s->temp_x10 & 0xFF),
                      (uint8_t)(s->wait_s >> 8), (uint8_t)(s->wait_s & 0xFF) };
    return bd_codificar(BD_T_STATE, d, 13, out);
}

size_t bd_msg_pair_state(uint8_t pair, uint8_t *out) { return bd_codificar(BD_T_PAIR_STATE, &pair, 1, out); }

size_t bd_msg_time(uint16_t semmin, uint8_t fuente, uint8_t *out)
{
    uint8_t d[3] = { (uint8_t)(semmin >> 8), (uint8_t)(semmin & 0xFF), fuente };
    return bd_codificar(BD_T_TIME, d, 3, out);
}

static size_t prog_a_trama(uint8_t tipo, uint8_t idx, const bd_prog_t *p, uint8_t *out)
{
    uint8_t d[10] = { idx, p->on ? 1 : 0, p->dias, (uint8_t)(p->ini >> 8), (uint8_t)(p->ini & 0xFF),
                      (uint8_t)(p->fin >> 8), (uint8_t)(p->fin & 0xFF), p->objetivo, p->modo, p->fan ? 1 : 0 };
    return bd_codificar(tipo, d, 10, out);
}
size_t bd_msg_prog_set(uint8_t idx, const bd_prog_t *p, uint8_t *out) { return prog_a_trama(BD_T_PROG_SET, idx, p, out); }
size_t bd_msg_prog(uint8_t idx, const bd_prog_t *p, uint8_t *out) { return prog_a_trama(BD_T_PROG, idx, p, out); }
size_t bd_msg_prog_get(uint8_t *out) { return bd_codificar(BD_T_PROG_GET, NULL, 0, out); }

int bd_leer_time(const bd_trama_t *t, uint16_t *semmin, uint8_t *fuente)
{
    if (t->tipo != BD_T_TIME || t->len != 3) return 0;
    uint16_t w = (uint16_t)((t->datos[0] << 8) | t->datos[1]);
    if (w >= 10080) return 0;
    *semmin = w; *fuente = t->datos[2];
    return 1;
}

int bd_leer_prog(const bd_trama_t *t, uint8_t *idx, bd_prog_t *p)
{
    if ((t->tipo != BD_T_PROG_SET && t->tipo != BD_T_PROG) || t->len != 10) return 0;
    const uint8_t *d = t->datos;
    uint16_t ini = (uint16_t)((d[3] << 8) | d[4]), fin = (uint16_t)((d[5] << 8) | d[6]);
    if (d[0] >= 4 || d[1] > 1 || (d[2] & 0x80) || ini > 1440 || fin > 1440 || d[7] < 30 || d[7] > 80 || d[8] > 1 || d[9] > 1)
        return 0;
    *idx = d[0];
    p->on = d[1]; p->dias = d[2]; p->ini = ini; p->fin = fin; p->objetivo = d[7]; p->modo = d[8]; p->fan = d[9];
    return 1;
}

size_t bd_msg_wifi_cfg(uint8_t *out) { return bd_codificar(BD_T_WIFI_CFG, NULL, 0, out); }

size_t bd_msg_wifi_state(const bd_wifi_t *w, uint8_t *out)
{
    uint8_t d[15] = { w->estado, w->ip[0], w->ip[1], w->ip[2], w->ip[3], (uint8_t)(w->ap_n >> 8), (uint8_t)(w->ap_n & 0xFF) };
    memcpy(&d[7], w->ap_clave, 8);
    return bd_codificar(BD_T_WIFI_STATE, d, 15, out);
}

int bd_leer_wifi(const bd_trama_t *t, bd_wifi_t *w)
{
    if (t->tipo != BD_T_WIFI_STATE || t->len != 15 || t->datos[0] > BD_WIFI_FALLO) return 0;
    w->estado = t->datos[0];
    memcpy(w->ip, &t->datos[1], 4);
    w->ap_n = (uint16_t)((t->datos[5] << 8) | t->datos[6]);
    memcpy(w->ap_clave, &t->datos[7], 8);
    return 1;
}

int bd_leer_state(const bd_trama_t *t, bd_state_t *s)
{
    if (t->tipo != BD_T_STATE || t->len != 13) return 0;
    const uint8_t *d = t->datos;
    s->state = d[0]; s->power = d[1]; s->target = d[2]; s->fan = d[3]; s->faults = d[4];
    s->modo = d[5];
    s->nivel = d[6];
    s->rh_x10 = (uint16_t)((d[7] << 8) | d[8]);
    s->temp_x10 = (int16_t)(uint16_t)((d[9] << 8) | d[10]);
    s->wait_s = (uint16_t)((d[11] << 8) | d[12]);
    return 1;
}

int bd_leer_set(const bd_trama_t *t, uint8_t *power, uint8_t *target, uint8_t *fan, uint8_t *modo)
{
    if (t->tipo != BD_T_SET || t->len != 4) return 0;
    *power = t->datos[0] ? 1 : 0;
    *target = t->datos[1];
    *fan = t->datos[2] ? 1 : 0;
    *modo = t->datos[3] == 1 ? 1 : 0;
    return 1;
}
