#include "red.h"
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs.h"

static const char *TAG = "red";
#define T_AP_US (10LL * 60 * 1000000)

static red_cfg_t cfg;
static bd_wifi_t est;
static esp_netif_t *netif_sta, *netif_ap;
static esp_timer_handle_t t_ap;
static bool ap_abierto, mqtt_lanzado;
static int fallos;

const red_cfg_t *red_cfg(void) { return &cfg; }
bool red_conectado(void) { return est.estado == BD_WIFI_CONECTADO; }
void red_estado(bd_wifi_t *o) { *o = est; }

void red_id(char out[7])
{
    uint8_t m[6]; esp_read_mac(m, ESP_MAC_WIFI_STA);
    snprintf(out, 7, "%02x%02x%02x", m[3], m[4], m[5]);
}

static bool configurado(void) { return cfg.ssid[0] && cfg.web_pass[0]; }

static void cfg_cargar(void)
{
    memset(&cfg, 0, sizeof cfg);
    nvs_handle_t h;
    if (nvs_open("bigdry_red", NVS_READONLY, &h) != ESP_OK) return;
    size_t n = sizeof cfg;
    red_cfg_t tmp;
    if (nvs_get_blob(h, "cfg", &tmp, &n) == ESP_OK && n == sizeof tmp) {
        tmp.ssid[32] = tmp.pass[64] = tmp.web_pass[32] = tmp.mqtt_uri[95] = tmp.mqtt_user[32] = tmp.mqtt_pass[64] = 0;
        cfg = tmp;
    }
    nvs_close(h);
}

bool red_guardar(const red_cfg_t *c)
{
    nvs_handle_t h;
    if (nvs_open("bigdry_red", NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_blob(h, "cfg", c, sizeof *c) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    if (ok) cfg = *c;
    return ok;
}

static void sta_aplicar(void)
{
    wifi_config_t w = { 0 };
    strlcpy((char *)w.sta.ssid, cfg.ssid, sizeof w.sta.ssid);
    strlcpy((char *)w.sta.password, cfg.pass, sizeof w.sta.password);
    w.sta.threshold.authmode = cfg.pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    esp_wifi_set_config(WIFI_IF_STA, &w);
}

static void ap_cerrar(void *arg)
{
    if (!ap_abierto) return;
    ap_abierto = false;
    esp_wifi_set_mode(configurado() ? WIFI_MODE_STA : WIFI_MODE_NULL);
    memset(est.ap_clave, 0, sizeof est.ap_clave);
    est.estado = configurado() ? (est.ip[0] ? BD_WIFI_CONECTADO : BD_WIFI_CONECTANDO) : BD_WIFI_SIN_CONFIG;
    ESP_LOGI(TAG, "punto de acceso cerrado");
}

void red_abrir_ap(void)
{
    static const char alfa[] = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";   /* sin 0/O/1/l/I */
    uint16_t n = (uint16_t)(1000 + esp_random() % 9000);
    char clave[9];
    for (int i = 0; i < 8; i++) clave[i] = alfa[esp_random() % (sizeof alfa - 1)];
    clave[8] = 0;
    wifi_config_t a = { 0 };
    snprintf((char *)a.ap.ssid, sizeof a.ap.ssid, "BigDry-%04u", n);
    a.ap.ssid_len = (uint8_t)strlen((char *)a.ap.ssid);
    strlcpy((char *)a.ap.password, clave, sizeof a.ap.password);
    a.ap.channel = 1; a.ap.max_connection = 2; a.ap.authmode = WIFI_AUTH_WPA2_PSK;
    esp_wifi_set_mode(configurado() ? WIFI_MODE_APSTA : WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &a);
    if (configurado()) sta_aplicar();
    ap_abierto = true;
    est.estado = BD_WIFI_AP; est.ap_n = n; memcpy(est.ap_clave, clave, 8);
    esp_timer_stop(t_ap);
    esp_timer_start_once(t_ap, T_AP_US);
    ESP_LOGI(TAG, "punto de acceso abierto: BigDry-%04u (10 min)", n);    /* la clave solo se muestra en la pantalla */
}

static void ev_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (configurado()) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        memset(est.ip, 0, 4);
        if (!configurado()) return;
        if (++fallos > 3 && !ap_abierto) est.estado = BD_WIFI_FALLO;
        else if (!ap_abierto) est.estado = BD_WIFI_CONECTANDO;
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        memcpy(est.ip, &e->ip_info.ip.addr, 4);
        fallos = 0;
        if (!ap_abierto) est.estado = BD_WIFI_CONECTADO;
        if (!mqtt_lanzado) { mqtt_lanzado = true; mqtt_ha_iniciar(); }
    }
}

void red_iniciar(void)
{
    cfg_cargar();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    netif_sta = esp_netif_create_default_wifi_sta();
    netif_ap = esp_netif_create_default_wifi_ap();
    wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&ic));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);               /* las credenciales las guardamos nosotros en NVS */
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ev_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ev_wifi, NULL));
    const esp_timer_create_args_t ta = { .callback = ap_cerrar, .name = "ap_cierre" };
    esp_timer_create(&ta, &t_ap);

    est.estado = BD_WIFI_SIN_CONFIG;
    if (configurado()) {
        est.estado = BD_WIFI_CONECTANDO;
        esp_wifi_set_mode(WIFI_MODE_STA);
        sta_aplicar();
        ESP_ERROR_CHECK(esp_wifi_start());
    } else {
        ESP_ERROR_CHECK(esp_wifi_start());
        red_abrir_ap();                                   /* primera vez: abre el punto de acceso para configurar */
    }
    web_iniciar();
}
