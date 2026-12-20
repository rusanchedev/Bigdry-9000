/* Interfaz LVGL de la pantalla BigDry. Es el traslado del prototipo ../../prototipo_interfaz.html
 * (ese archivo es la referencia visual: colores, posiciones y textos salen de ahí).
 * Corre en el hilo de LVGL; el enlace UART le pasa el estado con enlace_leer().
 *
 * Pantallas: principal (estilo Aro o Vaso de agua), desescarche (solo cubito + palabra), reposo (logo + hora),
 * y menús: Ajustes, Hora, Brillo, Programación y editor de programa. Bloqueo infantil encima de todo. */
#include "ui.h"
#include "enlace.h"
#include "hw_pantalla.h"
#include "logo_piezas.h"
#include "icono_zigbee.h"
#include "bigdry_prog.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CX 240
#define CY 240

/* ---- tiempos (ajustables) ---- */
#define T_REPOSO_MS       15000     /* sin tocar: vuelve a la pantalla principal / logo si está apagado */
#define T_APAGAR_MS      300000     /* apagado y sin tocar: apaga la retroiluminación (5 min) */
#define BRILLO_REPOSO        25     /* % máximo de retroiluminación con el logo */
#define T_CICLO_LOGO_MS   12000
#define T_DESBLOQUEO_MS    5000     /* bloqueo infantil: mantener pulsado */
#define T_VER_NORMAL_MS   15000     /* en desescarche, un toque enseña la pantalla normal este rato */

/* ---- colores fijos ---- */
#define H_FONDO    0x0b0c0e
#define H_GRIS_ARO 0x555a62
#define H_TENUE    0x9aa0aa
#define H_BASE     0x2a2d33
#define H_BOTON    0x3a3f47
#define H_MORADO   0xb48cff
#define H_AMBAR    0xf0b429
#define H_ROJO     0xff4d4d
#define H_DESESC   0xff8a3d
#define C(h) lv_color_hex(h)

/* Paletas: día (vivo), noche (grises) y apagado (grises). */
typedef struct { uint32_t cool, idle, on, fan, autoc, agua; } pal_t;
static const pal_t P_DIA   = { 0x2ec4b6, 0x35c26b, 0x35c26b, 0x2ec4b6, 0x2ec4b6, 0x3a9fe0 };
static const pal_t P_NOCHE = { 0xe8eaee, 0xc9ced6, 0xe8eaee, 0xe8eaee, 0x5b6370, 0x6f93b3 };
static const pal_t P_GRIS  = { 0x8a909a, 0x8a909a, 0x8a909a, 0x8a909a, 0x5b6370, 0x5d6672 };

extern const uint8_t ttf_ini[] asm("_binary_montserrat_ttf_start");
extern const uint8_t ttf_fin[] asm("_binary_montserrat_ttf_end");

/* ---------- estado de la interfaz ---------- */
typedef enum { P_PRINC, P_AJUSTES, P_HORA, P_BRILLO, P_PROG, P_PROGED, P_PROGRES, P_WIFI } pant_t;
static pant_t pant = P_PRINC;

static struct { uint8_t estilo, tema, brillo; } cfg = { 0, 0, 80 };   /* estilo 0 Aro / 1 Vaso; tema 0 Día / 1 Noche */
static bool cfg_sucio;
static uint32_t cfg_t;

/* orden deseada por el usuario; lo que la placa aplica llega en STATE */
static struct { uint8_t power, target, fan, modo; } L = { 0, 50, 0, 0 };
static bool sincronizado;
static uint32_t t_cambio_local;

static bd_prog_t progs[BD_PROG_N];
static bool progs_ok;
static int prog_sel;

static bool bloqueado, apagado_ui, pantalla_apagada, alerta_previa, reposo_vis;
static int est_ef;                    /* estado efectivo (7 = sin conexión con la placa) */
static uint32_t ver_normal_t0;
static bool ver_normal;
static uint32_t vinc_t0;
static bool vinc;
static int brillo_aplicado = -1;

/* hora: minutos desde el lunes 00:00 en el instante hora_t0 (ms de LVGL) */
static bool hora_ok;
static uint16_t hora_base;
static uint32_t hora_t0;
static const char *const DIAS[7] = { "lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo" };
static const char *const ABR[7] = { "lun", "mar", "mié", "jue", "vie", "sáb", "dom" };
static const char LET[7] = { 'L', 'M', 'X', 'J', 'V', 'S', 'D' };

static int hora_semana(void) { return (int)((hora_base + lv_tick_elaps(hora_t0) / 60000u) % 10080u); }
static void hora_poner(uint16_t w, uint32_t seg)
{
    hora_base = w % 10080; hora_t0 = lv_tick_get() - seg * 1000u; hora_ok = true;
}

static const pal_t *pal(void) { return apagado_ui ? &P_GRIS : (cfg.tema ? &P_NOCHE : &P_DIA); }
static const pal_t *pal_tema(void) { return cfg.tema ? &P_NOCHE : &P_DIA; }

/* ---------- fuentes (Montserrat embebida; se crean al primer uso) ---------- */
static const lv_font_t *F(int px)
{
    static lv_font_t *tabla[200];
    if (px < 8 || px >= 200) px = 16;
    if (!tabla[px]) tabla[px] = lv_tiny_ttf_create_data(ttf_ini, (size_t)(ttf_fin - ttf_ini), px);
    return tabla[px];
}
static int asc(const lv_font_t *f) { return f->line_height - f->base_line; }

typedef enum { A_CENTRO, A_IZQ, A_DER } anc_t;
/* Texto con las mismas coordenadas que el SVG: x según el anclaje, y = línea base. */
static lv_obj_t *txt(lv_obj_t *p, int px, uint32_t col, int x, int yb, anc_t a, const char *s)
{
    const lv_font_t *f = F(px);
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(col), 0);
    int w = 440, left = a == A_CENTRO ? x - w / 2 : (a == A_IZQ ? x : x - w);
    lv_obj_set_size(l, w, f->line_height);
    lv_obj_set_pos(l, left, yb - asc(f));
    lv_obj_set_style_text_align(l, a == A_CENTRO ? LV_TEXT_ALIGN_CENTER : (a == A_IZQ ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_RIGHT), 0);
    lv_label_set_text(l, s);
    return l;
}
static void set_col(lv_obj_t *l, uint32_t col) { lv_obj_set_style_text_color(l, C(col), 0); }
static void show(lv_obj_t *o, bool v) { if (v) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
static bool oculto(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

static lv_obj_t *capa(lv_obj_t *padre)
{
    lv_obj_t *o = lv_obj_create(padre);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, PANTALLA_RES, PANTALLA_RES);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}
/* Rectángulo decorativo: no recibe toques salvo que se le añada CLICKABLE. */
static lv_obj_t *rect(lv_obj_t *p, int x, int y, int w, int h, int r, uint32_t col)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, r, 0);
    lv_obj_set_style_bg_color(o, C(col), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}
static void recolor(lv_obj_t *o, uint32_t col) { lv_obj_set_style_bg_color(o, C(col), 0); }

/* Botón redondo con centro (x,y). Devuelve el objeto; los iconos son hijos. cb NULL = lo gestiona el que llama. */
static lv_obj_t *circ(lv_obj_t *p, int x, int y, int r, uint32_t col, lv_event_cb_t cb, void *u)
{
    lv_obj_t *b = rect(p, x - r, y - r, 2 * r, 2 * r, LV_RADIUS_CIRCLE, col);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, lv_color_lighten(C(col), 40), LV_STATE_PRESSED);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, u);
    return b;
}
static lv_obj_t *icono(lv_obj_t *b, const char *sym, const lv_font_t *f, uint32_t col)
{
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(col), 0);
    lv_label_set_text(l, sym);
    lv_obj_center(l);
    return l;
}
/* Un toque = un paso; manteniendo pulsado repite (400 ms de espera y luego cada 100 ms). */
static void repetible(lv_obj_t *b, lv_event_cb_t cb, intptr_t paso)
{
    lv_obj_add_event_cb(b, cb, LV_EVENT_SHORT_CLICKED, (void *)paso);
    lv_obj_add_event_cb(b, cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)paso);
}

/* Interruptor de varias posiciones (Auto | Ropa, etc.) */
typedef struct {
    lv_obj_t *base, *thumb, *lab[3];
    int n, x0, w;
    void (*cb)(int);
} seg_t;
static void seg_ev(lv_event_t *e)
{
    seg_t *s = lv_event_get_user_data(e);
    lv_point_t p; lv_indev_get_point(lv_indev_get_act(), &p);
    int i = (p.x - s->x0) * s->n / s->w;
    if (i < 0) i = 0;
    if (i >= s->n) i = s->n - 1;
    s->cb(i);
}
static void seg_crear(seg_t *s, lv_obj_t *p, int cx, int y, int w, int n, const char *const *op, void (*cb)(int))
{
    s->n = n; s->w = w; s->x0 = cx - w / 2; s->cb = cb;
    s->base = rect(p, s->x0, y, w, 30, 15, H_BASE);
    s->thumb = rect(p, s->x0, y, w / n, 30, 15, 0x2ec4b6);
    for (int i = 0; i < n; i++) s->lab[i] = txt(p, 15, 0xffffff, s->x0 + w / n * i + w / n / 2, y + 20, A_CENTRO, op[i]);
    lv_obj_add_flag(s->base, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s->base, seg_ev, LV_EVENT_CLICKED, s);
}
static void seg_poner(seg_t *s, int sel, uint32_t col)
{
    lv_obj_set_x(s->thumb, s->x0 + s->w / s->n * sel);
    recolor(s->thumb, col);
}
static void seg_mover(seg_t *s, int y)
{
    lv_obj_set_y(s->base, y); lv_obj_set_y(s->thumb, y);
    for (int i = 0; i < s->n; i++) lv_obj_set_y(s->lab[i], y + 20 - asc(F(13)));
}

/* ---------- contenedores de pantalla ---------- */
static lv_obj_t *scr, *princ, *desesc, *reposo, *dyn, *bloq_capa, *bloq_aviso;

static void enviar_orden(void)
{
    t_cambio_local = lv_tick_get();
    enlace_set(L.power, L.target, L.fan, L.modo);
}

static void cfg_guardar_pronto(void) { cfg_sucio = true; cfg_t = lv_tick_get(); }
static void cfg_cargar(void)
{
    nvs_handle_t h;
    if (nvs_open("bigdry_ui", NVS_READONLY, &h) != ESP_OK) return;
    uint8_t v[3]; size_t n = sizeof v;
    if (nvs_get_blob(h, "cfg", v, &n) == ESP_OK && n == 3 && v[0] <= 1 && v[1] <= 1 && v[2] >= 10 && v[2] <= 100) {
        cfg.estilo = v[0]; cfg.tema = v[1]; cfg.brillo = v[2];
    }
    nvs_close(h);
}
static void cfg_guardar(void)
{
    nvs_handle_t h;
    if (nvs_open("bigdry_ui", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t v[3] = { cfg.estilo, cfg.tema, cfg.brillo };
    nvs_set_blob(h, "cfg", v, sizeof v);
    nvs_commit(h);
    nvs_close(h);
}

/* retroiluminación en % según el brillo elegido y el modo (la noche es más baja) */
static int brillo_pct(void)
{
    float f = (cfg.tema ? 0.6f : 1.0f) * (0.2f + 0.8f * cfg.brillo / 100.0f);
    return (int)(f * 100 + 0.5f);
}
static void poner_brillo(int p)
{
    if (p != brillo_aplicado) { brillo_aplicado = p; hw_brillo((uint8_t)p); }
}
static void despertar(void)
{
    lv_disp_trig_activity(NULL);
    pantalla_apagada = false;
    poner_brillo(brillo_pct());
}

/* =====================================================================================
 *  CUBITO DE HIELO 3D (lienzo con polígonos) — equivale a cuboHielo() del prototipo
 * ===================================================================================== */
#define CUBO_W 200
#define CUBO_H 190
static lv_obj_t *cubo_g, *cubo_p;     /* grande (pantalla de desescarche) y pequeño (pantalla normal) */

static lv_obj_t *cubo_crear(lv_obj_t *padre)
{
    void *buf = heap_caps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(CUBO_W, CUBO_H), MALLOC_CAP_SPIRAM);
    lv_obj_t *c = lv_canvas_create(padre);
    lv_canvas_set_buffer(c, buf, CUBO_W, CUBO_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
    return c;
}
static void cubo_pos(lv_obj_t *c, int cx, int cy) { lv_obj_set_pos(c, cx - CUBO_W / 2, cy - CUBO_H / 2); }

static void elipse(lv_obj_t *c, float cx, float cy, float rx, float ry, uint32_t col, lv_opa_t op)
{
    lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
    d.bg_color = C(col); d.bg_opa = op; d.radius = LV_RADIUS_CIRCLE; d.border_width = 0;
    lv_canvas_draw_rect(c, (lv_coord_t)(cx - rx), (lv_coord_t)(cy - ry), (lv_coord_t)(2 * rx), (lv_coord_t)(2 * ry), &d);
}

typedef struct { float z; int f; uint32_t col; } cara_t;

static void cubo_dibujar(lv_obj_t *c, float r, uint32_t ms)
{
    static const float V[8][3] = { {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1} };
    static const struct { int v[4]; float n[3]; } CARAS[6] = {
        {{0,1,2,3},{0,0,-1}}, {{5,4,7,6},{0,0,1}}, {{4,0,3,7},{-1,0,0}},
        {{1,5,6,2},{1,0,0}},  {{4,5,1,0},{0,-1,0}}, {{3,2,6,7},{0,1,0}} };
    const float Lz[3] = { -.4f, -.75f, .55f }, ln = sqrtf(.16f + .5625f + .3025f), pit = 24.0f * 3.14159265f / 180.0f;
    const float cx = CUBO_W / 2, cy = CUBO_H / 2;
    float t = (float)ms, th = t / 3600.0f * 6.2831853f, cs = cosf(th), sn = sinf(th);
    float alto = .82f + .18f * (.5f + .5f * cosf(t / 2400.0f));       /* se derrite y se recupera */
    float s = r * .5f, base = cy + r * .46f;
    float cp = cosf(pit), sp = sinf(pit);

    lv_canvas_fill_bg(c, lv_color_black(), LV_OPA_TRANSP);
    float ch = 1 + .12f * sinf(t / 900.0f);                           /* charco que crece y se encoge */
    elipse(c, cx, base + r * .12f, r * .78f * ch, r * .16f * ch, 0x5aa9e0, LV_OPA_50);
    elipse(c, cx, base + r * .10f, r * .50f * ch, r * .09f * ch, 0xbfe6ff, LV_OPA_30);

    float px[8], py[8], pz[8];
    for (int i = 0; i < 8; i++) {
        float x = V[i][0], y = V[i][1] * alto, z = V[i][2];
        float x1 = x * cs + z * sn, z1 = -x * sn + z * cs;
        float y2 = y * cp - z1 * sp, z2 = y * sp + z1 * cp;
        px[i] = cx + x1 * s; py[i] = base - s * alto * .95f + y2 * s; pz[i] = z2;
    }
    cara_t vis[6]; int nv = 0;
    for (int k = 0; k < 6; k++) {
        float x = CARAS[k].n[0], y = CARAS[k].n[1] * alto, z = CARAS[k].n[2];
        float x1 = x * cs + z * sn, z1 = -x * sn + z * cs;
        float ny = y * cp - z1 * sp, nz = y * sp + z1 * cp;
        if (nz <= 0) continue;                                          /* cara que mira al espectador */
        float sh = (x1 * Lz[0] + ny * Lz[1] + nz * Lz[2]) / ln; if (sh < 0) sh = 0;
        float br = .5f + .5f * sh;
        vis[nv].col = ((uint32_t)(150 + 105 * br) << 16) | ((uint32_t)(200 + 55 * br) << 8) | 255;
        vis[nv].z = pz[CARAS[k].v[0]] + pz[CARAS[k].v[1]] + pz[CARAS[k].v[2]] + pz[CARAS[k].v[3]];
        vis[nv].f = k; nv++;
    }
    for (int i = 0; i < nv; i++) for (int j = i + 1; j < nv; j++)       /* de atrás hacia delante */
        if (vis[j].z < vis[i].z) { cara_t tmp = vis[i]; vis[i] = vis[j]; vis[j] = tmp; }
    lv_draw_rect_dsc_t rd; lv_draw_rect_dsc_init(&rd);
    rd.bg_opa = 237; rd.border_width = 0;
    lv_draw_line_dsc_t ld; lv_draw_line_dsc_init(&ld);
    ld.color = C(0xf4fbff); ld.width = 2; ld.round_start = ld.round_end = 1;
    for (int i = 0; i < nv; i++) {
        lv_point_t pts[5];
        for (int k = 0; k < 4; k++) { int v = CARAS[vis[i].f].v[k]; pts[k].x = (lv_coord_t)px[v]; pts[k].y = (lv_coord_t)py[v]; }
        pts[4] = pts[0];
        rd.bg_color = C(vis[i].col);
        lv_canvas_draw_polygon(c, pts, 4, &rd);
        lv_canvas_draw_line(c, pts, 5, &ld);
    }
    /* gotas que caen y se reciclan */
    for (int i = 0; i < 3; i++) {
        float f = fmodf(t / 1500.0f + i / 3.0f, 1.0f);
        float y0 = base + s * .15f, y1 = base + r * .13f, y = y0 + (y1 - y0) * f * f;
        float o = f < .1f ? f * 10 : (f > .85f ? (1 - f) / .15f : 1);
        elipse(c, cx + (i - 1) * r * .42f, y, r * .06f + 1, r * .09f + 1, 0x7cc4f2, (lv_opa_t)(255 * o));
    }
    lv_obj_invalidate(c);
}

/* =====================================================================================
 *  PANTALLA PRINCIPAL (Aro y Vaso de agua)
 * ===================================================================================== */
#define R_ARO 212
#define AG_BANDA_H 26
static lv_obj_t *arc, *l30, *l80, *ic_wifi, *ic_zb, *ic_cal, *ic_bt;
static void ev_cal(lv_event_t *e);
static lv_obj_t *l_estado_a, *barra_bg, *barra_f, *l_nivel_a, *l_hum_a, *l_pct_a, *l_temp_a, *l_obj_a, *l_hd_a;
static lv_obj_t *l_estado_v, *l_temp_v, *l_hum_v, *l_pct_v, *l_hum_txt_v, *l_obj_v, *l_dot_v, *l_dep_v, *l_hd_v;
static lv_obj_t *ag_cuerpo[2], *ag_banda[2];
static lv_obj_t *b_power, *b_fan, *l_fan, *b_aj, *ic_power, *ic_aj, *fan_cv;
static seg_t sel_modo;

static void ev_arc(lv_event_t *e)
{
    if (L.modo) return;
    L.target = (uint8_t)lv_arc_get_value(arc);
    enviar_orden();
}
static void ev_power(lv_event_t *e) { L.power = !L.power; enviar_orden(); }
static void ev_fan(lv_event_t *e)   { if (L.modo) return; L.fan = !L.fan; enviar_orden(); }
static void cb_modo(int i) { L.modo = (uint8_t)i; enviar_orden(); }
static void ir(pant_t p);
static void ev_ajustes(lv_event_t *e) { ir(P_AJUSTES); }

static void fan_icono(uint32_t ic, uint32_t fondo)
{
    lv_canvas_fill_bg(fan_cv, lv_color_black(), LV_OPA_TRANSP);
    lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d); d.bg_color = C(ic); d.bg_opa = LV_OPA_COVER; d.border_width = 0;
    for (int k = 0; k < 3; k++) {
        float a = k * 120.0f * 3.14159265f / 180.0f, ca = cosf(a), sa = sinf(a);
        lv_point_t p[12];
        for (int i = 0; i < 12; i++) {
            float u = i * 6.2831853f / 12;
            float ex = 6 * cosf(u), ey = -10 + 11 * sinf(u);              /* elipse centrada a 10 px del eje */
            p[i].x = (lv_coord_t)(22 + ex * ca - ey * sa);
            p[i].y = (lv_coord_t)(22 + ex * sa + ey * ca);
        }
        lv_canvas_draw_polygon(fan_cv, p, 12, &d);
    }
    lv_draw_rect_dsc_t c; lv_draw_rect_dsc_init(&c); c.bg_color = C(fondo); c.bg_opa = LV_OPA_COVER; c.radius = LV_RADIUS_CIRCLE; c.border_width = 0;
    lv_canvas_draw_rect(fan_cv, 18, 18, 8, 8, &c);
    lv_obj_invalidate(fan_cv);
}

static void crear_principal(void)
{
    princ = capa(scr);
    /* Vaso: el agua va por detrás de todo */
    for (int i = 0; i < 2; i++) {
        ag_cuerpo[i] = rect(princ, 0, 480, 480, 10, 0, 0x3a9fe0);
        void *buf = heap_caps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(480, AG_BANDA_H), MALLOC_CAP_SPIRAM);
        ag_banda[i] = lv_canvas_create(princ);
        lv_canvas_set_buffer(ag_banda[i], buf, 480, AG_BANDA_H, LV_IMG_CF_TRUE_COLOR_ALPHA);
        lv_obj_clear_flag(ag_banda[i], LV_OBJ_FLAG_CLICKABLE);
    }

    arc = lv_arc_create(princ);
    lv_obj_set_size(arc, 2 * R_ARO + 22, 2 * R_ARO + 22);
    lv_obj_center(arc);
    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 30, 80);
    lv_arc_set_value(arc, L.target);
    lv_obj_set_style_arc_width(arc, 22, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 22, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, C(H_BASE), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(arc, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(arc, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 8, LV_PART_KNOB);
    lv_obj_set_style_border_width(arc, 5, LV_PART_KNOB);
    lv_obj_add_event_cb(arc, ev_arc, LV_EVENT_VALUE_CHANGED, NULL);

    float a0 = 135 * 3.14159265f / 180, a1 = 405 * 3.14159265f / 180;
    int rr = R_ARO - 38;
    l30 = txt(princ, 16, 0x6b7078, CX + (int)(rr * cosf(a0)), CY + (int)(rr * sinf(a0)) + 5, A_CENTRO, "30");
    l80 = txt(princ, 16, 0x6b7078, CX + (int)(rr * cosf(a1)), CY + (int)(rr * sinf(a1)) + 5, A_CENTRO, "80");

    /* calendario pequeño (programación activa): tocarlo enseña el texto 4 s */
    ic_cal = lv_obj_create(princ);
    lv_obj_remove_style_all(ic_cal);
    lv_obj_set_size(ic_cal, 44, 36);
    lv_obj_clear_flag(ic_cal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ic_cal, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(ic_cal, ev_cal, LV_EVENT_CLICKED, NULL);
    {
        lv_obj_t *c = lv_obj_create(ic_cal);
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, 16, 15); lv_obj_set_pos(c, 14, 12);
        lv_obj_set_style_radius(c, 3, 0); lv_obj_set_style_border_width(c, 2, 0);
        lv_obj_set_style_border_color(c, C(0x2ec4b6), 0);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *l = rect(ic_cal, 14, 17, 16, 2, 0, 0x2ec4b6); lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *a = rect(ic_cal, 18, 9, 2, 5, 1, 0x2ec4b6);   lv_obj_clear_flag(a, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *b = rect(ic_cal, 26, 9, 2, 5, 1, 0x2ec4b6);   lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *d = rect(ic_cal, 21, 21, 3, 3, 1, 0x2ec4b6);  lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
    /* iconos de conexión junto a la hora: en gris sin conexión, en color con conexión */
    ic_wifi = lv_label_create(princ);
    lv_obj_set_style_text_font(ic_wifi, &lv_font_montserrat_20, 0);
    lv_label_set_text(ic_wifi, LV_SYMBOL_WIFI);
    lv_obj_set_width(ic_wifi, 34); lv_obj_set_style_text_align(ic_wifi, LV_TEXT_ALIGN_CENTER, 0);
    ic_bt = lv_label_create(princ);
    lv_obj_set_style_text_font(ic_bt, &lv_font_montserrat_20, 0);
    lv_label_set_text(ic_bt, LV_SYMBOL_BLUETOOTH);
    lv_obj_set_width(ic_bt, 34); lv_obj_set_style_text_align(ic_bt, LV_TEXT_ALIGN_CENTER, 0);
    ic_zb = lv_img_create(princ);
    lv_img_set_src(ic_zb, &ICONO_ZIGBEE);
    lv_obj_set_style_img_recolor_opa(ic_zb, LV_OPA_COVER, 0);

    /* --- estilo Aro --- */
    l_estado_a = txt(princ, 22, 0x35c26b, CX, 120, A_CENTRO, "");
    barra_bg = rect(princ, CX - 60, 134, 120, 10, 5, H_BASE);
    barra_f = rect(princ, CX - 60, 134, 120, 10, 5, 0x3a9fe0);
    l_nivel_a = txt(princ, 15, H_TENUE, CX, 161, A_CENTRO, "");
    l_hum_a = txt(princ, 112, 0xffffff, CX - 10, 262, A_CENTRO, "--");
    l_pct_a = txt(princ, 40, H_TENUE, CX + 86, 230, A_IZQ, "%");
    l_temp_a = txt(princ, 26, H_TENUE, CX, 302, A_CENTRO, "");
    l_obj_a = txt(princ, 20, 0xc5c9d0, CX, 332, A_CENTRO, "");
    l_hd_a = txt(princ, 28, 0xe8eaee, CX, 302, A_CENTRO, "");     /* «N %  ·  T °C» durante el desescarche */

    /* --- estilo Vaso --- */
    l_estado_v = txt(princ, 22, 0x35c26b, CX, 112, A_CENTRO, "");
    l_temp_v = txt(princ, 17, H_TENUE, CX, 138, A_CENTRO, "");
    l_hum_v = txt(princ, 128, 0xffffff, CX - 12, 250, A_CENTRO, "--");
    l_pct_v = txt(princ, 38, 0xffffff, CX + 92, 188, A_IZQ, "%");
    l_hum_txt_v = txt(princ, 16, H_TENUE, CX, 282, A_CENTRO, "HUMEDAD");
    lv_obj_set_style_text_letter_space(l_hum_txt_v, 3, 0);
    l_hd_v = txt(princ, 30, 0xffffff, CX, 284, A_CENTRO, "");
    l_obj_v = txt(princ, 19, 0xffffff, CX - 8, 316, A_DER, "");
    l_dot_v = txt(princ, 19, H_TENUE, CX, 316, A_CENTRO, "·");
    l_dep_v = txt(princ, 19, H_TENUE, CX + 8, 316, A_IZQ, "");

    static const char *const op[2] = { "Auto", "Ropa" };
    seg_crear(&sel_modo, princ, CX, 342, 144, 2, op, cb_modo);

    cubo_p = cubo_crear(princ);
    cubo_pos(cubo_p, CX, 218);

    b_power = circ(princ, CX - 92, 412, 34, 0x35c26b, ev_power, NULL);
    ic_power = icono(b_power, LV_SYMBOL_POWER, &lv_font_montserrat_28, 0xffffff);
    b_fan = circ(princ, CX, 430, 34, 0x2ec4b6, ev_fan, NULL);
    {
        void *buf = heap_caps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_ALPHA(44, 44), MALLOC_CAP_SPIRAM);
        fan_cv = lv_canvas_create(b_fan);
        lv_canvas_set_buffer(fan_cv, buf, 44, 44, LV_IMG_CF_TRUE_COLOR_ALPHA);
        lv_obj_align(fan_cv, LV_ALIGN_TOP_MID, 0, 4);
        lv_obj_clear_flag(fan_cv, LV_OBJ_FLAG_CLICKABLE);
        l_fan = lv_label_create(b_fan);
        lv_obj_set_style_text_font(l_fan, F(12), 0);
        lv_obj_align(l_fan, LV_ALIGN_BOTTOM_MID, 0, -6);
    }
    b_aj = circ(princ, CX + 92, 412, 34, H_BOTON, ev_ajustes, NULL);
    ic_aj = icono(b_aj, LV_SYMBOL_SETTINGS, &lv_font_montserrat_28, 0xffffff);
}

/* ---- textos de aviso de programación ---- */
static bool usado(int i) { return progs[i].dias & 0x7F; }
static bool hay_programa(void)
{
    for (int i = 0; i < BD_PROG_N; i++) if (progs[i].on && usado(i)) return true;
    return false;
}
static void hm_txt(char *o, int m) { sprintf(o, "%02d:%02d", (m / 60) % 24, m % 60); }
static void ev_cal(lv_event_t *e) { (void)e; ir(P_PROGRES); }
static void prog_aviso(char *out, size_t n)
{
    out[0] = 0;
    if (!hay_programa()) return;
    if (!hora_ok) { snprintf(out, n, "Programación sin hora"); return; }
    int w = hora_semana(), cur = bd_prog_en(progs, BD_PROG_N, w), t = 1;
    while (t <= 10080 && bd_prog_en(progs, BD_PROG_N, w + t) == cur) t++;
    if (t > 10080) { if (cur >= 0) snprintf(out, n, "Programado · siempre"); return; }
    int w2 = (w + t) % 10080, d0 = w / 1440, d2 = w2 / 1440;
    char h[8];
    hm_txt(h, w2 % 1440);
    const char *acc = cur >= 0 ? "Apaga" : "Enciende";
    if (d2 == d0) snprintf(out, n, "%s a las %s", acc, h);
    else if (d2 == (d0 + 1) % 7) snprintf(out, n, "%s mañana %s", acc, h);
    else snprintf(out, n, "%s %s %s", acc, ABR[d2], h);
}
static void reloj_txt(char *o)
{
    if (!hora_ok) { strcpy(o, "--:--"); return; }
    hm_txt(o, hora_semana() % 1440);
}

static uint32_t color_estado(int est, const pal_t *p)
{
    switch (est) {
        case 0: return 0x6b7078;
        case 1: return p->idle;
        case 2: return H_AMBAR;
        case 3: return p->cool;
        case 4: return H_DESESC;
        default: return H_ROJO;
    }
}
static const char *texto_fallo(uint8_t f)
{
    if (f & BD_F_SENSOR) return "Fallo del sensor";
    if (f & BD_F_HOT)    return "Temperatura alta";
    if (f & BD_F_COLD)   return "Temperatura baja";
    if (f & BD_F_TANK)   return "Depósito lleno";
    return "Fallo";
}

static uint32_t color_nivel(int niv) { return niv >= 90 ? H_ROJO : niv >= 70 ? H_AMBAR : pal()->agua; }

static void actualizar_principal(const enlace_estado_t *e, bool en_desesc)
{
    const bd_state_t *s = &e->st;
    const pal_t *p = pal();
    bool vaso = cfg.estilo == 1, sinPlaca = est_ef == 7, apagado = est_ef == 0 || !L.power;
    int rh = (s->rh_x10 + 5) / 10;
    bool hayN = e->viva && s->nivel <= 100;
    int niv = hayN ? s->nivel : 0;
    uint32_t colN = color_nivel(niv);
    uint32_t col = color_estado(est_ef, pal_tema());
    char b[64], b2[64];

    static const char *const nombres[] = { "Apagado", "Humedad alcanzada", "Espera de seguridad", "Deshumidificando", "Desescarche", "Depósito lleno" };
    const char *texto = est_ef == 7 ? "Sin conexión con la placa" : est_ef == 6 ? texto_fallo(s->faults) : nombres[est_ef];
    if (est_ef == 7) col = H_ROJO;
    else if (apagado) col = 0x8a909a;                                    /* apagado: texto gris */
    if (est_ef == 2) { snprintf(b, sizeof b, "%s · %u s", texto, s->wait_s); texto = b; }

    /* aro: color del indicador y del pomo */
    int objEf = L.modo ? 35 : L.target;
    uint32_t colAro;
    if (vaso) colAro = apagado ? H_GRIS_ARO : (L.modo ? H_MORADO : (est_ef >= 5 && est_ef <= 6 ? H_ROJO : p->cool));
    else      colAro = apagado ? H_GRIS_ARO : (L.modo ? H_MORADO : col);
    lv_arc_set_value(arc, objEf);
    lv_obj_set_style_arc_color(arc, C(colAro), LV_PART_INDICATOR);
    lv_obj_set_style_border_color(arc, C(colAro), LV_PART_KNOB);
    lv_obj_set_style_bg_color(arc, L.modo ? C(H_BASE) : lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, L.modo ? 3 : 8, LV_PART_KNOB);
    if (L.modo || en_desesc) lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE); else lv_obj_add_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    set_col(l30, vaso ? H_TENUE : 0x6b7078); set_col(l80, vaso ? H_TENUE : 0x6b7078);

    /* Fila centrada de iconos: solo salen los que están activos (calendario con programas, WiFi, Zigbee y Bluetooth
     * conectados). Sin conexión no se dibuja nada; «conectando» o «fallo» se ven en Ajustes. */
    bool bt_ok = false;                                   /* Bluetooth: aún sin función en el firmware */
    bool v_cal = hay_programa(), v_wifi = e->wifi.estado == BD_WIFI_CONECTADO, v_zb = e->pair == 2;
    lv_obj_t *fila[4]; int n = 0;
    if (v_cal) fila[n++] = ic_cal;
    if (v_wifi) fila[n++] = ic_wifi;
    if (v_zb) fila[n++] = ic_zb;
    if (bt_ok) fila[n++] = ic_bt;
    show(ic_cal, v_cal); show(ic_wifi, v_wifi); show(ic_zb, v_zb); show(ic_bt, bt_ok);
    lv_obj_set_style_text_color(ic_wifi, C(p->cool), 0);
    lv_obj_set_style_text_color(ic_bt, C(p->cool), 0);
    lv_obj_set_style_img_recolor(ic_zb, C(p->cool), 0);
    int yr = vaso ? 70 : 84;
    for (int i = 0; i < n; i++) {
        int x = CX + (int)((i - (n - 1) / 2.0f) * 34);
        if (fila[i] == ic_cal) lv_obj_set_pos(ic_cal, x - 22, yr - 18);
        else if (fila[i] == ic_zb) lv_obj_set_pos(ic_zb, x - 7, yr - 7);
        else lv_obj_set_pos(fila[i], x - 17, yr - 12);
    }

    show(cubo_p, en_desesc);                              /* durante el desescarche: cubito pequeño */
    cubo_pos(cubo_p, CX, vaso ? 200 : 218);

    /* ---- Aro / Vaso: cada estilo muestra lo suyo ---- */
    lv_obj_t *aro[] = { l_estado_a, barra_bg, barra_f, l_nivel_a, l_hum_a, l_pct_a, l_temp_a, l_obj_a, l_hd_a };
    lv_obj_t *vas[] = { l_estado_v, l_temp_v, l_hum_v, l_pct_v, l_hum_txt_v, l_hd_v, l_obj_v, l_dot_v, l_dep_v };
    for (size_t i = 0; i < sizeof aro / sizeof *aro; i++) show(aro[i], !vaso);
    for (size_t i = 0; i < sizeof vas / sizeof *vas; i++) show(vas[i], vaso);
    for (int i = 0; i < 2; i++) { show(ag_cuerpo[i], vaso && hayN && niv > 0); show(ag_banda[i], vaso && hayN && niv > 0); }

    if (!vaso) {
        lv_label_set_text(l_estado_a, texto); set_col(l_estado_a, col);
        show(barra_bg, hayN); show(barra_f, hayN); show(l_nivel_a, hayN);
        if (hayN) {
            int w = 120 * niv / 100;
            lv_obj_set_width(barra_f, niv > 0 ? (w < 10 ? 10 : w) : 1);
            recolor(barra_f, colN);
            if (niv >= 90) snprintf(b2, sizeof b2, "Depósito casi lleno"); else snprintf(b2, sizeof b2, "Depósito %d %%", niv);
            lv_label_set_text(l_nivel_a, b2); set_col(l_nivel_a, niv >= 70 ? colN : H_TENUE);
        }
        show(l_hum_a, !en_desesc); show(l_pct_a, !en_desesc && !sinPlaca); show(l_temp_a, !en_desesc); show(l_hd_a, en_desesc);
        if (sinPlaca) { lv_label_set_text(l_hum_a, "--"); set_col(l_hum_a, 0x6b7078); }
        else { snprintf(b2, sizeof b2, "%d", rh); lv_label_set_text(l_hum_a, b2); set_col(l_hum_a, 0xffffff); }
        if (sinPlaca) lv_label_set_text(l_temp_a, "");
        else { snprintf(b2, sizeof b2, "%d,%d °C", s->temp_x10 / 10, abs(s->temp_x10) % 10); lv_label_set_text(l_temp_a, b2); }
        snprintf(b2, sizeof b2, "%d %%  ·  %d,%d °C", rh, s->temp_x10 / 10, abs(s->temp_x10) % 10); lv_label_set_text(l_hd_a, b2);
        if (L.modo) { lv_label_set_text(l_obj_a, "Secado de ropa · 35 %"); set_col(l_obj_a, H_MORADO); }
        else { snprintf(b2, sizeof b2, "Objetivo %d %%", L.target); lv_label_set_text(l_obj_a, b2); set_col(l_obj_a, 0xc5c9d0); }
        seg_mover(&sel_modo, 342);
    } else {
        lv_label_set_text(l_estado_v, texto); set_col(l_estado_v, col);
        if (sinPlaca) lv_label_set_text(l_temp_v, "");
        else { snprintf(b2, sizeof b2, "%d,%d °C", s->temp_x10 / 10, abs(s->temp_x10) % 10); lv_label_set_text(l_temp_v, b2); }
        show(l_hum_v, !en_desesc); show(l_pct_v, !en_desesc && !sinPlaca); show(l_hum_txt_v, !en_desesc && !sinPlaca); show(l_hd_v, en_desesc);
        if (sinPlaca) { lv_label_set_text(l_hum_v, "--"); set_col(l_hum_v, H_TENUE); }
        else { snprintf(b2, sizeof b2, "%d", rh); lv_label_set_text(l_hum_v, b2); set_col(l_hum_v, 0xffffff); }
        snprintf(b2, sizeof b2, "%d %%  HUMEDAD", rh); lv_label_set_text(l_hd_v, b2);
        if (L.modo) { lv_label_set_text(l_obj_v, "Ropa · 35 %"); set_col(l_obj_v, H_MORADO); }
        else { snprintf(b2, sizeof b2, "Objetivo %d %%", L.target); lv_label_set_text(l_obj_v, b2); set_col(l_obj_v, 0xffffff); }
        if (hayN) { snprintf(b2, sizeof b2, "Depósito %d %%", niv); set_col(l_dep_v, niv >= 70 ? colN : 0xe8eaee); }
        else { snprintf(b2, sizeof b2, "Sin sensor"); set_col(l_dep_v, H_TENUE); }
        lv_label_set_text(l_dep_v, b2);
        seg_mover(&sel_modo, 346);
        for (int i = 0; i < 2; i++) { recolor(ag_cuerpo[i], colN); lv_obj_set_style_bg_opa(ag_cuerpo[i], i ? 173 : 102, 0); }
    }
    seg_poner(&sel_modo, L.modo, L.modo ? H_MORADO : p->autoc);

    /* botones */
    uint32_t cp = apagado ? H_GRIS_ARO : (L.power ? p->on : H_GRIS_ARO);
    recolor(b_power, cp); set_col(ic_power, cp == 0xe8eaee ? 0x14171b : 0xffffff);
    bool alta = L.modo ? true : L.fan;
    uint32_t cf = alta ? p->fan : H_GRIS_ARO;
    recolor(b_fan, cf);
    lv_label_set_text(l_fan, alta ? "ALTA" : "BAJA");
    uint32_t icf = cf == 0xe8eaee ? 0x14171b : 0xffffff;
    set_col(l_fan, icf);
    static uint32_t fan_prev = 0xFFFFFFFF;
    uint32_t clave = (icf * 31u) ^ cf;
    if (fan_prev != clave) { fan_prev = clave; fan_icono(icf, cf); }
}

static void ola_dibujar(int i, float t, int y0, uint32_t col)
{
    float amp = i ? 6 : 8, k = i ? .032f : .021f, ph = i ? 1 - t / 520.0f : t / 700.0f;
    lv_obj_t *c = ag_banda[i];
    lv_draw_rect_dsc_t d; lv_draw_rect_dsc_init(&d);
    d.bg_color = C(col); d.bg_opa = i ? 173 : 102; d.border_width = 0;
    lv_canvas_fill_bg(c, lv_color_black(), LV_OPA_TRANSP);
    for (int x = 0; x < 480; x += 6) {
        int yw = AG_BANDA_H / 2 + (int)(amp * sinf(x * k + ph));
        lv_canvas_draw_rect(c, x, yw, 6, AG_BANDA_H - yw, &d);
    }
    int arriba = y0 - AG_BANDA_H / 2, cuerpo_y = y0 + AG_BANDA_H / 2;
    lv_obj_set_pos(c, 0, arriba);
    lv_obj_set_pos(ag_cuerpo[i], 0, cuerpo_y);
    lv_obj_set_height(ag_cuerpo[i], 480 - cuerpo_y > 0 ? 480 - cuerpo_y : 1);
    lv_obj_invalidate(c);
}

/* =====================================================================================
 *  PANTALLA DE DESESCARCHE: solo el cubito y la palabra
 * ===================================================================================== */
static void ev_desesc(lv_event_t *e) { ver_normal = true; ver_normal_t0 = lv_tick_get(); }
static void crear_desesc(void)
{
    desesc = capa(scr);
    lv_obj_set_style_bg_color(desesc, C(H_FONDO), 0);
    lv_obj_set_style_bg_opa(desesc, LV_OPA_COVER, 0);
    lv_obj_add_flag(desesc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(desesc, ev_desesc, LV_EVENT_CLICKED, NULL);
    cubo_g = cubo_crear(desesc);
    cubo_pos(cubo_g, CX, 206);
    lv_obj_t *t = txt(desesc, 38, H_DESESC, CX, 360, A_CENTRO, "Desescarche");
    lv_obj_set_style_text_letter_space(t, 1, 0);
}

/* =====================================================================================
 *  REPOSO: logo animado + barrido de luz + hora
 * ===================================================================================== */
static lv_obj_t *p_chip, *p_letra[LOGO_LETRAS_N], *banda_i, *banda_d, *r_hora, *r_fecha, *r_prog;
static uint32_t t_logo0;

static float rebote(float u)
{
    const float n = 7.5625f, d = 2.75f;
    if (u < 1 / d) return n * u * u;
    if (u < 2 / d) { u -= 1.5f / d;  return n * u * u + .75f; }
    if (u < 2.5f / d) { u -= 2.25f / d; return n * u * u + .9375f; }
    u -= 2.625f / d; return n * u * u + .984375f;
}
static const lv_img_dsc_t *chip_cara(float ang_rad)
{
    float c = cosf(ang_rad), a = acosf(c < 0 ? -c : c);
    int k = (int)(a / 1.5707963f * LOGO_CHIP_N);
    if (k >= LOGO_CHIP_N) k = LOGO_CHIP_N - 1;
    return LOGO_CHIP[k];
}
#define LOGO_DY 40      /* el logo sube estos píxeles para dejar sitio a la hora debajo */
static void logo_paso(void)
{
    float s = ((lv_tick_get() - t_logo0) % T_CICLO_LOGO_MS) / 1000.0f;
    float salida = s > 9.6f ? (1.0f - (s - 9.6f) / 0.8f) : 1.0f;
    if (salida < 0) salida = 0;
    lv_opa_t opa = (lv_opa_t)(255 * salida);
    float u = s / 2.0f; if (u > 1) u = 1;
    float ang = (1 - (1 - u) * (1 - u) * (1 - u)) * 4 * 3.14159265f;
    lv_img_set_src(p_chip, chip_cara(ang));
    lv_obj_set_style_opa(p_chip, s * 5 > 1 ? opa : (lv_opa_t)(opa * s * 5), 0);
    for (int i = 0; i < LOGO_LETRAS_N; i++) {
        float v = (s - (0.5f + i * 0.16f)) / 0.75f;
        if (v <= 0) { lv_obj_set_style_opa(p_letra[i], 0, 0); continue; }
        float vv = v > 1 ? 1 : v;
        lv_obj_set_y(p_letra[i], 240 - LOGO_H / 2 - LOGO_DY + (int)(-230 * (1 - rebote(vv))));
        float ap = v * 5 > 1 ? 1 : v * 5;
        lv_obj_set_style_opa(p_letra[i], (lv_opa_t)(opa * ap), 0);
    }
    float f = ((lv_tick_get() - t_logo0) % 10000) / 10000.0f;
    int x;
    if (f < 0.55f) {
        float q = f / 0.55f;
        float e = q < .5f ? 4 * q * q * q : 1 - powf(-2 * q + 2, 3) / 2;
        x = (int)(-300 + 780 * e);
    } else x = 480;
    lv_obj_set_x(banda_i, x);
    lv_obj_set_x(banda_d, x + 100);
}

static void ev_reposo(lv_event_t *e) { despertar(); }
static void crear_reposo(void)
{
    reposo = capa(scr);
    lv_obj_set_style_bg_color(reposo, lv_color_hex(0x0b1016), 0);
    lv_obj_set_style_bg_opa(reposo, LV_OPA_COVER, 0);
    lv_obj_add_flag(reposo, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(reposo, ev_reposo, LV_EVENT_PRESSED, NULL);

    const int x0 = 240 - LOGO_W / 2, y0 = 240 - LOGO_H / 2 - LOGO_DY;
    p_chip = lv_img_create(reposo);
    lv_obj_set_pos(p_chip, x0 + LOGO_CHIP_X, y0);
    lv_img_set_src(p_chip, LOGO_CHIP[0]);
    lv_obj_set_style_opa(p_chip, 0, 0);
    for (int i = 0; i < LOGO_LETRAS_N; i++) {
        p_letra[i] = lv_img_create(reposo);
        lv_img_set_src(p_letra[i], LOGO_LETRA[i]);
        lv_obj_set_pos(p_letra[i], x0 + LOGO_LETRA_X[i], y0);
        lv_obj_set_style_opa(p_letra[i], 0, 0);
    }
    lv_obj_t **mitad[2] = { &banda_i, &banda_d };
    for (int k = 0; k < 2; k++) {
        lv_obj_t *b = lv_obj_create(reposo);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, 100, PANTALLA_RES);
        lv_obj_set_y(b, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_30, 0);
        lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_bg_color(b, k == 0 ? lv_color_hex(0x0b1016) : lv_color_hex(0x3fd5e8), 0);
        lv_obj_set_style_bg_grad_color(b, k == 0 ? lv_color_hex(0x3fd5e8) : lv_color_hex(0x0b1016), 0);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
        *mitad[k] = b;
    }
    r_hora = txt(reposo, 58, 0x6d7683, CX, CY + 118, A_CENTRO, "--:--");
    lv_obj_set_style_text_letter_space(r_hora, 2, 0);
    r_fecha = txt(reposo, 17, 0x4a525e, CX, CY + 148, A_CENTRO, "");
    r_prog = txt(reposo, 13, 0x5c8f99, CX, CY + 174, A_CENTRO, "");
    txt(reposo, 15, 0x2f3947, CX, CY + 198, A_CENTRO, "toca para despertar");
}

static void mostrar_reposo(bool si)
{
    if (si == reposo_vis) return;
    reposo_vis = si;
    show(reposo, si);
    if (si) t_logo0 = lv_tick_get();
}

/* =====================================================================================
 *  MENÚS (se reconstruyen enteros al entrar; los contadores se actualizan sin reconstruir)
 * ===================================================================================== */
static void reconstruir(void);
static void reconstruir_cb(void *u) { reconstruir(); }
static void ir(pant_t p)
{
    pant = p;
    lv_async_call(reconstruir_cb, NULL);     /* no se destruye un botón dentro de su propio evento */
}

static void titulo(const char *s, int yb, int px) { txt(dyn, px, 0xffffff, CX, yb, A_CENTRO, s); }
static lv_obj_t *boton_rect(int x, int y, int w, int h, uint32_t col, const char *s, int px, lv_event_cb_t cb, void *u)
{
    lv_obj_t *b = rect(dyn, x, y, w, h, h / 2, col);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, lv_color_lighten(C(col), 40), LV_STATE_PRESSED);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, u);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, F(px), 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_label_set_text(l, s);
    lv_obj_center(l);
    return b;
}
static lv_obj_t *boton_sym(int x, int y, int r, uint32_t col, const char *sym, lv_event_cb_t cb, void *u)
{
    lv_obj_t *b = circ(dyn, x, y, r, col, cb, u);
    icono(b, sym, r > 22 ? &lv_font_montserrat_28 : &lv_font_montserrat_20, 0xffffff);
    return b;
}

/* ---- Brillo ---- */
static lv_obj_t *br_num, *br_barra, *br_rayos[8];
static lv_point_t br_pts[8][2];
static void brillo_refrescar(void)
{
    char b[16]; snprintf(b, sizeof b, "%d %%", cfg.brillo);
    lv_label_set_text(br_num, b);
    int w = 220 * (cfg.brillo - 10) / 90;
    lv_obj_set_width(br_barra, w < 12 ? 12 : w);
    for (int k = 0; k < 8; k++) {
        float a = k * 45 * 3.14159265f / 180, l1 = 22, l2 = 22 + (cfg.brillo / 100.0f) * 14;
        br_pts[k][0].x = (lv_coord_t)(CX + cosf(a) * l1); br_pts[k][0].y = (lv_coord_t)(150 + sinf(a) * l1);
        br_pts[k][1].x = (lv_coord_t)(CX + cosf(a) * l2); br_pts[k][1].y = (lv_coord_t)(150 + sinf(a) * l2);
        lv_line_set_points(br_rayos[k], br_pts[k], 2);
    }
}
static void ev_brillo_paso(lv_event_t *e)
{
    int v = cfg.brillo + (int)(intptr_t)lv_event_get_user_data(e);
    cfg.brillo = (uint8_t)(v < 10 ? 10 : v > 100 ? 100 : v);
    poner_brillo(brillo_pct()); brillo_refrescar(); cfg_guardar_pronto();
}
static void ev_volver_ajustes(lv_event_t *e) { ir(P_AJUSTES); }
static void build_brillo(void)
{
    titulo("Brillo", 84, 26);
    rect(dyn, CX - 14, 136, 28, 28, LV_RADIUS_CIRCLE, H_AMBAR);
    for (int k = 0; k < 8; k++) {
        br_rayos[k] = lv_line_create(dyn);
        lv_obj_set_style_line_color(br_rayos[k], C(H_AMBAR), 0);
        lv_obj_set_style_line_width(br_rayos[k], 3, 0);
        lv_obj_set_style_line_rounded(br_rayos[k], true, 0);
    }
    br_num = txt(dyn, 84, 0xffffff, CX, 262, A_CENTRO, "");
    rect(dyn, CX - 110, 296, 220, 12, 6, H_BASE);
    br_barra = rect(dyn, CX - 110, 296, 220, 12, 6, H_AMBAR);
    repetible(boton_sym(CX - 128, 262, 30, H_BOTON, LV_SYMBOL_MINUS, NULL, NULL), ev_brillo_paso, -5);
    repetible(boton_sym(CX + 128, 262, 30, H_BOTON, LV_SYMBOL_PLUS, NULL, NULL), ev_brillo_paso, 5);
    boton_sym(CX, 404, 28, H_BOTON, LV_SYMBOL_OK, ev_volver_ajustes, NULL);
    brillo_refrescar();
}

/* ---- Hora (a mano) ---- */
static uint16_t hora_tmp;
static lv_obj_t *hr_dia, *hr_h, *hr_m;
static void hora_refrescar(void)
{
    char b[8];
    lv_label_set_text(hr_dia, DIAS[hora_tmp / 1440]);
    sprintf(b, "%02d", hora_tmp % 1440 / 60); lv_label_set_text(hr_h, b);
    sprintf(b, "%02d", hora_tmp % 60); lv_label_set_text(hr_m, b);
}
static void ev_hora_dia(lv_event_t *e)
{
    hora_tmp = (uint16_t)((hora_tmp + (int)(intptr_t)lv_event_get_user_data(e) * 1440 + 10080) % 10080);
    hora_refrescar();
}
static void ev_hora_min(lv_event_t *e)
{
    int paso = (int)(intptr_t)lv_event_get_user_data(e), d0 = hora_tmp / 1440, m0 = ((hora_tmp % 1440) + paso + 1440) % 1440;
    hora_tmp = (uint16_t)(d0 * 1440 + m0);
    hora_refrescar();
}
static void ev_hora_ok(lv_event_t *e)
{
    hora_poner(hora_tmp, 0);
    hw_rtc_escribir(hora_tmp);                       /* si no hay pila, solo dura mientras haya corriente */
    enlace_time(hora_tmp, BD_HORA_MANUAL);
    ir(P_AJUSTES);
}
static void build_hora(void)
{
    hora_tmp = hora_ok ? (uint16_t)hora_semana() : 0;
    titulo("Ajustar hora", 76, 22);
    repetible(boton_sym(CX - 110, 116, 20, H_BOTON, LV_SYMBOL_LEFT, NULL, NULL), ev_hora_dia, -1);
    repetible(boton_sym(CX + 110, 116, 20, H_BOTON, LV_SYMBOL_RIGHT, NULL, NULL), ev_hora_dia, 1);
    hr_dia = txt(dyn, 24, 0xffffff, CX, 124, A_CENTRO, "");
    static const int pasos[4][3] = { { -72, 196, 60 }, { 72, 196, 1 }, { -72, 350, -60 }, { 72, 350, -1 } };
    for (int i = 0; i < 4; i++)
        repetible(boton_sym(CX + pasos[i][0], pasos[i][1], 30, H_BOTON, i < 2 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, NULL, NULL), ev_hora_min, pasos[i][2]);
    hr_h = txt(dyn, 72, 0xffffff, CX - 72, 290, A_CENTRO, "");
    txt(dyn, 60, H_TENUE, CX, 284, A_CENTRO, ":");
    hr_m = txt(dyn, 72, 0xffffff, CX + 72, 290, A_CENTRO, "");
    boton_sym(CX, 424, 26, H_BOTON, LV_SYMBOL_OK, ev_hora_ok, NULL);
    hora_refrescar();
}

/* ---- Ajustes ---- */
static void ev_pair(lv_event_t *e) { enlace_pair_start(); vinc = true; vinc_t0 = lv_tick_get(); ir(P_AJUSTES); }
static void ev_estilo(lv_event_t *e) { cfg.estilo = !cfg.estilo; cfg_guardar_pronto(); ir(P_AJUSTES); }
static void ev_tema(lv_event_t *e) { cfg.tema = !cfg.tema; cfg_guardar_pronto(); poner_brillo(brillo_pct()); ir(P_AJUSTES); }
static void ev_a_brillo(lv_event_t *e) { ir(P_BRILLO); }
static void ev_a_hora(lv_event_t *e) { ir(P_HORA); }
static void ev_a_prog(lv_event_t *e) { ir(P_PROG); }
static void ev_a_wifi(lv_event_t *e) { ir(P_WIFI); }
static void ev_bloquear(lv_event_t *e) { bloqueado = true; show(bloq_capa, true); ir(P_PRINC); }
static void ev_a_princ(lv_event_t *e) { ir(P_PRINC); }
static void build_ajustes(void)
{
    enlace_estado_t en; enlace_leer(&en);
    titulo("Ajustes", 62, 22);
    const char *tp = "Vincular Zigbee";
    uint32_t cp = H_BOTON; int px = 19;
    if (vinc || en.pair == 1) { tp = "Vinculando… acércalo al coordinador"; cp = 0x4a3f1a; px = 15; }
    else if (en.pair == 2) tp = "Zigbee vinculado";
    else if (en.pair == 3) tp = "No se pudo vincular";
    lv_obj_t *bp = boton_rect(90, 74, 300, 40, cp, tp, px, ev_pair, NULL);
    if (cp != H_BOTON) set_col(lv_obj_get_child(bp, 0), H_AMBAR);
    char b[64];
    snprintf(b, sizeof b, "Estilo: %s", cfg.estilo ? "Vaso de agua" : "Aro");        boton_rect(90, 124, 300, 32, H_BOTON, b, 17, ev_estilo, NULL);
    snprintf(b, sizeof b, "Modo: %s", cfg.tema ? "Noche" : "Día");                   boton_rect(90, 160, 300, 32, H_BOTON, b, 17, ev_tema, NULL);
    snprintf(b, sizeof b, "Brillo: %d %%", cfg.brillo);                               boton_rect(90, 196, 300, 32, H_BOTON, b, 17, ev_a_brillo, NULL);
    char h[8]; reloj_txt(h);
    snprintf(b, sizeof b, "Hora: %s", h);                                             boton_rect(90, 232, 300, 32, H_BOTON, b, 17, ev_a_hora, NULL);
    int nAct = 0; for (int i = 0; i < BD_PROG_N; i++) if (progs[i].on && usado(i)) nAct++;
    if (nAct) snprintf(b, sizeof b, "Programación: %d %s", nAct, nAct > 1 ? "activas" : "activa");
    else snprintf(b, sizeof b, "Programación: sin programas");
    boton_rect(90, 268, 300, 32, H_BOTON, b, 17, ev_a_prog, NULL);
    boton_rect(90, 304, 300, 32, H_BOTON, "Bloquear pantalla", 17, ev_bloquear, NULL);
    static const char *const WN[] = { "sin configurar", "conectando…", "conectado", "configurando", "sin conexión" };
    snprintf(b, sizeof b, "WiFi: %s", WN[en.wifi.estado <= BD_WIFI_FALLO ? en.wifi.estado : 0]);
    boton_rect(90, 340, 300, 32, H_BOTON, b, 17, ev_a_wifi, NULL);
    boton_sym(CX, 408, 26, H_BOTON, LV_SYMBOL_LEFT, ev_a_princ, NULL);
}

/* ---- Programación: lista ---- */
static const char *dias_txt(uint8_t d, char *o)
{
    int n = __builtin_popcount(d & 0x7F);
    if (n == 7) return "Todos";
    if (n == 0) return "Ningún día";
    if ((d & 0x7F) == 0x1F) return "L–V";
    if ((d & 0x7F) == 0x60) return "S–D";
    char *p = o;
    for (int i = 0; i < 7; i++) if (d >> i & 1) { if (p != o) *p++ = ' '; *p++ = LET[i]; }
    *p = 0;
    return o;
}
static void prog_enviar(int i) { enlace_prog_set((uint8_t)i, &progs[i]); }
static void ev_prog_abrir(lv_event_t *e) { prog_sel = (int)(intptr_t)lv_event_get_user_data(e); ir(P_PROGED); }
static void ev_prog_onoff(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    progs[i].on = !progs[i].on; prog_enviar(i); ir(P_PROG);
}
static void ev_prog_nuevo(lv_event_t *e)
{
    for (int i = 0; i < BD_PROG_N; i++) if (!usado(i)) {
        bd_prog_t n = { 1, 0x1F, 480, 1200, 50, 0, 1 };
        progs[i] = n; prog_enviar(i); prog_sel = i; ir(P_PROGED); return;
    }
}
static void build_prog(void)
{
    titulo("Programación", 76, 24);
    if (!hora_ok) txt(dyn, 13, H_AMBAR, CX, 100, A_CENTRO, "Sin hora: la programación no actúa");
    else txt(dyn, 13, 0x6b7078, CX, 100, A_CENTRO, "Dentro del horario, encendido · fuera, apagado");
    int fila = 0; bool libre = false;
    for (int i = 0; i < BD_PROG_N; i++) {
        if (!usado(i)) { libre = true; continue; }
        const bd_prog_t *q = &progs[i];
        int y = 114 + fila++ * 58;
        lv_obj_t *r = rect(dyn, 78, y, 324, 50, 14, H_BASE);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, ev_prog_abrir, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        char d[24], a[8], z[8], l2[64];
        txt(r, 19, q->on ? 0xffffff : 0x6b7078, 60, 21, A_IZQ, dias_txt(q->dias, d));
        hm_txt(a, q->ini); hm_txt(z, q->fin);
        if (q->modo) snprintf(l2, sizeof l2, "%s – %s  ·  Ropa", a, z);
        else snprintf(l2, sizeof l2, "%s – %s  ·  %d %%  ·  vent. %s", a, z, q->objetivo, q->fan ? "alta" : "baja");
        txt(r, 16, q->on ? 0xc5c9d0 : H_GRIS_ARO, 60, 40, A_IZQ, l2);
        lv_obj_t *sw = rect(dyn, 92, y + 14, 34, 22, 11, q->on ? pal_tema()->cool : H_GRIS_ARO);
        lv_obj_add_flag(sw, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(sw, ev_prog_onoff, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        rect(sw, q->on ? 15 : 3, 3, 16, 16, LV_RADIUS_CIRCLE, 0xffffff);
    }
    boton_sym(CX - 60, 420, 26, H_BOTON, LV_SYMBOL_LEFT, ev_volver_ajustes, NULL);
    if (libre) boton_sym(CX + 60, 420, 26, H_BOTON, LV_SYMBOL_PLUS, ev_prog_nuevo, NULL);
}

/* ---- Programación: editor ---- */
static lv_obj_t *ed_chip[7], *ed_chip_l[7], *ed_ini, *ed_fin, *ed_obj, *ed_ropa, *ed_menos, *ed_mas;
static seg_t ed_modo, ed_fan;
static void ed_refrescar(void)
{
    const bd_prog_t *q = &progs[prog_sel];
    char b[24];
    for (int i = 0; i < 7; i++) {
        bool on = q->dias >> i & 1;
        recolor(ed_chip[i], on ? pal_tema()->cool : H_BOTON);
        set_col(ed_chip_l[i], on ? 0x0b1016 : 0xffffff);
    }
    hm_txt(b, q->ini); lv_label_set_text(ed_ini, b);
    hm_txt(b, q->fin); lv_label_set_text(ed_fin, b);
    seg_poner(&ed_modo, q->modo, q->modo ? H_MORADO : pal_tema()->autoc);
    seg_poner(&ed_fan, q->modo ? 1 : q->fan, q->modo ? H_GRIS_ARO : pal_tema()->autoc);
    show(ed_ropa, q->modo); show(ed_obj, !q->modo); show(ed_menos, !q->modo); show(ed_mas, !q->modo);
    snprintf(b, sizeof b, "Objetivo %d %%", q->objetivo); lv_label_set_text(ed_obj, b);
}
static void prog_cambiado(void) { prog_enviar(prog_sel); ed_refrescar(); }
static void ev_ed_dia(lv_event_t *e) { progs[prog_sel].dias ^= (uint8_t)(1u << (int)(intptr_t)lv_event_get_user_data(e)); prog_cambiado(); }
static void ev_ed_hora(lv_event_t *e)
{
    int c = (int)(intptr_t)lv_event_get_user_data(e);           /* ±1 = desde, ±2 = hasta; el signo da la dirección */
    int sg = c > 0 ? 1 : -1; c = abs(c);
    uint16_t *v = c == 1 ? &progs[prog_sel].ini : &progs[prog_sel].fin;
    *v = (uint16_t)((*v + sg * 30 + 1440) % 1440);
    prog_cambiado();
}
static void ev_ed_obj(lv_event_t *e)
{
    bd_prog_t *q = &progs[prog_sel];
    int v = q->objetivo + (int)(intptr_t)lv_event_get_user_data(e);
    q->objetivo = (uint8_t)(v < 30 ? 30 : v > 80 ? 80 : v);
    prog_cambiado();
}
static void cb_ed_modo(int i) { progs[prog_sel].modo = (uint8_t)i; prog_cambiado(); }
static void cb_ed_fan(int i) { if (!progs[prog_sel].modo) { progs[prog_sel].fan = (uint8_t)i; prog_cambiado(); } }
static void ev_ed_borrar(lv_event_t *e)
{
    bd_prog_t v = { 0, 0, 480, 1200, 50, 0, 1 };
    progs[prog_sel] = v; prog_enviar(prog_sel); ir(P_PROG);
}
static void ev_ed_ok(lv_event_t *e)
{
    if (!usado(prog_sel)) progs[prog_sel].on = 0;       /* sin ningún día marcado el programa no existe */
    prog_enviar(prog_sel); ir(P_PROG);
}
static void build_proged(void)
{
    char b[24];
    snprintf(b, sizeof b, "Programa %d", prog_sel + 1);
    titulo(b, 68, 20);
    for (int i = 0; i < 7; i++) {
        int x = CX - 135 + i * 45;
        ed_chip[i] = circ(dyn, x, 106, 18, H_BOTON, ev_ed_dia, (void *)(intptr_t)i);
        char l[2] = { LET[i], 0 };
        ed_chip_l[i] = icono(ed_chip[i], l, F(17), 0xffffff);
    }
    static const char *const tit[2] = { "DESDE", "HASTA" };
    for (int k = 0; k < 2; k++) {
        int x = CX + (k ? 100 : -100);
        lv_obj_t *t = txt(dyn, 13, H_TENUE, x, 150, A_CENTRO, tit[k]);
        lv_obj_set_style_text_letter_space(t, 2, 0);
        int sg = k ? 2 : 1;
        repetible(boton_sym(x, 176, 17, H_BOTON, LV_SYMBOL_UP, NULL, NULL), ev_ed_hora, sg);
        repetible(boton_sym(x, 256, 17, H_BOTON, LV_SYMBOL_DOWN, NULL, NULL), ev_ed_hora, -sg);
        lv_obj_t *l = txt(dyn, 40, 0xffffff, x, 228, A_CENTRO, "");
        if (k) ed_fin = l; else ed_ini = l;
    }
    static const char *const m[2] = { "Auto", "Ropa" };
    static const char *const f[2] = { "Vent. baja", "Vent. alta" };
    seg_crear(&ed_modo, dyn, CX - 86, 290, 150, 2, m, cb_ed_modo);
    seg_crear(&ed_fan, dyn, CX + 86, 290, 150, 2, f, cb_ed_fan);
    ed_ropa = txt(dyn, 19, H_MORADO, CX, 352, A_CENTRO, "Secado de ropa · 35 % · vent. alta");
    ed_menos = boton_sym(CX - 118, 346, 16, H_BOTON, LV_SYMBOL_MINUS, NULL, NULL);
    repetible(ed_menos, ev_ed_obj, -1);
    ed_mas = boton_sym(CX + 118, 346, 16, H_BOTON, LV_SYMBOL_PLUS, NULL, NULL);
    repetible(ed_mas, ev_ed_obj, 1);
    ed_obj = txt(dyn, 20, 0xffffff, CX, 353, A_CENTRO, "");
    boton_sym(CX - 70, 424, 26, H_BOTON, LV_SYMBOL_OK, ev_ed_ok, NULL);
    boton_sym(CX + 70, 424, 26, 0xa33a3a, LV_SYMBOL_CLOSE, ev_ed_borrar, NULL);
    ed_refrescar();
}

/* ---- WiFi: estado y configuración desde el móvil ---- */
static bd_wifi_t wifi_vista;
static uint32_t wifi_t;
static void ev_wifi_cfg(lv_event_t *e) { enlace_wifi_cfg(); }
static void build_wifi(void)
{
    enlace_estado_t en; enlace_leer(&en);
    wifi_vista = en.wifi;
    const bd_wifi_t *w = &en.wifi;
    titulo("WiFi", 62, 22);
    char b[64];
    switch (w->estado) {
    case BD_WIFI_CONECTADO:
        txt(dyn, 22, 0x35c26b, CX, 116, A_CENTRO, "Conectado");
        snprintf(b, sizeof b, "%u.%u.%u.%u", w->ip[0], w->ip[1], w->ip[2], w->ip[3]);
        txt(dyn, 28, 0xffffff, CX, 170, A_CENTRO, b);
        txt(dyn, 15, H_TENUE, CX, 200, A_CENTRO, "Escribe esa dirección en el navegador");
        txt(dyn, 15, H_TENUE, CX, 220, A_CENTRO, "del móvil (misma red WiFi)");
        break;
    case BD_WIFI_AP: {
        char clave[9]; memcpy(clave, w->ap_clave, 8); clave[8] = 0;
        txt(dyn, 17, H_AMBAR, CX, 104, A_CENTRO, "Configura desde el móvil");
        txt(dyn, 15, H_TENUE, CX, 140, A_CENTRO, "1. Conecta el móvil a la red WiFi");
        snprintf(b, sizeof b, "BigDry-%04u", w->ap_n);
        txt(dyn, 26, 0xffffff, CX, 174, A_CENTRO, b);
        txt(dyn, 15, H_TENUE, CX, 204, A_CENTRO, "con la clave");
        txt(dyn, 30, H_AMBAR, CX, 242, A_CENTRO, clave);
        txt(dyn, 15, H_TENUE, CX, 274, A_CENTRO, "2. Abre en el navegador 192.168.4.1");
        txt(dyn, 13, 0x6b7078, CX, 298, A_CENTRO, "Se cierra sola a los 10 minutos");
        break; }
    case BD_WIFI_CONECTANDO:
        txt(dyn, 22, H_AMBAR, CX, 130, A_CENTRO, "Conectando…");
        break;
    case BD_WIFI_FALLO:
        txt(dyn, 22, H_ROJO, CX, 130, A_CENTRO, "No se puede conectar");
        txt(dyn, 15, H_TENUE, CX, 164, A_CENTRO, "Reintentando. Si cambiaste el router,");
        txt(dyn, 15, H_TENUE, CX, 184, A_CENTRO, "pulsa «Configurar».");
        break;
    default:
        txt(dyn, 20, H_TENUE, CX, 130, A_CENTRO, "Sin configurar");
        txt(dyn, 15, H_TENUE, CX, 164, A_CENTRO, "Pulsa «Configurar» para poner tu WiFi");
        txt(dyn, 15, H_TENUE, CX, 184, A_CENTRO, "desde el móvil.");
    }
    if (w->estado != BD_WIFI_AP) boton_rect(90, 330, 300, 40, H_BOTON, w->estado == BD_WIFI_CONECTADO ? "Cambiar WiFi" : "Configurar", 19, ev_wifi_cfg, NULL);
    boton_sym(CX, 408, 26, H_BOTON, LV_SYMBOL_LEFT, ev_volver_ajustes, NULL);
}

/* ---- Programación: resumen a pantalla completa (al tocar el calendario) ---- */
static void ev_progres_cerrar(lv_event_t *e) { ir(P_PRINC); }
static void build_progres(void)
{
    const pal_t *p = pal();
    lv_obj_t *cierre = lv_obj_create(dyn);                 /* toda la pantalla cierra al tocar */
    lv_obj_remove_style_all(cierre);
    lv_obj_set_size(cierre, 480, 480);
    lv_obj_add_flag(cierre, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(cierre, ev_progres_cerrar, LV_EVENT_CLICKED, NULL);
    titulo("Programación", 78 + 8, 24);
    char b[80];
    uint32_t col = p->cool;
    if (!hora_ok) { snprintf(b, sizeof b, "Sin hora: no actúa"); col = H_AMBAR; }
    else {
        int cur = bd_prog_en(progs, BD_PROG_N, hora_semana());
        if (cur >= 0) snprintf(b, sizeof b, "Ahora: encendido (programa %d)", cur + 1);
        else { snprintf(b, sizeof b, "Ahora: apagado por programación"); col = H_TENUE; }
    }
    txt(dyn, 19, col, CX, 116 + 6, A_CENTRO, b);
    prog_aviso(b, sizeof b);
    if (hora_ok && b[0]) {
        char c[96];
        if (b[0] == 'P') snprintf(c, sizeof c, "%s", b);                       /* «Programado · siempre» */
        else snprintf(c, sizeof c, "Próximo: %c%s", b[0] | 0x20, b + 1);      /* «Enciende…» → «Próximo: enciende…» */
        txt(dyn, 16, 0xc5c9d0, CX, 142 + 5, A_CENTRO, c);
    }
    rect(dyn, 98, 158, 284, 2, 0, 0x2a2d33);
    int k = 0;
    for (int i = 0; i < BD_PROG_N; i++) {
        if (!(progs[i].on && usado(i))) continue;
        char dd[16], l2[64], h1[8], h2[8];
        hm_txt(h1, progs[i].ini); hm_txt(h2, progs[i].fin);
        if (progs[i].fin == 1440) strcpy(h2, "24:00");
        if (progs[i].modo) snprintf(l2, sizeof l2, "%s – %s  ·  Ropa", h1, h2);
        else snprintf(l2, sizeof l2, "%s – %s  ·  %d %%  ·  vent. %s", h1, h2, progs[i].objetivo, progs[i].fan ? "alta" : "baja");
        txt(dyn, 18, 0xffffff, 112, 180 + k * 52 + 16, A_IZQ, dias_txt(progs[i].dias, dd));
        txt(dyn, 15, H_TENUE, 112, 180 + k * 52 + 38, A_IZQ, l2);
        k++;
    }
    if (!k) txt(dyn, 17, 0x6b7078, CX, 230, A_CENTRO, "No hay programas activos");
    txt(dyn, 13, 0x555a62, CX, 440, A_CENTRO, "Toca para cerrar");
}

static void reconstruir(void)
{
    lv_obj_clean(dyn);
    show(dyn, pant != P_PRINC);
    switch (pant) {
        case P_AJUSTES: build_ajustes(); break;
        case P_HORA:    build_hora(); break;
        case P_BRILLO:  build_brillo(); break;
        case P_PROG:    build_prog(); break;
        case P_PROGED:  build_proged(); break;
        case P_PROGRES: build_progres(); break;
        case P_WIFI:    build_wifi(); break;
        default: break;
    }
    lv_disp_trig_activity(NULL);
}

/* =====================================================================================
 *  BLOQUEO INFANTIL: manteniendo pulsado 5 s se desbloquea
 * ===================================================================================== */
static lv_obj_t *bq_arco, *bq_cuenta;
static uint32_t bq_t0;
static bool bq_pulsando;

static void bq_parar(void) { bq_pulsando = false; show(bloq_aviso, false); }
static void ev_bq(lv_event_t *e)
{
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED) {
        bool dormida = reposo_vis || pantalla_apagada;
        despertar();
        if (dormida) return;                                           /* el primer toque solo despierta */
        bq_pulsando = true; bq_t0 = lv_tick_get();
        lv_arc_set_value(bq_arco, 0); lv_label_set_text(bq_cuenta, "5");
        show(bloq_aviso, true);
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) bq_parar();
}
static void bq_paso(void)
{
    if (!bq_pulsando) return;
    lv_disp_trig_activity(NULL);
    uint32_t t = lv_tick_elaps(bq_t0);
    if (t >= T_DESBLOQUEO_MS) { bq_parar(); bloqueado = false; show(bloq_capa, false); return; }
    lv_arc_set_value(bq_arco, (int16_t)(100 * t / T_DESBLOQUEO_MS));
    char b[4]; snprintf(b, sizeof b, "%u", (unsigned)((T_DESBLOQUEO_MS - t + 999) / 1000));
    lv_label_set_text(bq_cuenta, b);
}
static void crear_bloqueo(void)
{
    bloq_capa = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(bloq_capa);
    lv_obj_set_size(bloq_capa, 480, 480);
    lv_obj_clear_flag(bloq_capa, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(bloq_capa, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(bloq_capa, ev_bq, LV_EVENT_ALL, NULL);
    /* candadito junto a la hora */
    rect(bloq_capa, CX - 62, 56, 14, 11, 2, 0xc5c9d0);
    lv_obj_t *asa = rect(bloq_capa, CX - 59, 49, 8, 9, 4, 0xc5c9d0);
    lv_obj_set_style_bg_opa(asa, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(asa, 2, 0); lv_obj_set_style_border_color(asa, C(0xc5c9d0), 0);

    bloq_aviso = rect(bloq_capa, 0, 0, 480, 480, 0, 0x0a0b0d);
    lv_obj_set_style_bg_opa(bloq_aviso, 237, 0);
    txt(bloq_aviso, 30, 0xffffff, CX, CY - 96, A_CENTRO, "PANTALLA BLOQUEADA");
    bq_arco = lv_arc_create(bloq_aviso);
    lv_obj_set_size(bq_arco, 136, 136);
    lv_obj_set_pos(bq_arco, CX - 68, CY + 6 - 68);
    lv_arc_set_rotation(bq_arco, 270);
    lv_arc_set_bg_angles(bq_arco, 0, 360);
    lv_arc_set_range(bq_arco, 0, 100);
    lv_obj_set_style_arc_width(bq_arco, 12, LV_PART_MAIN); lv_obj_set_style_arc_width(bq_arco, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(bq_arco, C(H_BASE), LV_PART_MAIN); lv_obj_set_style_arc_color(bq_arco, C(0x35c26b), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(bq_arco, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bq_arco, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_clear_flag(bq_arco, LV_OBJ_FLAG_CLICKABLE);
    bq_cuenta = txt(bloq_aviso, 64, 0x35c26b, CX, CY + 26, A_CENTRO, "5");
    txt(bloq_aviso, 22, H_AMBAR, CX, CY + 112, A_CENTRO, "Mantén pulsado 5 s");
    txt(bloq_aviso, 22, H_AMBAR, CX, CY + 140, A_CENTRO, "para desbloquear");
    show(bloq_aviso, false);
    show(bloq_capa, false);
}

/* =====================================================================================
 *  ACTUALIZACIÓN PERIÓDICA
 * ===================================================================================== */
static void actualizar(lv_timer_t *tm)
{
    enlace_estado_t e; enlace_leer(&e);
    const bd_state_t *s = &e.st;

    /* adoptar lo que aplica la placa, salvo justo después de tocar algo */
    if (e.hubo_estado && (!sincronizado || lv_tick_elaps(t_cambio_local) > 4000)) {
        L.power = s->power; L.fan = s->fan; L.modo = s->modo;
        if (s->modo == 0) L.target = s->target;     /* en Ropa la placa informa 35: no pisa el objetivo del usuario */
        sincronizado = true;
    }
    est_ef = !e.viva ? 7 : (L.power ? (int)s->state : 0);
    apagado_ui = est_ef == 0;

    /* programas: la placa es la fuente; se piden hasta tenerlos los 4 */
    if (!progs_ok && e.viva) {
        static uint32_t ult_pedir;
        if (e.progs_mask == 0x0F) { memcpy(progs, e.progs, sizeof progs); progs_ok = true; }
        else if (lv_tick_elaps(ult_pedir) > 2000) { ult_pedir = lv_tick_get(); enlace_prog_get(); }
    }

    /* hora: se manda a la placa cada 10 s y se re-lee del RTC cada minuto */
    static uint32_t ult_time, ult_rtc;
    if (hora_ok && lv_tick_elaps(ult_time) > 10000) { ult_time = lv_tick_get(); enlace_time((uint16_t)hora_semana(), BD_HORA_RTC); }
    if (lv_tick_elaps(ult_rtc) > 60000) {
        ult_rtc = lv_tick_get();
        uint16_t w; uint8_t sg;
        if (hw_rtc_leer(&w, &sg)) hora_poner(w, sg);
    }

    /* ajustes guardados 2 s después del último cambio */
    if (cfg_sucio && lv_tick_elaps(cfg_t) > 2000) { cfg_sucio = false; cfg_guardar(); }
    if (pant == P_WIFI && lv_tick_elaps(wifi_t) > 1000) {          /* refresca estado, IP y clave */
        wifi_t = lv_tick_get();
        enlace_estado_t w; enlace_leer(&w);
        if (memcmp(&w.wifi, &wifi_vista, sizeof wifi_vista) != 0) reconstruir();
    }
    if (vinc && lv_tick_elaps(vinc_t0) > 30000) { vinc = false; if (pant == P_AJUSTES) reconstruir(); }

    /* un aviso (depósito lleno o fallo) despierta la pantalla una vez */
    bool alerta = e.viva && (s->state == BD_TANK_FULL || s->state == BD_FAULT);
    if (alerta && !alerta_previa) despertar();
    alerta_previa = alerta;
    uint32_t inactivo = lv_disp_get_inactive_time(NULL);

    /* los menús vuelven solos a la principal tras 15 s sin tocar */
    if (pant != P_PRINC && inactivo >= T_REPOSO_MS) ir(P_PRINC);
    if (ver_normal && lv_tick_elaps(ver_normal_t0) > T_VER_NORMAL_MS) ver_normal = false;

    bool en_desesc = est_ef == 4;
    bool quiere_reposo = pant == P_PRINC && est_ef == 0 && inactivo >= T_REPOSO_MS && !alerta;
    mostrar_reposo(quiere_reposo);
    bool v_desesc = pant == P_PRINC && !quiere_reposo && en_desesc && !ver_normal;
    show(desesc, v_desesc);
    show(princ, pant == P_PRINC && !quiere_reposo && !v_desesc);
    show(dyn, pant != P_PRINC);

    if (quiere_reposo) {
        if (inactivo >= T_APAGAR_MS) { if (!pantalla_apagada) { pantalla_apagada = true; poner_brillo(0); } }
        else { int b = brillo_pct(); poner_brillo(b < BRILLO_REPOSO ? b : BRILLO_REPOSO); }
        char b2[8]; reloj_txt(b2); lv_label_set_text(r_hora, b2);
        lv_label_set_text(r_fecha, hora_ok ? DIAS[hora_semana() / 1440] : "sin hora");
        char av[80]; prog_aviso(av, sizeof av); lv_label_set_text(r_prog, av);
    } else if (!pantalla_apagada) poner_brillo(brillo_pct());

    if (!oculto(princ)) actualizar_principal(&e, en_desesc);
}

static void anim_paso(lv_timer_t *tm)
{
    uint32_t t = lv_tick_get();
    if (!oculto(reposo)) logo_paso();
    if (!oculto(desesc)) cubo_dibujar(cubo_g, 92, t);
    if (!oculto(princ)) {
        if (!oculto(cubo_p)) cubo_dibujar(cubo_p, cfg.estilo ? 44 : 42, t);
        if (cfg.estilo == 1 && !oculto(ag_banda[0])) {
            enlace_estado_t e; enlace_leer(&e);
            int niv = e.st.nivel <= 100 ? e.st.nivel : 0;
            int y0 = 480 - 480 * niv / 100;
            for (int i = 0; i < 2; i++) ola_dibujar(i, (float)t, y0, color_nivel(niv));
        }
    }
    bq_paso();
}

void ui_iniciar(void)
{
    cfg_cargar();
    scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, C(H_FONDO), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    uint16_t w; uint8_t sg;
    if (hw_rtc_leer(&w, &sg)) hora_poner(w, sg);

    crear_principal();
    crear_desesc();
    dyn = capa(scr);
    lv_obj_set_style_bg_color(dyn, C(H_FONDO), 0);
    lv_obj_set_style_bg_opa(dyn, LV_OPA_COVER, 0);
    show(dyn, false);
    crear_reposo();
    crear_bloqueo();
    show(princ, false); show(desesc, false);

    lv_timer_create(actualizar, 100, NULL);
    lv_timer_create(anim_paso, 40, NULL);
    mostrar_reposo(true);          /* arranca con el logo; un toque despierta */
    int b = brillo_pct();
    poner_brillo(b < BRILLO_REPOSO ? b : BRILLO_REPOSO);
}
