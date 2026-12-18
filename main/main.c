#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "esp_lcd_rpi_dsi.h"
#include "esp_lvgl_port.h"

#include "grow_state.h"
#include "grow_ui.h"
#include "grow_link.h"

static const char *TAG = "growpanel";

static grow_state_t s_state;

static void apply_backlight(uint8_t brightness, void *ctx)
{
    esp_lcd_rpi_dsi_handle_t disp = (esp_lcd_rpi_dsi_handle_t)ctx;
    if (disp) {
        esp_lcd_rpi_dsi_set_brightness(disp, brightness);
    }
}

void app_main(void)
{
    grow_state_init(&s_state);

    /* 1. Bring up the Hosyond 5" 800x480 MIPI-DSI panel + FT5x06 touch */
    esp_lcd_rpi_dsi_config_t dsi_cfg = ESP_LCD_RPI_DSI_DEFAULT_CONFIG();
    dsi_cfg.brightness = s_state.display_brightness;
    dsi_cfg.num_fbs = 2;

    esp_lcd_rpi_dsi_handle_t rpi_disp = NULL;
    ESP_ERROR_CHECK(esp_lcd_rpi_dsi_start(&dsi_cfg, &rpi_disp));

    esp_lcd_panel_handle_t panel = esp_lcd_rpi_dsi_get_panel(rpi_disp);
    esp_lcd_touch_handle_t touch = esp_lcd_rpi_dsi_get_touch(rpi_disp);

    /* 2. Start LVGL port */
    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_stack = 10240;
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    const lvgl_port_display_cfg_t disp_cfg = {
        .panel_handle = panel,
        .buffer_size  = ESP_LCD_RPI_DSI_H_RES * 80,
        .double_buffer = true,
        .hres         = ESP_LCD_RPI_DSI_H_RES,
        .vres         = ESP_LCD_RPI_DSI_V_RES,
        .monochrome   = false,
        .color_format = LV_COLOR_FORMAT_RGB888,
        .flags = {
            .buff_spiram = true,
        },
    };
    const lvgl_port_display_dsi_cfg_t dsi_lvgl_cfg = {
        .flags = {
            .avoid_tearing = false,
        },
    };
    lv_display_t *lv_disp = lvgl_port_add_disp_dsi(&disp_cfg, &dsi_lvgl_cfg);
    if (!lv_disp) {
        ESP_LOGE(TAG, "Failed to register DSI display with LVGL");
        return;
    }

    if (touch) {
        const lvgl_port_touch_cfg_t touch_cfg = {
            .disp   = lv_disp,
            .handle = touch,
        };
        lvgl_port_add_touch(&touch_cfg);
    } else {
        ESP_LOGW(TAG, "FT5x06 touch controller not detected on I2C 0x38");
    }

    /* 3. Build the Growpanel UI */
    if (lvgl_port_lock(0)) {
        const grow_ui_config_t ui_cfg = {
            .state         = &s_state,
            .on_brightness = apply_backlight,
            .cb_ctx        = rpi_disp,
        };
        grow_ui_init(&ui_cfg);
        lvgl_port_unlock();
    }

    ESP_LOGI(TAG, "Growpanel ready on 800x480 MIPI-DSI");
    grow_link_start(&s_state);

    /* 4. Periodic demo telemetry refresh (replace with real I2C sensors on esp_lcd_rpi_dsi_get_i2c_bus()) */
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000ULL);
        if (lvgl_port_lock(100)) {
            grow_link_apply(&s_state);
            grow_state_step_demo(&s_state, now_ms);
            grow_ui_refresh();
            grow_link_publish(&s_state);
            lvgl_port_unlock();
        }
    }
}
