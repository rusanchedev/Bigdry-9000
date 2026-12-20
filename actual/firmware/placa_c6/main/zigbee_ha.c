#include "zigbee_ha.h"
#include "esp_log.h"
#include "esp_zigbee.h"
#include "ezbee/zha.h"
#include "app_api.h"
#include "bigdry_proto.h"
#include "esp_app_desc.h"
#include <math.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "zigbee";
#define EP 1
static volatile uint8_t g_estado;     /* 0 sin red, 1 vinculando, 2 vinculado, 3 fallo */

uint8_t zb_estado(void) { return g_estado; }

/* Cluster propio del BigDry (el convertidor de Zigbee2MQTT en firmware/zigbee2mqtt usa los mismos números).
 * Sin código de fabricante. Todos se pueden leer e informar; modo y ventilador también se escriben. */
#define BD_CLUSTER      0xFD42
#define BD_AT_ESTADO    0x0000  /* enum8: 0 apagado, 1 humedad alcanzada, 2 espera, 3 deshumidificando,
                                    4 desescarche, 5 depósito lleno, 6 fallo */
#define BD_AT_FALLOS    0x0001  /* map8: 1 sensor, 2 depósito, 4 demasiado calor, 8 demasiado frío */
#define BD_AT_MODO      0x0002  /* enum8: 0 auto, 1 ropa (escribible) */
#define BD_AT_FAN       0x0003  /* enum8: 0 baja, 1 alta (escribible) */
#define BD_AT_NIVEL     0x0004  /* uint8: % del depósito, 255 = sin dato */
#define BD_AT_ESPERA    0x0005  /* uint16: s que faltan para que pueda arrancar el compresor */
#define BD_AT_LLENO     0x0006  /* bool: depósito lleno (o quitado) */

static void tarea_vincular(void *ctx)
{
    g_estado = 1;
    ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_NETWORK_STEERING);
}

void zb_vincular(void)
{
    if (g_estado == 1) return;
    esp_zigbee_task_queue_post(tarea_vincular, NULL);
}

/* ---- dispositivo: On/Off (encendido), salida analógica (humedad objetivo %), temperatura y humedad ---- */
static void registrar_dispositivo(void)
{
    ezb_zcl_basic_cluster_server_config_t basic = { .zcl_version = EZB_ZCL_BASIC_ZCL_VERSION_DEFAULT_VALUE,
                                                    .power_source = EZB_ZCL_BASIC_POWER_SOURCE_SINGLE_PHASE_MAINS };
    ezb_zcl_identify_cluster_server_config_t ident = { .identify_time = 0 };
    ezb_zcl_on_off_cluster_server_config_t onoff = { .on_off = false };
    ezb_zcl_analog_output_cluster_server_config_t ao = { .out_of_service = false, .present_value = 50.0f, .status_flags = 0 };
    ezb_zcl_temperature_measurement_cluster_server_config_t tc = { .measured_value = (int16_t)0x8000, .min_measured_value = 0, .max_measured_value = 5000 };
    ezb_zcl_rel_humidity_measurement_cluster_server_config_t hc = { .measured_value = 0xffff, .min_measured_value = 0, .max_measured_value = 10000 };

    ezb_af_ep_config_t ec = { .ep_id = EP, .app_profile_id = 0x0104, .app_device_id = EZB_ZHA_ON_OFF_OUTPUT_DEVICE_ID, .app_device_version = 0 };
    ezb_af_device_desc_t dev = ezb_af_create_device_desc();
    ezb_af_ep_desc_t ep = ezb_af_create_endpoint_desc(&ec);
    /* Fabricante y modelo (cadenas ZCL: el primer byte es la longitud). Sin ellos, ZHA y
     * Zigbee2MQTT muestran el aparato como "desconocido". */
    static const char fabricante[] = "\x06" "BigDry";
    static const char modelo[] = "\x0a" "BigDry9000";
    ezb_zcl_cluster_desc_t bd = ezb_zcl_basic_create_cluster_desc(&basic, EZB_ZCL_CLUSTER_SERVER);
    ESP_ERROR_CHECK(ezb_zcl_basic_cluster_desc_add_attr(bd, EZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, fabricante));
    ESP_ERROR_CHECK(ezb_zcl_basic_cluster_desc_add_attr(bd, EZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, modelo));
    /* Versión del firmware (SWBuildID) y fecha de compilación (DateCode), como cadenas ZCL. */
    const esp_app_desc_t *app = esp_app_get_description();
    static char version[sizeof app->version + 1], fecha[sizeof app->date + 1];
    size_t lv = strnlen(app->version, sizeof app->version);
    version[0] = (char)lv; memcpy(version + 1, app->version, lv);
    size_t lf = strnlen(app->date, sizeof app->date);
    fecha[0] = (char)lf; memcpy(fecha + 1, app->date, lf);
    ESP_ERROR_CHECK(ezb_zcl_basic_cluster_desc_add_attr(bd, EZB_ZCL_ATTR_BASIC_SW_BUILD_ID_ID, version));
    ESP_ERROR_CHECK(ezb_zcl_basic_cluster_desc_add_attr(bd, EZB_ZCL_ATTR_BASIC_DATE_CODE_ID, fecha));
    ezb_af_endpoint_add_cluster_desc(ep, bd);
    ezb_af_endpoint_add_cluster_desc(ep, ezb_zcl_identify_create_cluster_desc(&ident, EZB_ZCL_CLUSTER_SERVER));
    ezb_af_endpoint_add_cluster_desc(ep, ezb_zcl_on_off_create_cluster_desc(&onoff, EZB_ZCL_CLUSTER_SERVER));
    ezb_af_endpoint_add_cluster_desc(ep, ezb_zcl_analog_output_create_cluster_desc(&ao, EZB_ZCL_CLUSTER_SERVER));
    ezb_af_endpoint_add_cluster_desc(ep, ezb_zcl_temperature_measurement_create_cluster_desc(&tc, EZB_ZCL_CLUSTER_SERVER));
    ezb_af_endpoint_add_cluster_desc(ep, ezb_zcl_rel_humidity_measurement_create_cluster_desc(&hc, EZB_ZCL_CLUSTER_SERVER));

    /* Cluster propio: valores iniciales (la tarea de publicar los pone al día cada 5 s). */
    static uint8_t estado = 0, fallos = 0, modo = 0, fan = 0, nivel = 255;
    static uint16_t espera = 0;
    static bool lleno = false;
    const uint8_t R = EZB_ZCL_ATTR_ACCESS_READ | EZB_ZCL_ATTR_ACCESS_REPORTING;
    const uint8_t RW = R | EZB_ZCL_ATTR_ACCESS_WRITE;
    ezb_zcl_custom_cluster_config_t cc = { .cluster_id = BD_CLUSTER };
    ezb_zcl_cluster_desc_t cd = ezb_zcl_custom_create_cluster_desc(&cc, EZB_ZCL_CLUSTER_SERVER);
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_ESTADO, EZB_ZCL_ATTR_TYPE_ENUM8, R, &estado));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_FALLOS, EZB_ZCL_ATTR_TYPE_MAP8, R, &fallos));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_MODO, EZB_ZCL_ATTR_TYPE_ENUM8, RW, &modo));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_FAN, EZB_ZCL_ATTR_TYPE_ENUM8, RW, &fan));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_NIVEL, EZB_ZCL_ATTR_TYPE_UINT8, R, &nivel));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_ESPERA, EZB_ZCL_ATTR_TYPE_UINT16, R, &espera));
    ESP_ERROR_CHECK(ezb_zcl_custom_cluster_desc_add_attr(cd, BD_AT_LLENO, EZB_ZCL_ATTR_TYPE_BOOL, R, &lleno));
    ezb_af_endpoint_add_cluster_desc(ep, cd);
    ezb_af_device_add_endpoint_desc(dev, ep);
    ezb_af_device_desc_register(dev);
}

/* Órdenes de Home Assistant: solo encendido y objetivo (30–80); las protecciones siguen en el control. */
static void accion(ezb_zcl_core_action_callback_id_t id, void *msg)
{
    if (id != EZB_ZCL_CORE_SET_ATTR_VALUE_CB_ID) return;
    ezb_zcl_set_attr_value_message_t *m = msg;
    m->out.result = EZB_ZCL_STATUS_SUCCESS;
    const ezb_zcl_attribute_t *a = &m->in.attribute;
    if (m->info.cluster_id == EZB_ZCL_CLUSTER_ID_ON_OFF && a->id == EZB_ZCL_ATTR_ON_OFF_ON_OFF_ID && a->data.type == EZB_ZCL_ATTR_TYPE_BOOL) {
        app_orden(*(bool *)a->data.value ? 1 : 0, -1, -1, -1);
    } else if (m->info.cluster_id == EZB_ZCL_CLUSTER_ID_ANALOG_OUTPUT && a->id == EZB_ZCL_ATTR_ANALOG_OUTPUT_PRESENT_VALUE_ID
               && a->data.type == EZB_ZCL_ATTR_TYPE_SINGLE) {
        float v; memcpy(&v, a->data.value, sizeof v);
        if (v < 30.0f) v = 30.0f; else if (v > 80.0f) v = 80.0f;
        app_orden(-1, (int)lroundf(v), -1, -1);
    } else if (m->info.cluster_id == BD_CLUSTER && a->data.type == EZB_ZCL_ATTR_TYPE_ENUM8) {
        uint8_t v = *(uint8_t *)a->data.value;
        if (v > 1) { m->out.result = EZB_ZCL_STATUS_INVALID_VALUE; return; }
        if (a->id == BD_AT_MODO) app_orden(-1, -1, -1, v);
        else if (a->id == BD_AT_FAN) app_orden(-1, -1, v, -1);
    }
}

static void poner(uint16_t cl, uint16_t at, void *v)
{
    ezb_zcl_set_attr_value(EP, cl, EZB_ZCL_CLUSTER_SERVER, at, EZB_ZCL_STD_MANUF_CODE, v, false);
}

/* Cada 5 s copia el estado de la placa a los atributos (el coordinador los lee o recibe por informe). */
static void tarea_publicar(void *arg)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        if (g_estado != 2) continue;
        app_estado_t e; app_leer_estado(&e);
        bool on = e.power != 0;
        float obj = (float)e.target;
        int16_t t = (int16_t)(e.temp_x10 * 10);          /* 0,01 °C */
        uint16_t h = (uint16_t)(e.rh_x10 * 10);          /* 0,01 % */
        if (esp_zigbee_lock_acquire(pdMS_TO_TICKS(500))) {
            poner(EZB_ZCL_CLUSTER_ID_ON_OFF, EZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, &on);
            poner(EZB_ZCL_CLUSTER_ID_ANALOG_OUTPUT, EZB_ZCL_ATTR_ANALOG_OUTPUT_PRESENT_VALUE_ID, &obj);
            poner(EZB_ZCL_CLUSTER_ID_TEMPERATURE_MEASUREMENT, EZB_ZCL_ATTR_TEMPERATURE_MEASUREMENT_MEASURED_VALUE_ID, &t);
            poner(EZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT, EZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_MEASURED_VALUE_ID, &h);
            uint8_t modo = e.modo ? 1 : 0, fan = e.fan ? 1 : 0;
            bool lleno = (e.faults & BD_F_TANK) != 0;
            poner(BD_CLUSTER, BD_AT_ESTADO, &e.state);
            poner(BD_CLUSTER, BD_AT_FALLOS, &e.faults);
            poner(BD_CLUSTER, BD_AT_MODO, &modo);
            poner(BD_CLUSTER, BD_AT_FAN, &fan);
            poner(BD_CLUSTER, BD_AT_NIVEL, &e.nivel);
            poner(BD_CLUSTER, BD_AT_ESPERA, &e.wait_s);
            poner(BD_CLUSTER, BD_AT_LLENO, &lleno);
            esp_zigbee_lock_release();
        }
    }
}

static bool senal(const ezb_app_signal_t *s)
{
    ezb_app_signal_type_t t = ezb_app_signal_get_type(s);
    const ezb_bdb_signal_simple_params_t *p = ezb_app_signal_get_params(s);
    if (t == EZB_BDB_SIGNAL_DEVICE_FIRST_START) {
        ESP_LOGI(TAG, "primer arranque: sin red, esperando orden de vincular");
        g_estado = 0;
        return true;
    }
    if (t == EZB_BDB_SIGNAL_DEVICE_REBOOT) {
        g_estado = (p && p->status == EZB_BDB_STATUS_SUCCESS) ? 2 : 0;
        ESP_LOGI(TAG, "arranque con red guardada: %s", g_estado == 2 ? "unido" : "sin conexión");
        return true;
    }
    if (t == EZB_BDB_SIGNAL_STEERING) {
        g_estado = (p && p->status == EZB_BDB_STATUS_SUCCESS) ? 2 : 3;
        ESP_LOGI(TAG, "vinculación: %s", g_estado == 2 ? "unido a la red" : "no se encontró red abierta");
        return true;
    }
    return false;
}

static void tarea_zigbee(void *arg)
{
    esp_zigbee_config_t cfg = {
        .device_config = {
            .device_type = EZB_NWK_DEVICE_TYPE_END_DEVICE,
            .zed_config = { .ed_timeout = EZB_NWK_ED_TIMEOUT_64MIN, .keep_alive = 3000 },
        },
        .platform_config = { .radio_config = { .radio_mode = ESP_ZIGBEE_RADIO_MODE_NATIVE } },
    };
    ESP_ERROR_CHECK(esp_zigbee_init(&cfg));
    ezb_app_signal_add_handler(senal);
    registrar_dispositivo();
    ezb_zcl_core_action_handler_register(accion);
    xTaskCreate(tarea_publicar, "zb_pub", 3072, NULL, 4, NULL);
    ESP_ERROR_CHECK(esp_zigbee_start(false));
    esp_zigbee_launch_mainloop();
    vTaskDelete(NULL);
}

void zb_iniciar(void)
{
    xTaskCreate(tarea_zigbee, "zigbee", 6144, NULL, 5, NULL);
}
