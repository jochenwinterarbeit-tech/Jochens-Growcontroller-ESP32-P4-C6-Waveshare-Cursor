#include "grow_state.h"

#include <math.h>
#include <stddef.h>

static const grow_stage_profile_t k_stage_profiles[GROW_STAGE_COUNT] = {
    [GROW_STAGE_SEEDLING] = {
        .name           = "Keimung",
        .schedule_label = "18 / 6 h",
        .light_hours    = 18,
        .vpd_min_kpa    = 0.45f,
        .vpd_max_kpa    = 0.80f,
        .target_temp_c  = 24.5f,
        .target_rh_pct  = 72.0f,
        .accent_hex     = 0x2EE6D6,
    },
    [GROW_STAGE_VEG] = {
        .name           = "Vegetation",
        .schedule_label = "18 / 6 h",
        .light_hours    = 18,
        .vpd_min_kpa    = 0.80f,
        .vpd_max_kpa    = 1.20f,
        .target_temp_c  = 25.0f,
        .target_rh_pct  = 62.0f,
        .accent_hex     = 0xC084FC,
    },
    [GROW_STAGE_FLOWER] = {
        .name           = "Bluete",
        .schedule_label = "12 / 12 h",
        .light_hours    = 12,
        .vpd_min_kpa    = 1.15f,
        .vpd_max_kpa    = 1.55f,
        .target_temp_c  = 24.0f,
        .target_rh_pct  = 48.0f,
        .accent_hex     = 0xFF4D6A,
    },
};

const grow_stage_profile_t *grow_stage_profile(grow_stage_t stage)
{
    if ((unsigned)stage >= GROW_STAGE_COUNT) {
        stage = GROW_STAGE_VEG;
    }
    return &k_stage_profiles[stage];
}

float grow_calc_vpd_kpa(float temp_c, float rh_pct, float leaf_offset_c)
{
    const float leaf_c = temp_c + leaf_offset_c;
    const float svp_leaf = 0.61078f * expf((17.27f * leaf_c) / (leaf_c + 237.3f));
    const float svp_air  = 0.61078f * expf((17.27f * temp_c) / (temp_c + 237.3f));
    const float avp_air  = svp_air * (rh_pct / 100.0f);
    float vpd = svp_leaf - avp_air;
    if (vpd < 0.0f) {
        vpd = 0.0f;
    }
    return vpd;
}

grow_vpd_zone_t grow_classify_vpd(const grow_state_t *s)
{
    const grow_stage_profile_t *p = grow_stage_profile(s->stage);
    if (s->vpd_kpa < p->vpd_min_kpa) {
        return GROW_VPD_LOW;
    }
    if (s->vpd_kpa > p->vpd_max_kpa) {
        return GROW_VPD_HIGH;
    }
    return GROW_VPD_OPTIMAL;
}

void grow_state_init(grow_state_t *s)
{
    s->stage              = GROW_STAGE_VEG;
    s->day_in_stage       = 24;
    s->temp_c             = 24.8f;
    s->humidity_pct       = 61.5f;
    s->soil_moisture_pct  = 58.0f;
    s->co2_ppm            = 640;
    s->cycle_minute       = 11 * 60 + 25; /* 11:25 into the day */
    s->light_intensity    = 80;
    s->light_on           = true;
    s->exhaust_on         = true;
    s->circ_fan_on        = true;
    s->pump_on            = false;
    s->exhaust_pct        = 55;
    s->display_brightness = 230;
    s->vpd_kpa            = grow_calc_vpd_kpa(s->temp_c, s->humidity_pct, -1.5f);
}

void grow_state_adjust_day(grow_state_t *s, int delta)
{
    int day = (int)s->day_in_stage + delta;
    if (day < 1) {
        day = 1;
    }
    if (day > 120) {
        day = 120;
    }
    s->day_in_stage = (uint16_t)day;
}

void grow_state_set_stage(grow_state_t *s, grow_stage_t stage)
{
    if ((unsigned)stage >= GROW_STAGE_COUNT) {
        return;
    }
    s->stage = stage;
    const grow_stage_profile_t *p = grow_stage_profile(stage);
    s->temp_c       = p->target_temp_c;
    s->humidity_pct = p->target_rh_pct;
    s->vpd_kpa      = grow_calc_vpd_kpa(s->temp_c, s->humidity_pct, -1.5f);
}

void grow_state_step_demo(grow_state_t *s, uint32_t tick_ms)
{
    const grow_stage_profile_t *p = grow_stage_profile(s->stage);
    const float t = (float)tick_ms * 0.001f;

    /* Gentle organic drift around stage targets, reacting to toggles */
    float temp_bias = s->light_on ? (0.4f * (s->light_intensity / 100.0f)) : -1.8f;
    if (s->exhaust_on) {
        temp_bias -= 0.5f * (s->exhaust_pct / 100.0f);
    }

    float target_t = p->target_temp_c + temp_bias + 0.45f * sinf(t * 0.17f);
    float target_h = p->target_rh_pct
                   + (s->exhaust_on ? -2.0f : 4.0f)
                   + 1.8f * cosf(t * 0.13f);

    s->temp_c       += (target_t - s->temp_c) * 0.18f;
    s->humidity_pct += (target_h - s->humidity_pct) * 0.18f;

    if (s->humidity_pct < 20.0f) s->humidity_pct = 20.0f;
    if (s->humidity_pct > 95.0f) s->humidity_pct = 95.0f;

    if (s->pump_on) {
        s->soil_moisture_pct += 0.9f;
        if (s->soil_moisture_pct >= 82.0f) {
            s->soil_moisture_pct = 82.0f;
            s->pump_on = false;
        }
    } else {
        s->soil_moisture_pct -= 0.015f;
        if (s->soil_moisture_pct < 38.0f) {
            s->soil_moisture_pct = 38.0f;
        }
    }

    s->co2_ppm = (uint16_t)(580 + (s->light_on ? 80 : 140)
                            + (int)(28.0f * sinf(t * 0.09f)));

    s->cycle_minute = (uint16_t)((s->cycle_minute + 1) % 1440);
    s->vpd_kpa = grow_calc_vpd_kpa(s->temp_c, s->humidity_pct, -1.5f);
}
