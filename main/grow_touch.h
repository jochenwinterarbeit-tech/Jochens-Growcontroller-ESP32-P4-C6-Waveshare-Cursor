#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Hosyond 5" panel: FT5426 at I2C 0x38, released by the ATTINY during display start. */
esp_err_t grow_touch_start(i2c_master_bus_handle_t bus);
lv_indev_t *grow_touch_add_to_lvgl(lv_display_t *disp);

#ifdef __cplusplus
}
#endif
