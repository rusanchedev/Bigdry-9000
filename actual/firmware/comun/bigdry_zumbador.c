#include "bigdry_zumbador.h"

static const uint16_t P_CORTO[]  = { 100 };
static const uint16_t P_LARGO[]  = { 500 };
static const uint16_t P_ALARMA[] = { 200, 150, 200, 150, 200 };

void bd_zumbador_init(bd_zumbador_t *z)
{
    z->seg = 0; z->n = 0; z->idx = 0; z->id = 0; z->t_ini = 0; z->activo = false;
}

void bd_zumbador_pedir(bd_zumbador_t *z, uint8_t pitido, int32_t now)
{
    if (pitido < 1 || pitido > 3) return;
    if (z->activo && z->id > pitido) return;
    switch (pitido) {
    case 1: z->seg = P_CORTO;  z->n = 1; break;
    case 2: z->seg = P_LARGO;  z->n = 1; break;
    default: z->seg = P_ALARMA; z->n = 5; break;
    }
    z->id = pitido;
    z->idx = 0;
    z->t_ini = now;
    z->activo = true;
}

bool bd_zumbador_paso(bd_zumbador_t *z, int32_t now)
{
    if (!z->activo) return false;
    while (z->idx < z->n && now - z->t_ini >= (int32_t)z->seg[z->idx]) {
        z->t_ini += z->seg[z->idx];
        z->idx++;
    }
    if (z->idx >= z->n) { z->activo = false; return false; }
    return (z->idx % 2) == 0;
}
