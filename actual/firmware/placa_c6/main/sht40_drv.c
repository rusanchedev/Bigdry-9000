#include "sht40_drv.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "bigdry_sht40.h"

#define PIN_SDA 6
#define PIN_SCL 7
#define TAG "sht40"

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;

bool sht40_drv_init(void)
{
    i2c_master_bus_config_t bus = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = false,   /* ya hay R18 y R19 de 4,7 k */
    };
    if (i2c_new_master_bus(&bus, &s_bus) != ESP_OK) {
        ESP_LOGE(TAG, "no se pudo crear el bus I2C");
        return false;
    }
    i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SHT40_DIR_I2C,
        .scl_speed_hz = 100000,
    };
    if (i2c_master_bus_add_device(s_bus, &dev, &s_dev) != ESP_OK) {
        ESP_LOGE(TAG, "no se pudo añadir el SHT40");
        return false;
    }
    return true;
}

bool sht40_drv_leer(int32_t *rh_x10, int32_t *temp_x10)
{
    const uint8_t cmd = SHT40_CMD_ALTA;
    uint8_t buf[6];
    if (i2c_master_transmit(s_dev, &cmd, 1, 50) != ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(12));                       /* máximo 8,3 ms según la hoja */
    if (i2c_master_receive(s_dev, buf, sizeof(buf), 50) != ESP_OK) return false;
    return sht40_convertir(buf, rh_x10, temp_x10);
}
