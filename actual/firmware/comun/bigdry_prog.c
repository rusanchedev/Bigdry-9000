#include "bigdry_prog.h"

int bd_prog_en(const bd_prog_t *pr, int n, int w)
{
    w %= 10080;
    int d = w / 1440, m = w % 1440;
    for (int i = 0; i < n; i++) {
        const bd_prog_t *q = &pr[i];
        if (!q->on) continue;
        if (q->ini < q->fin) {
            if (((q->dias >> d) & 1) && m >= q->ini && m < q->fin) return i;
        } else {                                                   /* cruza medianoche */
            if ((((q->dias >> d) & 1) && m >= q->ini) || (((q->dias >> ((d + 6) % 7)) & 1) && m < q->fin)) return i;
        }
    }
    return -1;
}

void bd_prog_sched_init(bd_prog_sched_t *s) { s->ultimo = -2; }
void bd_prog_sched_reevaluar(bd_prog_sched_t *s) { s->ultimo = -2; }

bool bd_prog_sched_paso(bd_prog_sched_t *s, const bd_prog_t *pr, int n, bool hora_ok, int w, bd_prog_accion_t *a)
{
    bool alguno = false;
    for (int i = 0; i < n; i++) if (pr[i].on) alguno = true;
    if (!alguno) { s->ultimo = -2; return false; }
    if (!hora_ok) return false;
    int act = bd_prog_en(pr, n, w);
    if (act == s->ultimo) return false;
    s->ultimo = (int8_t)act;
    if (act >= 0) {
        const bd_prog_t *q = &pr[act];
        a->power = 1; a->modo = q->modo; a->objetivo = q->objetivo; a->fan = q->fan;
        /* En Ropa la placa ignora objetivo y ventilador; se conservan los del programa. */
    } else {
        a->power = 0; a->modo = 0xFF; a->objetivo = 0; a->fan = 0;   /* 0xFF: no tocar modo/objetivo/ventilador */
    }
    return true;
}
