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
    s->pump_enabled       = false;
    s->pump_on            = false;
    s->pump_spraying      = true;
    s->pump_spray_sec     = 5;
    s->pump_pause_sec     = 5 * 60;
    s->pump_phase_left    = 5;
    s->exhaust_pct        = 55;
    s->ai_enabled         = false;
    s->ai_samples         = 0;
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

void grow_state_set_pump_enabled(grow_state_t *s, bool enabled)
{
    s->pump_enabled = enabled;
    if (!enabled) {
        s->pump_on = false;
        return;
    }
    s->pump_spraying = true;
    s->pump_phase_left = s->pump_spray_sec;
    s->pump_on = s->soil_moisture_pct < 82.0f;
}

void grow_state_adjust_spray_sec(grow_state_t *s, int delta)
{
    int sec = (int)s->pump_spray_sec + delta;
    if (sec < 1) sec = 1;
    if (sec > 30) sec = 30;
    s->pump_spray_sec = (uint8_t)sec;
    if (s->pump_spraying && s->pump_phase_left > s->pump_spray_sec) {
        s->pump_phase_left = s->pump_spray_sec;
    }
}

void grow_state_adjust_pause_min(grow_state_t *s, int delta)
{
    int minutes = (int)(s->pump_pause_sec / 60) + delta;
    if (minutes < 1) minutes = 1;
    if (minutes > 30) minutes = 30;
    s->pump_pause_sec = (uint16_t)(minutes * 60);
    if (!s->pump_spraying && s->pump_phase_left > s->pump_pause_sec) {
        s->pump_phase_left = s->pump_pause_sec;
    }
}

void grow_state_set_ai_enabled(grow_state_t *s, bool enabled)
{
    s->ai_enabled = enabled;
    s->ai_samples = 0;
    if (enabled) {
        s->exhaust_on = true;
        if (s->exhaust_pct < 20) {
            s->exhaust_pct = 40;
        }
    }
}

static void grow_ai_step(grow_state_t *s)
{
    if (!s->ai_enabled) {
        return;
    }
    const grow_stage_profile_t *p = grow_stage_profile(s->stage);
    const float target = (p->vpd_min_kpa + p->vpd_max_kpa) * 0.5f;
    const float err = s->vpd_kpa - target;
    if (s->ai_samples < 250) {
        s->ai_samples++;
    }

    /* Positive error means the air is too dry, so ease the exhaust. */
    float adj = err * 22.0f;
    if (adj > 8.0f) adj = 8.0f;
    if (adj < -8.0f) adj = -8.0f;
    const uint8_t before = s->exhaust_pct;
    int exhaust = (int)lroundf((float)s->exhaust_pct - adj);
    if (exhaust < 15) exhaust = 15;
    if (exhaust > 100) exhaust = 100;
    s->exhaust_pct = (uint8_t)exhaust;
    if (s->exhaust_pct != before && s->ai_moves < 65535) {
        s->ai_moves++;
    }
    s->exhaust_on = true;
    if (err > 0.12f || err < -0.12f) {
        s->circ_fan_on = true;
    }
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

    grow_ai_step(s);

    /* Gentle organic drift around stage targets, reacting to toggles */
    const float ex = s->exhaust_on ? (s->exhaust_pct / 100.0f) : 0.0f;
    float temp_bias = s->light_on ? (0.4f * (s->light_intensity / 100.0f)) : -1.8f;
    temp_bias -= 1.1f * ex;

    float target_t = p->target_temp_c + temp_bias + 0.45f * sinf(t * 0.17f);
    float target_h = p->target_rh_pct + (8.0f - 16.0f * ex) + 1.8f * cosf(t * 0.13f);

    s->temp_c       += (target_t - s->temp_c) * 0.18f;
    s->humidity_pct += (target_h - s->humidity_pct) * 0.18f;

    if (s->humidity_pct < 20.0f) s->humidity_pct = 20.0f;
    if (s->humidity_pct > 95.0f) s->humidity_pct = 95.0f;

    if (!s->pump_enabled || s->soil_moisture_pct >= 82.0f) {
        s->pump_on = false;
        if (s->soil_moisture_pct >= 82.0f) {
            s->soil_moisture_pct = 82.0f;
        }
    } else {
        s->pump_on = s->pump_spraying;
        if (s->pump_on) {
            s->soil_moisture_pct += 0.2f;
        }
        if (s->pump_phase_left > 0) {
            s->pump_phase_left--;
        }
        if (s->pump_phase_left == 0) {
            s->pump_spraying = !s->pump_spraying;
            s->pump_phase_left = s->pump_spraying ? s->pump_spray_sec : s->pump_pause_sec;
        }
    }
    if (!s->pump_on) {
        s->soil_moisture_pct -= 0.015f;
        if (s->soil_moisture_pct < 38.0f) {
            s->soil_moisture_pct = 38.0f;
        }
    }

    s->co2_ppm = (uint16_t)(580 + (s->light_on ? 80 : 140)
                            + (int)(28.0f * sinf(t * 0.09f)));

    s->cycle_minute = (uint16_t)((s->cycle_minute + 1) % 1440);
    s->vpd_kpa = grow_calc_vpd_kpa(s->temp_c, s->humidity_pct, -1.5f);

    if (s->light_on) s->light_on_s++;
    if (s->exhaust_on) s->exhaust_on_s++;
    if (s->circ_fan_on) s->fan_on_s++;
    if (s->pump_on) {
        if (!s->pump_was_on && s->spray_count < 65535) {
            s->spray_count++;
        }
        s->spray_on_s++;
    }
    s->pump_was_on = s->pump_on;

    const uint8_t slot = s->hist_i % 32;
    s->hist_light[slot] = s->light_on ? s->light_intensity : 0;
    s->hist_exhaust[slot] = s->exhaust_on ? s->exhaust_pct : 0;
    s->hist_bright[slot] = (uint8_t)((s->display_brightness * 100U) / 255U);
    s->hist_i = (uint8_t)((s->hist_i + 1) % 32);
    if (s->hist_n < 32) s->hist_n++;
}
