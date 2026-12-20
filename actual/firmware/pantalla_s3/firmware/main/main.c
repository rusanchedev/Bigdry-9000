#include "enlace.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hw_pantalla.h"
#include "lvgl.h"
#include "ui.h"
#include "nvs_flash.h"

#define BUF_LINEAS 40

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *px)
{
    esp_lcd_panel_draw_bitmap(hw_panel(), a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
    lv_disp_flush_ready(d);
}

static void tactil_cb(lv_indev_drv_t *d, lv_indev_data_t *data)
{
    uint16_t x, y;
    if (hw_tactil_leer(&x, &y)) { data->point.x = x; data->point.y = y; data->state = LV_INDEV_STATE_PR; }
    else data->state = LV_INDEV_STATE_REL;
}

static void tick_cb(void *arg) { lv_tick_inc(2); }

void app_main(void)
{
    esp_err_t ne = nvs_flash_init();
    if (ne == ESP_ERR_NVS_NO_FREE_PAGES || ne == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); nvs_flash_init(); }
    hw_iniciar();
    enlace_iniciar();

    lv_init();
    static lv_disp_draw_buf_t db;
    size_t px = PANTALLA_RES * BUF_LINEAS;
    lv_color_t *b1 = heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    lv_color_t *b2 = heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
    assert(b1 && b2);
    lv_disp_draw_buf_init(&db, b1, b2, px);
    static lv_disp_drv_t dd;
    lv_disp_drv_init(&dd);
    dd.hor_res = PANTALLA_RES; dd.ver_res = PANTALLA_RES;
    dd.flush_cb = flush_cb; dd.draw_buf = &db;
    lv_disp_drv_register(&dd);
    static lv_indev_drv_t id;
    lv_indev_drv_init(&id);
    id.type = LV_INDEV_TYPE_POINTER; id.read_cb = tactil_cb;
    lv_indev_drv_register(&id);

    const esp_timer_create_args_t ta = { .callback = tick_cb, .name = "lvgl_tick" };
    esp_timer_handle_t th;
    ESP_ERROR_CHECK(esp_timer_create(&ta, &th));
    ESP_ERROR_CHECK(esp_timer_start_periodic(th, 2000));

    ui_iniciar();
    for (;;) {
        uint32_t espera = lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(espera < 5 ? 5 : (espera > 30 ? 30 : espera)));
    }
}
