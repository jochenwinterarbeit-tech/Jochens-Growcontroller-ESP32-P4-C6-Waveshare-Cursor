#include "grow_touch.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "growtouch";

#define FT_ADDR           0x38
#define FT_REG_MODE       0x00
#define FT_REG_POINTS     0x02
#define FT_REG_TOUCH1     0x03
#define FT_REG_THGROUP    0x80
#define FT_REG_CHIP_ID    0xA3
#define FT_REG_INT_MODE   0xA4
#define FT_REG_POWER      0xA5
#define FT_REG_FIRMWARE   0xA6
#define FT_REG_STATE      0xA7
#define FT_REG_VENDOR     0xA8
#define FT_MAX_POINTS     10
#define PANEL_W           800
#define PANEL_H           480

static i2c_master_dev_handle_t s_dev;
static uint16_t s_last_x;
static uint16_t s_last_y;
static bool s_last_pressed;
static bool s_swap_axes;

static esp_err_t ft_write(uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(s_dev, buf, sizeof(buf), 50);
}

static esp_err_t ft_read(uint8_t reg, uint8_t *data, size_t len)
{
    /* FT5426 wants the register address and the read as separate transfers. */
    esp_err_t err = i2c_master_transmit(s_dev, &reg, 1, 50);
    if (err != ESP_OK) {
        return err;
    }
    return i2c_master_receive(s_dev, data, len, 50);
}

static void ft_log_reg(uint8_t reg)
{
    uint8_t value = 0;
    esp_err_t err = ft_read(reg, &value, 1);
    ESP_LOGI(TAG, "reg 0x%02x = 0x%02x (%s)", reg, value, esp_err_to_name(err));
}

esp_err_t grow_touch_start(i2c_master_bus_handle_t bus)
{
    if (bus == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* The ATTINY releases touch reset with the panel. Give the FT5426 time to boot. */
    vTaskDelay(pdMS_TO_TICKS(200));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = FT_ADDR,
        .scl_speed_hz = 100000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_cfg, &s_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "FT5426 0x38 nicht erreichbar: %s", esp_err_to_name(err));
        return err;
    }

    ft_write(FT_REG_MODE, 0x00);       /* working mode */
    ft_write(FT_REG_INT_MODE, 0x00);   /* polling, interrupt pin is not wired */
    ft_log_reg(FT_REG_MODE);
    ft_log_reg(FT_REG_POINTS);
    ft_log_reg(FT_REG_THGROUP);
    ft_log_reg(FT_REG_CHIP_ID);
    ft_log_reg(FT_REG_INT_MODE);
    ft_log_reg(FT_REG_POWER);
    ft_log_reg(FT_REG_FIRMWARE);
    ft_log_reg(FT_REG_STATE);
    ft_log_reg(FT_REG_VENDOR);

    uint8_t threshold = 0;
    if (ft_read(FT_REG_THGROUP, &threshold, 1) == ESP_OK && threshold > 40) {
        ft_write(FT_REG_THGROUP, 40);
        ESP_LOGI(TAG, "Schwelle von %u auf 40 gesetzt", threshold);
    }

    ESP_LOGI(TAG, "FT5426 bereit");
    return ESP_OK;
}

static bool ft_sample(uint16_t *x, uint16_t *y)
{
    uint8_t points = 0;
    if (s_dev == NULL || ft_read(FT_REG_POINTS, &points, 1) != ESP_OK) {
        return false;
    }

    /* FT5426 reports up to 10 points. Some firmware sets the high nibble. */
    uint8_t count = points & 0x0F;
    if (count == 0 || count > FT_MAX_POINTS) {
        return false;
    }

    uint8_t buf[4] = {0};
    if (ft_read(FT_REG_TOUCH1, buf, sizeof(buf)) != ESP_OK) {
        return false;
    }

    uint8_t event = buf[0] >> 6;
    if (event == 0x01) { /* lift up */
        return false;
    }

    uint16_t raw_x = (uint16_t)(((buf[0] & 0x0F) << 8) | buf[1]);
    uint16_t raw_y = (uint16_t)(((buf[2] & 0x0F) << 8) | buf[3]);

    if (!s_swap_axes && raw_x < PANEL_H && raw_y >= PANEL_H && raw_y < PANEL_W) {
        s_swap_axes = true;
        ESP_LOGW(TAG, "Achsen getauscht, Rohwert %u,%u", raw_x, raw_y);
    }
    if (s_swap_axes) {
        uint16_t tmp = raw_x;
        raw_x = raw_y;
        raw_y = tmp;
    }

    if (raw_x >= PANEL_W) {
        raw_x = PANEL_W - 1;
    }
    if (raw_y >= PANEL_H) {
        raw_y = PANEL_H - 1;
    }

    /* The Hosyond touch layer is mounted 180 degrees from the picture. */
    raw_x = (PANEL_W - 1) - raw_x;
    raw_y = (PANEL_H - 1) - raw_y;

    *x = raw_x;
    *y = raw_y;
    return true;
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    uint16_t x = 0;
    uint16_t y = 0;
    bool pressed = ft_sample(&x, &y);
    if (pressed) {
        s_last_x = x;
        s_last_y = y;
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
        if (!s_last_pressed) {
            ESP_LOGI(TAG, "Touch %u,%u", x, y);
        }
    } else {
        data->point.x = s_last_x;
        data->point.y = s_last_y;
        data->state = LV_INDEV_STATE_RELEASED;
    }
    s_last_pressed = pressed;
}

lv_indev_t *grow_touch_add_to_lvgl(lv_display_t *disp)
{
    if (disp == NULL || s_dev == NULL) {
        return NULL;
    }
    lv_indev_t *indev = lv_indev_create();
    if (indev == NULL) {
        return NULL;
    }
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touch_read_cb);
    lv_indev_set_display(indev, disp);
    return indev;
}
