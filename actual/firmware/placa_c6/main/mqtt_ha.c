/* MQTT con descubrimiento automático de Home Assistant. Solo se activa si hay servidor configurado.
 * Publica el estado y acepta órdenes de encendido, objetivo, modo y ventilador (nunca toca protecciones). */
#include "red.h"
#include "app_api.h"
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t cli;
static bool conectado;
static char id[7], base[32];

static void pub(const char *sub, const char *val, int retener)
{
    char t[64]; snprintf(t, sizeof t, "%s/%s", base, sub);
    esp_mqtt_client_publish(cli, t, val, 0, 0, retener);
}

static void descubrimiento(void)
{
    char t[96], p[900];
    const char *dev = "\"device\":{\"identifiers\":[\"bigdry_%s\"],\"name\":\"BigDry 9000\",\"manufacturer\":\"Cecotec (placa propia)\",\"model\":\"BigDry 9000 ESP32-C6\"}";
    char d[200]; snprintf(d, sizeof d, dev, id);

    snprintf(t, sizeof t, "homeassistant/humidifier/bigdry_%s/config", id);
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry 9000\",\"unique_id\":\"bigdry_%s\",\"device_class\":\"dehumidifier\",\"availability_topic\":\"%s/disp\","
        "\"command_topic\":\"%s/power/set\",\"state_topic\":\"%s/power\","
        "\"target_humidity_command_topic\":\"%s/objetivo/set\",\"target_humidity_state_topic\":\"%s/objetivo\","
        "\"current_humidity_topic\":\"%s/humedad\",\"min_humidity\":30,\"max_humidity\":80,"
        "\"mode_command_topic\":\"%s/modo/set\",\"mode_state_topic\":\"%s/modo\",\"modes\":[\"auto\",\"ropa\"],%s}",
        id, base, base, base, base, base, base, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);

    snprintf(t, sizeof t, "homeassistant/sensor/bigdry_%s_temp/config", id);
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry temperatura\",\"unique_id\":\"bigdry_%s_temp\",\"device_class\":\"temperature\",\"state_class\":\"measurement\",\"unit_of_measurement\":\"°C\","
        "\"state_topic\":\"%s/temp\",\"availability_topic\":\"%s/disp\",%s}", id, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);

    snprintf(t, sizeof t, "homeassistant/sensor/bigdry_%s_hum/config", id);   /* humedad como sensor propio: sale en gráfica */
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry humedad\",\"unique_id\":\"bigdry_%s_hum\",\"device_class\":\"humidity\",\"state_class\":\"measurement\","
        "\"unit_of_measurement\":\"%%\",\"state_topic\":\"%s/humedad\",\"availability_topic\":\"%s/disp\",%s}", id, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);

    snprintf(t, sizeof t, "homeassistant/sensor/bigdry_%s_nivel/config", id);
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry depósito\",\"unique_id\":\"bigdry_%s_nivel\",\"state_class\":\"measurement\",\"unit_of_measurement\":\"%%\","
        "\"state_topic\":\"%s/nivel\",\"availability_topic\":\"%s/disp\",\"icon\":\"mdi:water\",%s}", id, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);

    snprintf(t, sizeof t, "homeassistant/sensor/bigdry_%s_estado/config", id);
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry estado\",\"unique_id\":\"bigdry_%s_estado\",\"state_topic\":\"%s/estado\","
        "\"availability_topic\":\"%s/disp\",\"icon\":\"mdi:information-outline\",%s}", id, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);

    snprintf(t, sizeof t, "homeassistant/select/bigdry_%s_fan/config", id);
    snprintf(p, sizeof p,
        "{\"name\":\"BigDry ventilador\",\"unique_id\":\"bigdry_%s_fan\",\"options\":[\"baja\",\"alta\"],"
        "\"command_topic\":\"%s/fan/set\",\"state_topic\":\"%s/fan\",\"availability_topic\":\"%s/disp\",\"icon\":\"mdi:fan\",%s}",
        id, base, base, base, d);
    esp_mqtt_client_publish(cli, t, p, 0, 1, 1);
}

static void ev(void *arg, esp_event_base_t b, int32_t eid, void *data)
{
    esp_mqtt_event_handle_t e = data;
    if (eid == MQTT_EVENT_CONNECTED) {
        conectado = true;
        char t[64]; snprintf(t, sizeof t, "%s/+/set", base);
        esp_mqtt_client_subscribe(cli, t, 0);
        pub("disp", "online", 1);
        descubrimiento();
        ESP_LOGI(TAG, "conectado");
    } else if (eid == MQTT_EVENT_DISCONNECTED) {
        conectado = false;
    } else if (eid == MQTT_EVENT_DATA) {
        char top[64] = "", val[24] = "";
        snprintf(top, sizeof top, "%.*s", e->topic_len < 63 ? e->topic_len : 63, e->topic);
        snprintf(val, sizeof val, "%.*s", e->data_len < 23 ? e->data_len : 23, e->data);
        char *k = strrchr(top, '/');                 /* ".../<campo>/set" */
        if (!k) return;
        *k = 0; k = strrchr(top, '/'); if (!k) return; k++;
        if (!strcmp(k, "power")) app_orden(!strcasecmp(val, "ON") ? 1 : 0, -1, -1, -1);
        else if (!strcmp(k, "objetivo")) app_orden(-1, atoi(val), -1, -1);
        else if (!strcmp(k, "modo")) app_orden(-1, -1, -1, !strcasecmp(val, "ropa") ? 1 : 0);
        else if (!strcmp(k, "fan")) app_orden(-1, -1, !strcasecmp(val, "alta") ? 1 : 0, -1);
    }
}

static void tarea(void *arg)
{
    app_estado_t ant = { .state = 255 }, s;
    int seg = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!conectado) continue;
        app_leer_estado(&s);
        if (memcmp(&s, &ant, sizeof s) != 0 || ++seg >= 60) {
            seg = 0; ant = s;
            char v[24];
            pub("power", s.power ? "ON" : "OFF", 1);
            snprintf(v, sizeof v, "%u", s.target); pub("objetivo", v, 1);
            pub("modo", s.modo ? "ropa" : "auto", 1);
            pub("fan", s.fan ? "alta" : "baja", 1);
            snprintf(v, sizeof v, "%d.%d", s.rh_x10 / 10, s.rh_x10 % 10); pub("humedad", v, 0);
            snprintf(v, sizeof v, "%d.%d", s.temp_x10 / 10, abs(s.temp_x10) % 10); pub("temp", v, 0);
            if (s.nivel <= 100) { snprintf(v, sizeof v, "%u", s.nivel); pub("nivel", v, 0); }
            static const char *const N[] = { "Apagado", "Humedad alcanzada", "Espera de seguridad", "Deshumidificando", "Desescarche", "Depósito lleno", "Fallo" };
            pub("estado", s.state <= 6 ? N[s.state] : "?", 0);
        }
    }
}

void mqtt_ha_iniciar(void)
{
    const red_cfg_t *c = red_cfg();
    if (!c->mqtt_uri[0]) return;
    red_id(id);
    snprintf(base, sizeof base, "bigdry/%s", id);
    static char lwt_t[48];
    snprintf(lwt_t, sizeof lwt_t, "%s/disp", base);
    esp_mqtt_client_config_t mc = {
        .broker.address.uri = c->mqtt_uri,
        .credentials.username = c->mqtt_user[0] ? c->mqtt_user : NULL,
        .credentials.authentication.password = c->mqtt_pass[0] ? c->mqtt_pass : NULL,
        .session.last_will = { .topic = lwt_t, .msg = "offline", .retain = 1, .qos = 0 },
        .buffer.size = 1536,
    };
    cli = esp_mqtt_client_init(&mc);
    if (!cli) return;
    esp_mqtt_client_register_event(cli, ESP_EVENT_ANY_ID, ev, NULL);
    esp_mqtt_client_start(cli);
    xTaskCreate(tarea, "mqtt_pub", 4096, NULL, 4, NULL);
}
