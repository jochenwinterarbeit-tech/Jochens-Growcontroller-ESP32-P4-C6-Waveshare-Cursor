#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include "esp_lcd_rpi_dsi.h"
#include "esp_lvgl_port.h"

#include "grow_state.h"
#include "grow_ui.h"
#include "grow_link.h"
#include "grow_touch.h"
#include "grow_bt.h"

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
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_ERR_NVS_NO_FREE_PAGES || nvs_err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_err);

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    time_t now = time(NULL);
    if (now < 1700000000) {
        struct timeval tv = { .tv_sec = 1797647979, .tv_usec = 0 }; /* 19.12.2026 03:39 */
        settimeofday(&tv, NULL);
        now = tv.tv_sec;
    }
    struct tm tm_now;
    localtime_r(&now, &tm_now);

    grow_state_init(&s_state);
    s_state.cycle_minute = (uint16_t)(tm_now.tm_hour * 60 + tm_now.tm_min);

    /* 1. Bring up the Hosyond 5" 800x480 MIPI-DSI panel. Touch is started below. */
    esp_lcd_rpi_dsi_config_t dsi_cfg = ESP_LCD_RPI_DSI_DEFAULT_CONFIG();
    dsi_cfg.brightness = s_state.display_brightness;
    dsi_cfg.num_fbs = 2;
    dsi_cfg.flags.enable_touch = false;

    esp_lcd_rpi_dsi_handle_t rpi_disp = NULL;
    ESP_ERROR_CHECK(esp_lcd_rpi_dsi_start(&dsi_cfg, &rpi_disp));

    esp_lcd_panel_handle_t panel = esp_lcd_rpi_dsi_get_panel(rpi_disp);
    esp_err_t touch_err = grow_touch_start(esp_lcd_rpi_dsi_get_i2c_bus(rpi_disp));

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

    if (touch_err == ESP_OK && lvgl_port_lock(0)) {
        if (!grow_touch_add_to_lvgl(lv_disp)) {
            ESP_LOGE(TAG, "Touch konnte nicht an LVGL gebunden werden");
        }
        lvgl_port_unlock();
    } else if (touch_err != ESP_OK) {
        ESP_LOGW(TAG, "FT5426 Touch nicht bereit");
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
    grow_bt_start();

    /* 4. Periodic demo telemetry refresh (replace with real I2C sensors on esp_lcd_rpi_dsi_get_i2c_bus()) */
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000ULL);
        if (lvgl_port_lock(100)) {
            grow_link_apply(&s_state);
            grow_state_step_demo(&s_state, now_ms);
            time_t wall = time(NULL);
            struct tm wall_tm;
            localtime_r(&wall, &wall_tm);
            s_state.cycle_minute = (uint16_t)(wall_tm.tm_hour * 60 + wall_tm.tm_min);
            grow_ui_refresh();
            grow_link_publish(&s_state);
            grow_bt_publish_state();
            lvgl_port_unlock();
        }
    }
}
