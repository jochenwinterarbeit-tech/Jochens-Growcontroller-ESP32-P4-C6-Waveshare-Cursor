#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GROW_STAGE_VEG    = 0,
    GROW_STAGE_FLOWER = 1,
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
    float ph;
    float ec;
    float root_c;
    float pressure_bar;
    uint8_t min_level_pct;
    uint8_t root_target_c;
    uint8_t bar_target_x10;
    uint8_t ph_target_x10;
    uint8_t ec_target_x10;
    bool dry_armed;
    bool dry_trip;
    uint8_t dry_low_s;

    /* Light schedule progress */
    uint16_t cycle_minute;      /* 0..1439 */
    uint8_t light_intensity;    /* 0..100 % */
    bool light_on;

    /* Output actuators */
    bool exhaust_on;
    bool circ_fan_on;
    bool pump_enabled;          /* interval program armed */
    bool pump_on;               /* high-pressure pump spraying this second */
    bool pump_spraying;         /* true = spray phase, false = pause phase */
    uint8_t pump_spray_sec;     /* 1..30, default 5 s */
    uint16_t pump_pause_sec;    /* 60..1800, default 300 s */
    uint16_t pump_phase_left;   /* seconds left in the current phase */
    uint8_t exhaust_pct;

    /* On-device climate loop, in the spirit of the AC Infinity AI+ */
    bool ai_enabled;
    uint8_t ai_samples;
    uint16_t ai_moves;

    /* Background traces for the settings statistics. One sample per second. */
    uint8_t hist_i;
    uint8_t hist_n;
    uint8_t hist_light[32];
    uint8_t hist_exhaust[32];
    uint8_t hist_bright[32];
    uint8_t hist_temp[32];
    uint8_t hist_rh[32];
    uint8_t hist_soil[32];
    uint8_t hist_vpd[32];
    uint8_t hist_ph[32];
    uint8_t hist_ec[32];
    uint8_t hist_lux[32];
    uint8_t hist_fan[32];
    uint8_t hist_pump[32];
    uint8_t hist_root[32];
    uint8_t hist_bar[32];
    uint32_t light_on_s;
    uint32_t exhaust_on_s;
    uint32_t fan_on_s;
    uint32_t spray_on_s;
    uint16_t spray_count;
    bool pump_was_on;

    /* Display & stage settings */
    uint8_t display_brightness; /* 15..255 */
    grow_stage_t stage;
    uint16_t day_in_stage;
} grow_state_t;

void grow_state_init(grow_state_t *s);
void grow_state_step_demo(grow_state_t *s, uint32_t tick_ms);
void grow_state_set_stage(grow_state_t *s, grow_stage_t stage);
void grow_state_adjust_day(grow_state_t *s, int delta);
void grow_state_set_pump_enabled(grow_state_t *s, bool enabled);
void grow_state_adjust_spray_sec(grow_state_t *s, int delta);
void grow_state_adjust_pause_min(grow_state_t *s, int delta);
void grow_state_set_ai_enabled(grow_state_t *s, bool enabled);
void grow_state_set_light_pct(grow_state_t *s, uint8_t pct);
void grow_state_set_exhaust_pct(grow_state_t *s, uint8_t pct);

const grow_stage_profile_t *grow_stage_profile(grow_stage_t stage);
float grow_calc_vpd_kpa(float temp_c, float rh_pct, float leaf_offset_c);
grow_vpd_zone_t grow_classify_vpd(const grow_state_t *s);

#ifdef __cplusplus
}
#endif
