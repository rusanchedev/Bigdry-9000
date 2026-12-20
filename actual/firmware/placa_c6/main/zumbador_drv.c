#include "zumbador_drv.h"
#include "driver/ledc.h"

#define PIN_ZUMBADOR  11
#define DUTY_50       512     /* 10 bits */

bool zumbador_drv_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 2700,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    if (ledc_timer_config(&t) != ESP_OK) return false;
    ledc_channel_config_t c = {
        .gpio_num = PIN_ZUMBADOR,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,                 /* arranca en silencio, pin en bajo */
        .hpoint = 0,
    };
    return ledc_channel_config(&c) == ESP_OK;
}

void zumbador_drv_set(bool sonar)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, sonar ? DUTY_50 : 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}
