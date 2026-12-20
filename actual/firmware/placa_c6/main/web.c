/* Página web local de la placa. Usuario «admin» y la contraseña que se puso al configurar el WiFi.
 * HTTP sin cifrar: solo para la red de casa (no abrir puertos ni UPnP al exterior; acceso remoto solo por VPN).
 * Solo puede cambiar los ajustes del usuario; las protecciones las impone siempre el control. */
#include "red.h"
#include "app_api.h"
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "mbedtls/base64.h"
#include "esp_netif.h"
#include "lwip/sockets.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_image_format.h"

static const char *TAG = "web";
static int fallos_auth;
static int64_t bloqueado_hasta_us;

static bool igual_ct(const char *a, const char *b)         /* comparación en tiempo constante */
{
    size_t la = strlen(a), lb = strlen(b);
    unsigned char d = (unsigned char)(la ^ lb);
    for (size_t i = 0; i < la && i < lb; i++) d |= (unsigned char)(a[i] ^ b[i]);
    return d == 0;
}

/* true si la petición está autorizada; si no, ya ha contestado 401 (o 429 si hay bloqueo) */
static bool autorizar(httpd_req_t *r)
{
    const red_cfg_t *c = red_cfg();
    if (esp_timer_get_time() < bloqueado_hasta_us) {
        httpd_resp_set_status(r, "429 Too Many Requests");
        httpd_resp_send(r, "Demasiados intentos. Espera un minuto.", HTTPD_RESP_USE_STRLEN);
        return false;
    }
    char h[200] = "";
    if (c->web_pass[0] && httpd_req_get_hdr_value_str(r, "Authorization", h, sizeof h) == ESP_OK && !strncmp(h, "Basic ", 6)) {
        unsigned char dec[120]; size_t n = 0;
        if (mbedtls_base64_decode(dec, sizeof dec - 1, &n, (unsigned char *)h + 6, strlen(h + 6)) == 0) {
            dec[n] = 0;
            char esperado[48]; snprintf(esperado, sizeof esperado, "admin:%s", c->web_pass);
            if (igual_ct((char *)dec, esperado)) { fallos_auth = 0; return true; }
        }
    }
    if (c->web_pass[0] && h[0] && ++fallos_auth >= 5) { fallos_auth = 0; bloqueado_hasta_us = esp_timer_get_time() + 60LL * 1000000; }
    httpd_resp_set_status(r, "401 Unauthorized");
    httpd_resp_set_hdr(r, "WWW-Authenticate", "Basic realm=\"BigDry\"");
    httpd_resp_send(r, "Necesitas usuario y contraseña", HTTPD_RESP_USE_STRLEN);
    return false;
}

static void url_decode(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '+') *o++ = ' ';
        else if (*s == '%' && s[1] && s[2]) { char t[3] = { s[1], s[2], 0 }; *o++ = (char)strtol(t, NULL, 16); s += 2; }
        else *o++ = *s;
    }
    *o = 0;
}
static bool form_get(const char *body, const char *k, char *out, size_t n)
{
    if (httpd_query_key_value(body, k, out, n) != ESP_OK) return false;
    url_decode(out);
    return true;
}
static int leer_cuerpo(httpd_req_t *r, char *b, size_t n)
{
    size_t total = r->content_len;
    if (total == 0 || total >= n) return -1;
    size_t got = 0;
    while (got < total) { int k = httpd_req_recv(r, b + got, total - got); if (k <= 0) return -1; got += (size_t)k; }
    b[got] = 0;
    return (int)got;
}
static void esc_html(const char *s, char *o, size_t n)
{
    size_t k = 0;
    for (; *s && k + 7 < n; s++) {
        const char *r = *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : *s == '&' ? "&amp;" : *s == '"' ? "&quot;" : NULL;
        if (r) { size_t l = strlen(r); memcpy(o + k, r, l); k += l; } else o[k++] = *s;
    }
    o[k] = 0;
}

/* ---------- API ---------- */
static esp_err_t h_estado(httpd_req_t *r)
{
    if (!autorizar(r)) return ESP_OK;
    app_estado_t s; app_leer_estado(&s);
    char b[256];
    snprintf(b, sizeof b,
             "{\"estado\":%u,\"encendido\":%u,\"objetivo\":%u,\"ventilador\":%u,\"modo\":%u,\"fallos\":%u,\"nivel\":%d,"
             "\"humedad\":%d.%d,\"temperatura\":%d.%d,\"espera\":%u}",
             s.state, s.power, s.target, s.fan, s.modo, s.faults, s.nivel == 255 ? -1 : s.nivel,
             s.rh_x10 / 10, s.rh_x10 % 10, s.temp_x10 / 10, abs(s.temp_x10) % 10, s.wait_s);
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, b, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t h_orden(httpd_req_t *r)
{
    if (!autorizar(r)) return ESP_OK;
    char body[96], v[12];
    if (leer_cuerpo(r, body, sizeof body) < 0) { httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "cuerpo no válido"); return ESP_OK; }
    int p = -1, o = -1, f = -1, m = -1;
    if (form_get(body, "encendido", v, sizeof v)) p = atoi(v) ? 1 : 0;
    if (form_get(body, "objetivo", v, sizeof v)) o = atoi(v);
    if (form_get(body, "ventilador", v, sizeof v)) f = atoi(v) ? 1 : 0;
    if (form_get(body, "modo", v, sizeof v)) m = atoi(v) == 1 ? 1 : 0;
    app_orden(p, o, f, m);
    return httpd_resp_send(r, "ok", HTTPD_RESP_USE_STRLEN);
}

/* ---------- páginas ---------- */
static const char CSS[] =
    "<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>BigDry 9000</title>"
    "<style>body{font-family:system-ui,sans-serif;background:#0b0c0e;color:#e8eaee;max-width:460px;margin:0 auto;padding:16px}"
    "h1{font-size:22px}.t{background:#1b1e23;border-radius:14px;padding:14px;margin:12px 0}"
    "button,input,select{font-size:17px;border-radius:10px;border:0;padding:10px;margin:4px 0;width:100%;box-sizing:border-box}"
    "button{background:#2ec4b6;color:#0b1016;font-weight:700}button.g{background:#3a3f47;color:#fff}"
    "input,select{background:#2a2d33;color:#fff}label{font-size:14px;color:#9aa0aa}.n{font-size:56px;font-weight:700}"
    "small{color:#9aa0aa}</style>";

static const char PAGINA_A[] = "<!doctype html><html lang=es><head>";
static const char PAGINA[] =
    "</head><body><h1>BigDry 9000</h1>"
    "<div class=t><div id=est>…</div><div class=n id=hum>--</div><small id=det></small></div>"
    "<div class=t><button id=pw>…</button>"
    "<label>Humedad objetivo: <b id=ov></b> %</label><input type=range id=ob min=30 max=80>"
    "<label>Modo</label><select id=mo><option value=0>Auto</option><option value=1>Ropa (35 %, ventilador alto)</option></select>"
    "<label>Ventilador</label><select id=fa><option value=0>Baja</option><option value=1>Alta</option></select></div>"
    "<p><a href=/ajustes style=color:#2ec4b6>Ajustes de red</a> · <a href=/actualizar style=color:#2ec4b6>Actualizar firmware</a></p>"
    "<script>const E=['Apagado','Humedad alcanzada','Espera de seguridad','Deshumidificando','Desescarche','Depósito lleno','Fallo'];"
    "let s=null,tocado=0;const $=i=>document.getElementById(i);"
    "async function leer(){try{s=await (await fetch('/api/estado')).json();"
    "$('est').textContent=E[s.estado]||'';$('hum').textContent=Math.round(s.humedad)+' %';"
    "$('det').textContent=s.temperatura+' °C'+(s.nivel>=0?' · depósito '+s.nivel+' %':'');"
    "$('pw').textContent=s.encendido?'Apagar':'Encender';"
    "if(Date.now()-tocado>4000){$('ob').value=s.objetivo;$('ov').textContent=s.objetivo;$('mo').value=s.modo;$('fa').value=s.ventilador;}}catch(e){}}"
    "async function enviar(d){tocado=Date.now();await fetch('/api/orden',{method:'POST',body:new URLSearchParams(d)});setTimeout(leer,300);}"
    "$('pw').onclick=()=>enviar({encendido:s&&s.encendido?0:1});"
    "$('ob').oninput=e=>{$('ov').textContent=e.target.value;tocado=Date.now();};"
    "$('ob').onchange=e=>enviar({objetivo:e.target.value});"
    "$('mo').onchange=e=>enviar({modo:e.target.value});$('fa').onchange=e=>enviar({ventilador:e.target.value});"
    "leer();setInterval(leer,2000);</script></body></html>";

static esp_err_t h_inicio(httpd_req_t *r)
{
    if (!red_cfg()->web_pass[0]) {                      /* sin configurar: a la página de ajustes */
        httpd_resp_set_status(r, "302 Found"); httpd_resp_set_hdr(r, "Location", "/ajustes");
        return httpd_resp_send(r, NULL, 0);
    }
    if (!autorizar(r)) return ESP_OK;
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_send_chunk(r, PAGINA_A, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(r, CSS, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(r, PAGINA, HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(r, NULL, 0);
}

static esp_err_t h_ajustes(httpd_req_t *r)
{
    const red_cfg_t *c = red_cfg();
    bool primera = c->web_pass[0] == 0;
    if (!primera && !autorizar(r)) return ESP_OK;
    char ssid[100], uri[200], user[100];
    esc_html(c->ssid, ssid, sizeof ssid); esc_html(c->mqtt_uri, uri, sizeof uri); esc_html(c->mqtt_user, user, sizeof user);
    char *b = malloc(3600);
    if (!b) return httpd_resp_send_500(r);
    snprintf(b, 3600,
        "<!doctype html><html lang=es><head>%s</head><body><h1>Ajustes de red</h1>"
        "<form method=post action=/ajustes><div class=t>"
        "<label>WiFi de casa (2,4 GHz)</label><input name=ssid value=\"%s\" required maxlength=32>"
        "<label>Clave del WiFi%s</label><input name=pass type=password maxlength=64>"
        "<label>Contraseña de esta página (usuario «admin», mínimo 8)%s</label><input name=web type=password maxlength=32 %s>"
        "</div><div class=t><b>MQTT / Home Assistant</b> <small>(opcional)</small>"
        "<label>Servidor, p. ej. mqtt://192.168.1.10:1883</label><input name=uri value=\"%s\" maxlength=95>"
        "<label>Usuario</label><input name=mu value=\"%s\" maxlength=32>"
        "<label>Contraseña MQTT%s</label><input name=mp type=password maxlength=64></div>"
        "<button>Guardar y reiniciar</button></form>%s</body></html>",
        CSS, ssid, primera ? "" : " (vacío = no cambiar)", primera ? "" : " (vacío = no cambiar)", primera ? "required minlength=8" : "",
        uri, user, c->mqtt_pass[0] ? " (vacío = no cambiar)" : "",
        primera ? "" : "<p><a href=/ style=color:#2ec4b6>Volver</a></p>");
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    esp_err_t e = httpd_resp_send(r, b, HTTPD_RESP_USE_STRLEN);
    free(b);
    return e;
}

static void reiniciar(void *arg) { esp_restart(); }

static esp_err_t h_ajustes_post(httpd_req_t *r)
{
    const red_cfg_t *c = red_cfg();
    bool primera = c->web_pass[0] == 0;
    if (!primera && !autorizar(r)) return ESP_OK;
    char *body = malloc(700);
    if (!body || leer_cuerpo(r, body, 700) < 0) { free(body); httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "cuerpo no válido"); return ESP_OK; }
    red_cfg_t n = *c;
    char v[100];
    if (form_get(body, "ssid", v, sizeof v) && v[0] && strlen(v) <= 32) strlcpy(n.ssid, v, sizeof n.ssid);
    if (form_get(body, "pass", v, sizeof v) && v[0]) strlcpy(n.pass, v, sizeof n.pass);
    if (form_get(body, "web", v, sizeof v) && v[0]) {
        if (strlen(v) < 8 || strlen(v) > 32) { free(body); httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "La contraseña debe tener entre 8 y 32 caracteres"); return ESP_OK; }
        strlcpy(n.web_pass, v, sizeof n.web_pass);
    }
    if (form_get(body, "uri", v, sizeof v)) strlcpy(n.mqtt_uri, v, sizeof n.mqtt_uri);
    if (form_get(body, "mu", v, sizeof v)) strlcpy(n.mqtt_user, v, sizeof n.mqtt_user);
    if (form_get(body, "mp", v, sizeof v) && v[0]) strlcpy(n.mqtt_pass, v, sizeof n.mqtt_pass);
    free(body);
    if (!n.ssid[0] || !n.web_pass[0]) { httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Falta el WiFi o la contraseña de la página"); return ESP_OK; }
    if (!red_guardar(&n)) return httpd_resp_send_500(r);
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_send(r, "<meta charset=utf-8><p>Guardado. El aparato se reinicia y se conecta a tu WiFi. "
                       "Mira su dirección en la pantalla (Ajustes → WiFi).</p>", HTTPD_RESP_USE_STRLEN);
    static esp_timer_handle_t t;
    const esp_timer_create_args_t a = { .callback = reiniciar, .name = "reinicio" };
    if (!t) esp_timer_create(&a, &t);
    esp_timer_start_once(t, 1500000);
    return ESP_OK;
}

/* ---------- actualización del firmware (OTA) desde la red de casa ----------
 * La página /actualizar envía el .bin tal cual (cuerpo de la petición). Se graba en la ranura OTA
 * libre; solo se acepta si es firmware de esta placa (nombre del proyecto). Al terminar, reinicio:
 * los relés se abren y el compresor vuelve a esperar sus 3 minutos. Si la versión nueva no llega
 * a confirmarse (main.c lo hace tras 60 s funcionando), el cargador vuelve a la anterior. */
static const char PAG_OTA[] =
    "</head><body><h1>Actualizar firmware</h1><div class=t><small id=ver></small>"
    "<label>Fichero bigdry_placa.bin</label><input type=file id=f accept=.bin>"
    "<button id=b>Actualizar</button><p id=m></p></div><p><a href=/ style=color:#2ec4b6>Volver</a></p>"
    "<script>const $=i=>document.getElementById(i);"
    "$('b').onclick=async()=>{const f=$('f').files[0];if(!f){$('m').textContent='Elige el fichero';return;}"
    "$('b').disabled=true;$('m').textContent='Enviando… no apagues el aparato';"
    "try{const r=await fetch('/api/ota',{method:'POST',body:f});$('m').textContent=await r.text();}"
    "catch(e){$('m').textContent='Error de conexión';}$('b').disabled=false;};</script></body></html>";

static esp_err_t h_actualizar(httpd_req_t *r)
{
    if (!autorizar(r)) return ESP_OK;
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_send_chunk(r, PAGINA_A, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(r, CSS, HTTPD_RESP_USE_STRLEN);
    char v[96];
    snprintf(v, sizeof v, "<p><small>Versión actual: %s</small></p>", esp_app_get_description()->version);
    httpd_resp_send_chunk(r, v, HTTPD_RESP_USE_STRLEN);
    httpd_resp_send_chunk(r, PAG_OTA, HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(r, NULL, 0);
}

static void ota_error(httpd_req_t *r, const char *msg)
{
    ESP_LOGE(TAG, "OTA: %s", msg);
    httpd_resp_set_status(r, "400 Bad Request");
    httpd_resp_send(r, msg, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t h_ota(httpd_req_t *r)
{
    if (!autorizar(r)) return ESP_OK;
    const esp_partition_t *dest = esp_ota_get_next_update_partition(NULL);
    if (!dest) { ota_error(r, "No hay ranura OTA libre"); return ESP_OK; }
    if (r->content_len < 64 * 1024 || r->content_len > dest->size) { ota_error(r, "Tamaño de fichero no válido"); return ESP_OK; }
    char *buf = malloc(4096);
    if (!buf) return httpd_resp_send_500(r);
    esp_ota_handle_t h = 0;
    bool empezado = false;
    size_t recibido = 0;
    while (recibido < r->content_len) {
        int k = httpd_req_recv(r, buf, 4096);
        if (k == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (k <= 0) { if (empezado) esp_ota_abort(h); free(buf); ota_error(r, "Se cortó la conexión"); return ESP_OK; }
        if (!empezado) {
            /* la cabecera de la imagen lleva la descripción de la app: se comprueba que es de esta placa */
            size_t off = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
            if ((size_t)k < off + sizeof(esp_app_desc_t)) { free(buf); ota_error(r, "Fichero demasiado corto"); return ESP_OK; }
            const esp_app_desc_t *d = (const esp_app_desc_t *)(buf + off);
            if (d->magic_word != ESP_APP_DESC_MAGIC_WORD ||
                strncmp(d->project_name, esp_app_get_description()->project_name, sizeof d->project_name) != 0) {
                free(buf); ota_error(r, "Este fichero no es firmware de la placa BigDry (¿es el de la pantalla?)"); return ESP_OK;
            }
            if (esp_ota_begin(dest, OTA_SIZE_UNKNOWN, &h) != ESP_OK) { free(buf); ota_error(r, "No se pudo preparar la ranura"); return ESP_OK; }
            empezado = true;
            ESP_LOGI(TAG, "OTA: versión %s → %s", esp_app_get_description()->version, d->version);
        }
        if (esp_ota_write(h, buf, (size_t)k) != ESP_OK) { esp_ota_abort(h); free(buf); ota_error(r, "Error al grabar"); return ESP_OK; }
        recibido += (size_t)k;
    }
    free(buf);
    if (esp_ota_end(h) != ESP_OK) { ota_error(r, "La imagen no es válida (comprobación fallida)"); return ESP_OK; }
    if (esp_ota_set_boot_partition(dest) != ESP_OK) { ota_error(r, "No se pudo activar la nueva versión"); return ESP_OK; }
    httpd_resp_send(r, "Actualizado. El aparato se reinicia; el compresor espera 3 minutos antes de arrancar.", HTTPD_RESP_USE_STRLEN);
    static esp_timer_handle_t t;
    const esp_timer_create_args_t a = { .callback = reiniciar, .name = "reinicio_ota" };
    if (!t) esp_timer_create(&a, &t);
    esp_timer_start_once(t, 1500000);
    return ESP_OK;
}

/* Solo red local: se acepta la conexión únicamente si el cliente está en la misma subred que la placa
 * (WiFi de casa o la red temporal de configuración). Cualquier otra dirección se cierra al abrir el socket. */
static bool misma_subred(const char *clave, uint32_t peer_be)
{
    esp_netif_t *n = esp_netif_get_handle_from_ifkey(clave);
    esp_netif_ip_info_t ii;
    if (!n || esp_netif_get_ip_info(n, &ii) != ESP_OK || ii.ip.addr == 0) return false;
    return (peer_be & ii.netmask.addr) == (ii.ip.addr & ii.netmask.addr);
}
static esp_err_t abrir_solo_local(httpd_handle_t h, int fd)
{
    struct sockaddr_storage a; socklen_t l = sizeof a;
    if (getpeername(fd, (struct sockaddr *)&a, &l) != 0) return ESP_FAIL;
    uint32_t ip = 0;
    if (a.ss_family == AF_INET) ip = ((struct sockaddr_in *)&a)->sin_addr.s_addr;
    else if (a.ss_family == AF_INET6) {                          /* IPv4 dentro de IPv6 (::ffff:a.b.c.d) */
        const uint32_t *w = (const uint32_t *)&((struct sockaddr_in6 *)&a)->sin6_addr;
        if (w[0] || w[1] || w[2] != htonl(0x0000ffff)) return ESP_FAIL;
        ip = w[3];
    } else return ESP_FAIL;
    if (misma_subred("WIFI_STA_DEF", ip) || misma_subred("WIFI_AP_DEF", ip)) return ESP_OK;
    ESP_LOGW(TAG, "conexión rechazada: fuera de la red local");
    return ESP_FAIL;
}

void web_iniciar(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 6144;
    cfg.max_uri_handlers = 8;
    cfg.open_fn = abrir_solo_local;
    httpd_handle_t h;
    if (httpd_start(&h, &cfg) != ESP_OK) { ESP_LOGE(TAG, "no arranca el servidor web"); return; }
    static const httpd_uri_t u[] = {
        { .uri = "/", .method = HTTP_GET, .handler = h_inicio },
        { .uri = "/api/estado", .method = HTTP_GET, .handler = h_estado },
        { .uri = "/api/orden", .method = HTTP_POST, .handler = h_orden },
        { .uri = "/ajustes", .method = HTTP_GET, .handler = h_ajustes },
        { .uri = "/ajustes", .method = HTTP_POST, .handler = h_ajustes_post },
        { .uri = "/actualizar", .method = HTTP_GET, .handler = h_actualizar },
        { .uri = "/api/ota", .method = HTTP_POST, .handler = h_ota },
    };
    for (size_t i = 0; i < sizeof u / sizeof *u; i++) httpd_register_uri_handler(h, &u[i]);
}
