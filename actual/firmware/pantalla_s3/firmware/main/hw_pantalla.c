#include "hw_pantalla.h"
#include "st7701_init.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "hw";

#define I2C_SDA 15
#define I2C_SCL 7
#define TCA_ADDR 0x20
#define CST_ADDR 0x15
#define CST_INT 16
#define RTC_ADDR 0x51
#define PIN_BL 6
#define PIN_LCD_MOSI 1
#define PIN_LCD_SCK 2
/* Líneas del expansor TCA9554 (bit 0 = EXIO1) */
#define EXIO_LCD_RST (1u << 0)
#define EXIO_TP_RST  (1u << 1)
#define EXIO_LCD_CS  (1u << 2)
#define EXIO_BUZZER  (1u << 7)

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t dev_tca, dev_cst, dev_rtc;
static esp_lcd_panel_handle_t panel;
static uint8_t exio_salida = EXIO_LCD_RST | EXIO_TP_RST | EXIO_LCD_CS; /* buzzer a 0 */

static void exio_escribir(void)
{
    uint8_t b[2] = { 0x01, exio_salida };
    i2c_master_transmit(dev_tca, b, 2, 100);
}
static void exio_set(uint8_t mascara, bool alto)
{
    if (alto) exio_salida |= mascara; else exio_salida &= (uint8_t)~mascara;
    exio_escribir();
}

static spi_device_handle_t spi;
static void st_cmd(uint8_t c, const uint8_t *d, uint8_t n)
{
    spi_transaction_t t = { .cmd = 0, .addr = c };
    spi_device_transmit(spi, &t);
    for (uint8_t i = 0; i < n; i++) {
        spi_transaction_t td = { .cmd = 1, .addr = d[i] };
        spi_device_transmit(spi, &td);
    }
}

static void st7701_iniciar(void)
{
    spi_bus_config_t bc = { .mosi_io_num = PIN_LCD_MOSI, .miso_io_num = -1, .sclk_io_num = PIN_LCD_SCK,
                            .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 64 };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bc, SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dc = { .command_bits = 1, .address_bits = 8, .mode = 0,
                                         .clock_speed_hz = 10 * 1000 * 1000, .spics_io_num = -1, .queue_size = 1 };
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dc, &spi));

    exio_set(EXIO_LCD_RST, false); vTaskDelay(pdMS_TO_TICKS(10));
    exio_set(EXIO_LCD_RST, true);  vTaskDelay(pdMS_TO_TICKS(50));
    exio_set(EXIO_LCD_CS, false);  vTaskDelay(pdMS_TO_TICKS(10));
    for (size_t i = 0; i < ST7701_INIT_N; i++) {
        st_cmd(ST7701_INIT[i].cmd, ST7701_INIT[i].datos, ST7701_INIT[i].n);
        if (ST7701_INIT[i].espera_ms) vTaskDelay(pdMS_TO_TICKS(ST7701_INIT[i].espera_ms));
    }
    exio_set(EXIO_LCD_CS, true);
    spi_bus_remove_device(spi);
    spi_bus_free(SPI2_HOST);   /* GPIO1/2 quedan libres */
}

static void panel_rgb_iniciar(void)
{
    esp_lcd_rgb_panel_config_t c = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .timings = {
            .pclk_hz = 16 * 1000 * 1000, .h_res = PANTALLA_RES, .v_res = PANTALLA_RES,
            .hsync_pulse_width = 8, .hsync_back_porch = 10, .hsync_front_porch = 50,
            .vsync_pulse_width = 3, .vsync_back_porch = 8,  .vsync_front_porch = 8,
            .flags = { .pclk_active_neg = false },
        },
        .data_width = 16, .bits_per_pixel = 16, .num_fbs = 2,
        .bounce_buffer_size_px = 10 * PANTALLA_RES, .psram_trans_align = 64,
        .hsync_gpio_num = 38, .vsync_gpio_num = 39, .de_gpio_num = 40, .pclk_gpio_num = 41,
        .disp_gpio_num = -1,
        .data_gpio_nums = { 5, 45, 48, 47, 21, 14, 13, 12, 11, 10, 9, 46, 3, 8, 18, 17 },
        .flags = { .fb_in_psram = true },
    };
    ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&c, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
}

void hw_brillo(uint8_t p)
{
    if (p > 100) p = 100;
    uint32_t duty = p * 1023 / 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
}

static void brillo_iniciar(void)
{
    ledc_timer_config_t t = { .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
                              .timer_num = LEDC_TIMER_1, .freq_hz = 20000, .clk_cfg = LEDC_AUTO_CLK };
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t ch = { .gpio_num = PIN_BL, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_1,
                                 .timer_sel = LEDC_TIMER_1, .duty = 0, .hpoint = 0 };
    ESP_ERROR_CHECK(ledc_channel_config(&ch));
}

bool hw_tactil_leer(uint16_t *x, uint16_t *y)
{
    uint8_t reg = 0x01, b[6];
    if (i2c_master_transmit_receive(dev_cst, &reg, 1, b, 6, 20) != ESP_OK) return false;
    if (b[1] == 0) return false;
    *x = ((b[2] & 0x0F) << 8) | b[3];
    *y = ((b[4] & 0x0F) << 8) | b[5];
    return true;
}

esp_lcd_panel_handle_t hw_panel(void) { return panel; }

/* PCF85063: reg 0x00/0x01 control, 0x04 segundos (bit 7 = OS, hora no fiable), 0x05 minutos, 0x06 horas,
 * 0x07 día, 0x08 día de la semana (0..6: aquí 0 = lunes), 0x09 mes, 0x0A año. Valores en BCD. */
#define BCD2BIN(v) ((uint8_t)(((v) >> 4) * 10 + ((v) & 0x0F)))
#define BIN2BCD(v) ((uint8_t)((((v) / 10) << 4) | ((v) % 10)))
bool hw_rtc_leer(uint16_t *semmin, uint8_t *segundos)
{
    uint8_t reg = 0x04, b[5];
    if (i2c_master_transmit_receive(dev_rtc, &reg, 1, b, 5, 50) != ESP_OK) return false;
    if (b[0] & 0x80) return false;                       /* OS: el reloj se paró en algún momento */
    uint8_t s = BCD2BIN(b[0] & 0x7F), m = BCD2BIN(b[1] & 0x7F), h = BCD2BIN(b[2] & 0x3F), dow = b[4] & 0x07;
    if (s > 59 || m > 59 || h > 23 || dow > 6) return false;
    *semmin = (uint16_t)(dow * 1440 + h * 60 + m);
    if (segundos) *segundos = s;
    return true;
}

bool hw_rtc_escribir(uint16_t semmin)
{
    semmin %= 10080;
    uint8_t dow = (uint8_t)(semmin / 1440), h = (uint8_t)(semmin % 1440 / 60), m = (uint8_t)(semmin % 60);
    uint8_t ctl[2] = { 0x00, 0x00 };                     /* reloj en marcha, formato 24 h */
    uint8_t t[8] = { 0x04, BIN2BCD(0), BIN2BCD(m), BIN2BCD(h), BIN2BCD(1), dow, BIN2BCD(1), BIN2BCD(0) };
    return i2c_master_transmit(dev_rtc, ctl, 2, 50) == ESP_OK && i2c_master_transmit(dev_rtc, t, 8, 50) == ESP_OK;
}

void hw_iniciar(void)
{
    i2c_master_bus_config_t bc = { .i2c_port = I2C_NUM_0, .sda_io_num = I2C_SDA, .scl_io_num = I2C_SCL,
                                   .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
                                   .flags.enable_internal_pullup = true };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bc, &bus));
    i2c_device_config_t d1 = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = TCA_ADDR, .scl_speed_hz = 400000 };
    i2c_device_config_t d2 = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = CST_ADDR, .scl_speed_hz = 400000 };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &d1, &dev_tca));
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &d2, &dev_cst));
    i2c_device_config_t d3 = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = RTC_ADDR, .scl_speed_hz = 400000 };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &d3, &dev_rtc));

    uint8_t cfg[2] = { 0x03, 0x00 };            /* las 8 líneas como salida */
    ESP_ERROR_CHECK(i2c_master_transmit(dev_tca, cfg, 2, 100));
    exio_escribir();                             /* buzzer de la pantalla en bajo */

    brillo_iniciar();                            /* apagada hasta tener imagen */
    st7701_iniciar();
    panel_rgb_iniciar();

    exio_set(EXIO_TP_RST, false); vTaskDelay(pdMS_TO_TICKS(10));
    exio_set(EXIO_TP_RST, true);  vTaskDelay(pdMS_TO_TICKS(50));
    uint8_t ds[2] = { 0xFE, 0xFF };              /* sin auto-reposo del táctil */
    i2c_master_transmit(dev_cst, ds, 2, 100);
    gpio_set_direction(CST_INT, GPIO_MODE_INPUT);
    ESP_LOGI(TAG, "pantalla lista");
}
