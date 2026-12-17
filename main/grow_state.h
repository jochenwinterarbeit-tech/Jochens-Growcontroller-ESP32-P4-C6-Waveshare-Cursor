#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GROW_STAGE_SEEDLING = 0,
    GROW_STAGE_VEG      = 1,
    GROW_STAGE_FLOWER   = 2,
    GROW_STAGE_COUNT
} grow_stage_t;

typedef enum {
    GROW_VPD_LOW = 0,
    GROW_VPD_OPTIMAL,
    GROW_VPD_HIGH,
} grow_vpd_zone_t;

typedef struct {
    const char *name;
    const char *schedule_label;
    uint8_t light_hours;
    float vpd_min_kpa;
    float vpd_max_kpa;
    float target_temp_c;
    float target_rh_pct;
    uint32_t accent_hex;
} grow_stage_profile_t;

typedef struct {
    /* Live climate readings (demo-simulated until hardware sensors are wired) */
    float temp_c;
    float humidity_pct;
    float vpd_kpa;
    float soil_moisture_pct;
    uint16_t co2_ppm;

    /* Light schedule progress */
    uint16_t cycle_minute;      /* 0..1439 */
    uint8_t light_intensity;    /* 0..100 % */
    bool light_on;

    /* Output actuators */
    bool exhaust_on;
    bool circ_fan_on;
    bool pump_on;
    uint8_t exhaust_pct;

    /* Display & stage settings */
    uint8_t display_brightness; /* 15..255 */
    grow_stage_t stage;
    uint16_t day_in_stage;
} grow_state_t;

void grow_state_init(grow_state_t *s);
void grow_state_step_demo(grow_state_t *s, uint32_t tick_ms);
void grow_state_set_stage(grow_state_t *s, grow_stage_t stage);
void grow_state_adjust_day(grow_state_t *s, int delta);

const grow_stage_profile_t *grow_stage_profile(grow_stage_t stage);
float grow_calc_vpd_kpa(float temp_c, float rh_pct, float leaf_offset_c);
grow_vpd_zone_t grow_classify_vpd(const grow_state_t *s);

#ifdef __cplusplus
}
#endif
