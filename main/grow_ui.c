#include "grow_ui.h"

#include <stdio.h>
#include <string.h>
#include "lvgl.h"

/* Same overview layout, recolored in red, turquoise and purple. */
#define COL_BG_DEEP      lv_color_hex(0x120910)
#define COL_BG_SURFACE   lv_color_hex(0x1C1220)
#define COL_BG_ELEVATED  lv_color_hex(0x2A1828)
#define COL_BORDER       lv_color_hex(0x4A2840)
#define COL_TEXT_MAIN    lv_color_hex(0xFFF6F8)
#define COL_TEXT_MUTED   lv_color_hex(0xD7B0C0)

#define COL_TEMP_CORAL   lv_color_hex(0xC16B64)
#define COL_RH_CYAN      lv_color_hex(0x6E92B0)
#define COL_SOIL_TEAL    lv_color_hex(0xA07850)
#define COL_LIGHT_AMBER  lv_color_hex(0xC6B15E)
#define COL_FAN_SLATE    lv_color_hex(0x8A96A3)
#define COL_VPD_OK       lv_color_hex(0xB08980)
#define COL_VPD_LOW      lv_color_hex(0x6E92B0)
#define COL_VPD_HIGH     lv_color_hex(0xC16B64)
#define COL_FLOWER_PLUM  lv_color_hex(0x9C615C)

typedef enum {
    PAGE_DASHBOARD = 0,
    PAGE_CONTROLS  = 1,
} ui_page_t;

typedef struct {
    grow_state_t *state;
    grow_ui_brightness_cb_t on_brightness;
    void *cb_ctx;

    ui_page_t active_page;

    /* Top bar */
    lv_obj_t *stage_pill;
    lv_obj_t *stage_pill_lbl;
    lv_obj_t *clock_lbl;
    lv_obj_t *nav_dash_btn;
    lv_obj_t *nav_ctrl_btn;

    /* Pages */
    lv_obj_t *page_dash;
    lv_obj_t *page_ctrl;

    /* Dashboard: VPD hero card */
    lv_obj_t *vpd_arc;
    lv_obj_t *vpd_val_lbl;
    lv_obj_t *vpd_zone_lbl;
    lv_obj_t *vpd_target_lbl;
    lv_obj_t *co2_lbl;

    /* Dashboard: 4 metric tiles */
    lv_obj_t *temp_val_lbl;
    lv_obj_t *temp_bar;
    lv_obj_t *rh_val_lbl;
    lv_obj_t *rh_bar;
    lv_obj_t *soil_val_lbl;
    lv_obj_t *soil_bar;
    lv_obj_t *soil_sub_lbl;
    lv_obj_t *light_val_lbl;
    lv_obj_t *light_bar;
    lv_obj_t *light_sub_lbl;

    /* Dashboard: quick footer pills */
    lv_obj_t *quick_light_btn;
    lv_obj_t *quick_exhaust_btn;
    lv_obj_t *quick_fan_btn;
    lv_obj_t *quick_pump_btn;

    /* Controls page */
    lv_obj_t *day_lbl;
    lv_obj_t *target_lbl;
    lv_obj_t *stage_btns[GROW_STAGE_COUNT];
    lv_obj_t *light_slider;
    lv_obj_t *light_slider_lbl;
    lv_obj_t *exhaust_slider;
    lv_obj_t *exhaust_slider_lbl;
    lv_obj_t *bright_slider;
    lv_obj_t *bright_slider_lbl;
    lv_obj_t *sw_light;
    lv_obj_t *sw_exhaust;
    lv_obj_t *sw_fan;
    lv_obj_t *sw_pump;
    lv_obj_t *sw_light_sub;
    lv_obj_t *sw_exhaust_sub;
    lv_obj_t *sw_fan_sub;
    lv_obj_t *pump_sub_lbl;
    lv_obj_t *spark_light;
    lv_obj_t *spark_exhaust;
    lv_obj_t *spark_bright;
    lv_point_precise_t spark_light_pts[32];
    lv_point_precise_t spark_exhaust_pts[32];
    lv_point_precise_t spark_bright_pts[32];
    lv_obj_t *sub_switches_btn;
    lv_obj_t *sub_interval_btn;
    lv_obj_t *switch_box;
    lv_obj_t *interval_box;
    lv_obj_t *spray_lbl;
    lv_obj_t *pause_lbl;
    lv_obj_t *interval_status_lbl;
    lv_obj_t *sub_ai_btn;
    lv_obj_t *ai_box;
    lv_obj_t *sw_ai;
    lv_obj_t *ai_status_lbl;
    lv_obj_t *vpd_hdr;
    uint8_t ctrl_tab;
} grow_ui_t;

static grow_ui_t s_ui;
static bool s_updating;

static lv_obj_t *make_sparkline(lv_obj_t *parent, int32_t y, lv_color_t color, lv_point_precise_t *pts)
{
    pts[0].x = 0;
    pts[0].y = 12;
    pts[1].x = 300;
    pts[1].y = 12;
    lv_obj_t *line = lv_line_create(parent);
    lv_line_set_points(line, pts, 2);
    lv_obj_set_pos(line, 4, y);
    lv_obj_set_style_line_width(line, 2, 0);
    lv_obj_set_style_line_color(line, color, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    return line;
}

static void load_sparkline(lv_obj_t *line, lv_point_precise_t *pts, const uint8_t *hist,
                           uint8_t n, uint8_t head)
{
    uint8_t count = n < 2 ? 2 : n;
    for (uint8_t k = 0; k < count; k++) {
        uint8_t v = 0;
        if (n > 0) {
            uint8_t src = (uint8_t)((head + 32 - n + k) % 32);
            v = hist[src];
        }
        pts[k].x = (int32_t)k * 300 / (int32_t)(count - 1);
        pts[k].y = 12 - (int32_t)v * 12 / 100;
    }
    lv_line_set_points(line, pts, count);
}

static void fmt_runtime(char *buf, size_t n, uint32_t sec)
{
    uint32_t mins = sec / 60;
    if (mins < 60) {
        snprintf(buf, n, "%u:%02u", (unsigned)mins, (unsigned)(sec % 60));
    } else {
        snprintf(buf, n, "%uh %um", (unsigned)(mins / 60), (unsigned)(mins % 60));
    }
}

static void style_card(lv_obj_t *obj, lv_color_t border_col)
{
    lv_obj_set_style_bg_color(obj, COL_BG_SURFACE, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, border_col, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, 18, 0);
    lv_obj_set_style_pad_all(obj, 14, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_color_t ink_on_accent(uint32_t hex)
{
    uint32_t r = (hex >> 16) & 255u;
    uint32_t g = (hex >> 8) & 255u;
    uint32_t b = hex & 255u;
    uint32_t y = r * 299u + g * 587u + b * 114u;
    return y > 120000u ? COL_BG_DEEP : COL_TEXT_MAIN;
}

static void set_active_page(ui_page_t page)
{
    s_ui.active_page = page;
    if (page == PAGE_DASHBOARD) {
        lv_obj_clear_flag(s_ui.page_dash, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_ui.page_ctrl, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_ui.page_dash, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_ui.page_ctrl, LV_OBJ_FLAG_HIDDEN);
    }

    const grow_stage_profile_t *p = grow_stage_profile(s_ui.state->stage);
    lv_color_t accent = lv_color_hex(p->accent_hex);

    lv_obj_set_style_bg_color(s_ui.nav_dash_btn,
                              page == PAGE_DASHBOARD ? accent : COL_BG_ELEVATED, 0);
    lv_obj_set_style_text_color(s_ui.nav_dash_btn,
                                page == PAGE_DASHBOARD ? ink_on_accent(p->accent_hex) : COL_TEXT_MAIN, 0);

    lv_obj_set_style_bg_color(s_ui.nav_ctrl_btn,
                              page == PAGE_CONTROLS ? accent : COL_BG_ELEVATED, 0);
    lv_obj_set_style_text_color(s_ui.nav_ctrl_btn,
                                page == PAGE_CONTROLS ? ink_on_accent(p->accent_hex) : COL_TEXT_MAIN, 0);
}

static void style_quick_btn(lv_obj_t *btn, bool on, lv_color_t accent)
{
    lv_obj_set_style_bg_color(btn, on ? accent : COL_BG_ELEVATED, 0);
    lv_obj_set_style_border_color(btn, on ? accent : COL_BORDER, 0);
    lv_obj_set_style_text_color(btn, on ? COL_BG_DEEP : COL_TEXT_MUTED, 0);
}

/* ---- Event handlers ---- */

static void on_nav_click(lv_event_t *e)
{
    ui_page_t target = (ui_page_t)(uintptr_t)lv_event_get_user_data(e);
    set_active_page(target);
}

static void on_quick_toggle(lv_event_t *e)
{
    uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
    grow_state_t *s = s_ui.state;
    switch (idx) {
    case 0: s->light_on    = !s->light_on;    break;
    case 1: s->exhaust_on  = !s->exhaust_on;  break;
    case 2: s->circ_fan_on = !s->circ_fan_on; break;
    case 3: grow_state_set_pump_enabled(s, !s->pump_enabled); break;
    default: break;
    }
    grow_ui_refresh();
}

static void on_stage_click(lv_event_t *e)
{
    grow_stage_t st = (grow_stage_t)(uintptr_t)lv_event_get_user_data(e);
    grow_state_set_stage(s_ui.state, st);
    set_active_page(s_ui.active_page);
    grow_ui_refresh();
}

static void on_day_step(lv_event_t *e)
{
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    grow_state_adjust_day(s_ui.state, delta);
    grow_ui_refresh();
}

static void on_subtab(lv_event_t *e)
{
    s_ui.ctrl_tab = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    grow_ui_refresh();
}

static void on_interval_step(lv_event_t *e)
{
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (code == 1 || code == -1) {
        grow_state_adjust_spray_sec(s_ui.state, code);
    } else if (code == 2) {
        grow_state_adjust_pause_min(s_ui.state, 1);
    } else if (code == -2) {
        grow_state_adjust_pause_min(s_ui.state, -1);
    }
    grow_ui_refresh();
}

static void on_switch_changed(lv_event_t *e)
{
    if (s_updating) {
        return;
    }
    lv_obj_t *sw = lv_event_get_target(e);
    bool checked = lv_obj_has_state(sw, LV_STATE_CHECKED);
    uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
    grow_state_t *s = s_ui.state;

    switch (idx) {
    case 0: s->light_on    = checked; break;
    case 1: s->exhaust_on  = checked; break;
    case 2: s->circ_fan_on = checked; break;
    case 3: grow_state_set_pump_enabled(s, checked); break;
    case 4: grow_state_set_ai_enabled(s, checked); break;
    default: break;
    }
    grow_ui_refresh();
}

static void on_light_slider(lv_event_t *e)
{
    if (s_updating) {
        return;
    }
    int32_t v = lv_slider_get_value(lv_event_get_target(e));
    s_ui.state->light_intensity = (uint8_t)v;
    s_ui.state->light_on = (v > 0);
    grow_ui_refresh();
}

static void on_exhaust_slider(lv_event_t *e)
{
    if (s_updating) {
        return;
    }
    int32_t v = lv_slider_get_value(lv_event_get_target(e));
    s_ui.state->ai_enabled = false;
    s_ui.state->exhaust_pct = (uint8_t)v;
    s_ui.state->exhaust_on = (v > 0);
    grow_ui_refresh();
}

static void on_bright_slider(lv_event_t *e)
{
    if (s_updating) {
        return;
    }
    int32_t v = lv_slider_get_value(lv_event_get_target(e));
    s_ui.state->display_brightness = (uint8_t)v;
    if (s_ui.on_brightness) {
        s_ui.on_brightness((uint8_t)v, s_ui.cb_ctx);
    }
    grow_ui_refresh();
}

/* ---- Widget helpers ---- */

static lv_obj_t *create_metric_tile(lv_obj_t *parent,
                                    int32_t x, int32_t y, int32_t w, int32_t h,
                                    const char *title,
                                    lv_color_t accent,
                                    lv_obj_t **out_val,
                                    lv_obj_t **out_bar,
                                    lv_obj_t **out_sub)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    style_card(card, COL_BORDER);

    /* Accent bar on the left edge */
    lv_obj_t *strip = lv_obj_create(card);
    lv_obj_set_pos(strip, -2, 2);
    lv_obj_set_size(strip, 5, h - 34);
    lv_obj_set_style_bg_color(strip, accent, 0);
    lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(strip, 0, 0);
    lv_obj_set_style_radius(strip, 3, 0);

    lv_obj_t *lbl_title = lv_label_create(card);
    lv_label_set_text(lbl_title, title);
    lv_obj_set_pos(lbl_title, 12, 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_title, COL_TEXT_MUTED, 0);

    lv_obj_t *lbl_val = lv_label_create(card);
    lv_label_set_text(lbl_val, "--");
    lv_obj_set_pos(lbl_val, 12, 26);
    lv_obj_set_style_text_font(lbl_val, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_val, COL_TEXT_MAIN, 0);

    lv_obj_t *lbl_sub = lv_label_create(card);
    lv_label_set_text(lbl_sub, "");
    lv_obj_set_pos(lbl_sub, 12, 74);
    lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_sub, accent, 0);

    lv_obj_t *bar = lv_bar_create(card);
    lv_obj_set_pos(bar, 12, h - 42);
    lv_obj_set_size(bar, w - 42, 10);
    lv_bar_set_range(bar, 0, 100);
    lv_obj_set_style_bg_color(bar, COL_BG_ELEVATED, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, accent, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 5, LV_PART_INDICATOR);

    if (out_val) *out_val = lbl_val;
    if (out_bar) *out_bar = bar;
    if (out_sub) *out_sub = lbl_sub;
    return card;
}

static lv_obj_t *create_quick_pill(lv_obj_t *parent, int32_t x, int32_t w,
                                   const char *label, uintptr_t toggle_idx)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, 0);
    lv_obj_set_size(btn, w, 46);
    lv_obj_set_style_radius(btn, 14, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, on_quick_toggle, LV_EVENT_CLICKED, (void *)toggle_idx);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_center(lbl);
    return btn;
}

static lv_obj_t *create_slider_row(lv_obj_t *parent, int32_t y,
                                   const char *title, lv_color_t accent,
                                   int32_t min_v, int32_t max_v,
                                   lv_event_cb_t cb,
                                   lv_obj_t **out_val_lbl)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_pos(lbl, 4, y);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl, COL_TEXT_MAIN, 0);

    lv_obj_t *val = lv_label_create(parent);
    lv_label_set_text(val, "0%");
    lv_obj_set_pos(val, 260, y);
    lv_obj_set_style_text_font(val, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(val, accent, 0);

    lv_obj_t *sl = lv_slider_create(parent);
    lv_obj_set_pos(sl, 4, y + 32);
    lv_obj_set_size(sl, 326, 16);
    lv_slider_set_range(sl, min_v, max_v);
    lv_obj_set_style_bg_color(sl, COL_BG_ELEVATED, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, accent, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, COL_TEXT_MAIN, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 6, LV_PART_KNOB);
    lv_obj_add_event_cb(sl, cb, LV_EVENT_VALUE_CHANGED, NULL);

    if (out_val_lbl) *out_val_lbl = val;
    return sl;
}

static lv_obj_t *create_switch_row(lv_obj_t *parent, int32_t y,
                                   const char *title, const char *sub,
                                   lv_color_t accent, uintptr_t idx,
                                   lv_obj_t **out_sub)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_pos(lbl, 4, y);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl, COL_TEXT_MAIN, 0);

    lv_obj_t *lbl_sub = lv_label_create(parent);
    lv_label_set_text(lbl_sub, sub);
    lv_obj_set_pos(lbl_sub, 4, y + 22);
    lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_sub, COL_TEXT_MUTED, 0);
    if (out_sub) {
        *out_sub = lbl_sub;
    }

    lv_obj_t *sw = lv_switch_create(parent);
    lv_obj_set_pos(sw, 266, y + 6);
    lv_obj_set_size(sw, 62, 32);
    lv_obj_set_style_bg_color(sw, COL_BG_ELEVATED, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, accent, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, on_switch_changed, LV_EVENT_VALUE_CHANGED, (void *)idx);
    return sw;
}

/* ---- Page builders ---- */

static void build_top_bar(lv_obj_t *root)
{
    lv_obj_t *bar = lv_obj_create(root);
    lv_obj_set_pos(bar, 16, 12);
    lv_obj_set_size(bar, 768, 56);
    lv_obj_set_style_bg_color(bar, COL_BG_SURFACE, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(bar, COL_BORDER, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_radius(bar, 16, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    /* Title */
    lv_obj_t *brand = lv_label_create(bar);
    lv_label_set_text(brand, "GROWPANEL");
    lv_obj_set_pos(brand, 18, 16);
    lv_obj_set_style_text_font(brand, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(brand, COL_TEXT_MAIN, 0);
    lv_obj_set_style_text_letter_space(brand, 2, 0);

    /* Active stage pill */
    s_ui.stage_pill = lv_obj_create(bar);
    lv_obj_set_pos(s_ui.stage_pill, 198, 12);
    lv_obj_set_size(s_ui.stage_pill, 170, 32);
    lv_obj_set_style_radius(s_ui.stage_pill, 16, 0);
    lv_obj_set_style_border_width(s_ui.stage_pill, 0, 0);
    lv_obj_set_style_pad_all(s_ui.stage_pill, 0, 0);
    lv_obj_clear_flag(s_ui.stage_pill, LV_OBJ_FLAG_SCROLLABLE);

    s_ui.stage_pill_lbl = lv_label_create(s_ui.stage_pill);
    lv_obj_set_style_text_font(s_ui.stage_pill_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.stage_pill_lbl, COL_BG_DEEP, 0);
    lv_obj_center(s_ui.stage_pill_lbl);

    /* Clock */
    s_ui.clock_lbl = lv_label_create(bar);
    lv_label_set_text(s_ui.clock_lbl, "11:25");
    lv_obj_set_pos(s_ui.clock_lbl, 398, 16);
    lv_obj_set_style_text_font(s_ui.clock_lbl, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(s_ui.clock_lbl, COL_TEXT_MUTED, 0);

    /* Navigation tabs */
    s_ui.nav_dash_btn = lv_button_create(bar);
    lv_obj_set_pos(s_ui.nav_dash_btn, 510, 9);
    lv_obj_set_size(s_ui.nav_dash_btn, 120, 38);
    lv_obj_set_style_radius(s_ui.nav_dash_btn, 12, 0);
    lv_obj_set_style_shadow_width(s_ui.nav_dash_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.nav_dash_btn, on_nav_click, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)PAGE_DASHBOARD);
    lv_obj_t *l1 = lv_label_create(s_ui.nav_dash_btn);
    lv_label_set_text(l1, "Klima");
    lv_obj_set_style_text_font(l1, &lv_font_montserrat_16, 0);
    lv_obj_center(l1);

    s_ui.nav_ctrl_btn = lv_button_create(bar);
    lv_obj_set_pos(s_ui.nav_ctrl_btn, 638, 9);
    lv_obj_set_size(s_ui.nav_ctrl_btn, 120, 38);
    lv_obj_set_style_radius(s_ui.nav_ctrl_btn, 12, 0);
    lv_obj_set_style_shadow_width(s_ui.nav_ctrl_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.nav_ctrl_btn, on_nav_click, LV_EVENT_CLICKED,
                        (void *)(uintptr_t)PAGE_CONTROLS);
    lv_obj_t *l2 = lv_label_create(s_ui.nav_ctrl_btn);
    lv_label_set_text(l2, "Einstellen");
    lv_obj_set_style_text_font(l2, &lv_font_montserrat_16, 0);
    lv_obj_center(l2);
}

static void build_dashboard_page(lv_obj_t *root)
{
    lv_obj_t *page = lv_obj_create(root);
    lv_obj_set_pos(page, 16, 80);
    lv_obj_set_size(page, 768, 388);
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 0, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    s_ui.page_dash = page;

    /* Left hero card: VPD gauge */
    lv_obj_t *vpd_card = lv_obj_create(page);
    lv_obj_set_pos(vpd_card, 0, 0);
    lv_obj_set_size(vpd_card, 276, 326);
    style_card(vpd_card, COL_BORDER);

    s_ui.vpd_hdr = lv_label_create(vpd_card);
    lv_obj_t *vpd_hdr = s_ui.vpd_hdr;
    lv_label_set_text(vpd_hdr, "VPD  BLATT-KLIMA");
    lv_obj_set_pos(vpd_hdr, 4, 0);
    lv_obj_set_style_text_font(vpd_hdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(vpd_hdr, COL_TEXT_MUTED, 0);

    s_ui.vpd_arc = lv_arc_create(vpd_card);
    lv_obj_set_size(s_ui.vpd_arc, 206, 206);
    lv_obj_align(s_ui.vpd_arc, LV_ALIGN_CENTER, 0, -4);
    lv_arc_set_rotation(s_ui.vpd_arc, 135);
    lv_arc_set_bg_angles(s_ui.vpd_arc, 0, 270);
    lv_arc_set_range(s_ui.vpd_arc, 0, 240); /* 0.00 .. 2.40 kPa * 100 */
    lv_obj_remove_style(s_ui.vpd_arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_ui.vpd_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_ui.vpd_arc, 18, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_ui.vpd_arc, 18, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_ui.vpd_arc, COL_BG_ELEVATED, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_ui.vpd_arc, COL_VPD_OK, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_ui.vpd_arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(s_ui.vpd_arc, true, LV_PART_INDICATOR);

    s_ui.vpd_val_lbl = lv_label_create(vpd_card);
    lv_obj_set_style_text_font(s_ui.vpd_val_lbl, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_ui.vpd_val_lbl, COL_TEXT_MAIN, 0);
    lv_obj_align(s_ui.vpd_val_lbl, LV_ALIGN_CENTER, 0, -14);

    lv_obj_t *vpd_unit = lv_label_create(vpd_card);
    lv_label_set_text(vpd_unit, "kPa");
    lv_obj_set_style_text_font(vpd_unit, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(vpd_unit, COL_TEXT_MUTED, 0);
    lv_obj_align(vpd_unit, LV_ALIGN_CENTER, 0, 24);

    s_ui.vpd_zone_lbl = lv_label_create(vpd_card);
    lv_obj_set_style_text_font(s_ui.vpd_zone_lbl, &lv_font_montserrat_16, 0);
    lv_obj_align(s_ui.vpd_zone_lbl, LV_ALIGN_BOTTOM_MID, 0, -34);

    s_ui.vpd_target_lbl = lv_label_create(vpd_card);
    lv_obj_set_style_text_font(s_ui.vpd_target_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.vpd_target_lbl, COL_TEXT_MUTED, 0);
    lv_obj_align(s_ui.vpd_target_lbl, LV_ALIGN_BOTTOM_LEFT, 4, 0);

    s_ui.co2_lbl = lv_label_create(vpd_card);
    lv_obj_set_style_text_font(s_ui.co2_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.co2_lbl, COL_TEXT_MUTED, 0);
    lv_obj_align(s_ui.co2_lbl, LV_ALIGN_BOTTOM_RIGHT, -4, 0);

    /* Right 2x2 grid of colorful metric tiles */
    const int32_t gx = 290;
    const int32_t tw = 232;
    const int32_t th = 156;
    const int32_t gap = 14;

    create_metric_tile(page, gx, 0, tw, th,
                       "TEMPERATUR", COL_TEMP_CORAL,
                       &s_ui.temp_val_lbl, &s_ui.temp_bar, NULL);

    create_metric_tile(page, gx + tw + gap, 0, tw, th,
                       "LUFTFEUCHTE", COL_RH_CYAN,
                       &s_ui.rh_val_lbl, &s_ui.rh_bar, NULL);

    create_metric_tile(page, gx, th + gap, tw, th,
                       "SUBSTRAT", COL_SOIL_TEAL,
                       &s_ui.soil_val_lbl, &s_ui.soil_bar, &s_ui.soil_sub_lbl);

    create_metric_tile(page, gx + tw + gap, th + gap, tw, th,
                       "LICHTZYKLUS", COL_LIGHT_AMBER,
                       &s_ui.light_val_lbl, &s_ui.light_bar, &s_ui.light_sub_lbl);

    /* Bottom quick-toggle bar */
    lv_obj_t *qbar = lv_obj_create(page);
    lv_obj_set_pos(qbar, 0, 340);
    lv_obj_set_size(qbar, 768, 48);
    lv_obj_set_style_bg_opa(qbar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(qbar, 0, 0);
    lv_obj_set_style_pad_all(qbar, 0, 0);
    lv_obj_clear_flag(qbar, LV_OBJ_FLAG_SCROLLABLE);

    const int32_t bw = 183;
    const int32_t bg = 12;
    s_ui.quick_light_btn   = create_quick_pill(qbar, 0 * (bw + bg), bw, "Licht", 0);
    s_ui.quick_exhaust_btn = create_quick_pill(qbar, 1 * (bw + bg), bw, "Abluft", 1);
    s_ui.quick_fan_btn     = create_quick_pill(qbar, 2 * (bw + bg), bw, "Umluft", 2);
    s_ui.quick_pump_btn    = create_quick_pill(qbar, 3 * (bw + bg), bw, "Bewaesserung", 3);
}

static lv_obj_t *create_step_button(lv_obj_t *parent, int32_t x, const char *label, int delta)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, -4);
    lv_obj_set_size(btn, 40, 32);
    lv_obj_set_style_radius(btn, 16, 0);
    lv_obj_set_style_bg_color(btn, COL_BG_ELEVATED, 0);
    lv_obj_set_style_text_color(btn, COL_TEXT_MAIN, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, on_day_step, LV_EVENT_CLICKED, (void *)(intptr_t)delta);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, 0);
    lv_obj_center(lbl);
    return btn;
}

static void build_controls_page(lv_obj_t *root)
{
    lv_obj_t *page = lv_obj_create(root);
    lv_obj_set_pos(page, 16, 80);
    lv_obj_set_size(page, 768, 388);
    lv_obj_set_style_bg_opa(page, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_pad_all(page, 0, 0);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    s_ui.page_ctrl = page;

    lv_obj_t *stage_card = lv_obj_create(page);
    lv_obj_set_pos(stage_card, 0, 0);
    lv_obj_set_size(stage_card, 768, 124);
    style_card(stage_card, COL_BORDER);

    lv_obj_t *st_lbl = lv_label_create(stage_card);
    lv_label_set_text(st_lbl, "EINSTELLUNGEN");
    lv_obj_set_pos(st_lbl, 4, 2);
    lv_obj_set_style_text_font(st_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(st_lbl, COL_TEXT_MUTED, 0);

    create_step_button(stage_card, 520, "-", -1);
    s_ui.day_lbl = lv_label_create(stage_card);
    lv_obj_set_pos(s_ui.day_lbl, 568, 2);
    lv_obj_set_style_text_font(s_ui.day_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_ui.day_lbl, COL_TEXT_MAIN, 0);
    create_step_button(stage_card, 660, "+", 1);

    for (int i = 0; i < GROW_STAGE_COUNT; i++) {
        const grow_stage_profile_t *p = grow_stage_profile((grow_stage_t)i);
        const int gap = 12;
        const int btn_w = (760 - gap * (GROW_STAGE_COUNT - 1)) / GROW_STAGE_COUNT;
        lv_obj_t *btn = lv_button_create(stage_card);
        lv_obj_set_pos(btn, 4 + i * (btn_w + gap), 32);
        lv_obj_set_size(btn, btn_w, 40);
        lv_obj_set_style_radius(btn, 12, 0);
        lv_obj_set_style_border_width(btn, 2, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_add_event_cb(btn, on_stage_click, LV_EVENT_CLICKED, (void *)(uintptr_t)i);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, p->name);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
        lv_obj_center(lbl);
        s_ui.stage_btns[i] = btn;
    }

    s_ui.target_lbl = lv_label_create(stage_card);
    lv_obj_set_pos(s_ui.target_lbl, 4, 78);
    lv_obj_set_style_text_font(s_ui.target_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.target_lbl, COL_TEXT_MUTED, 0);

    lv_obj_t *dim_card = lv_obj_create(page);
    lv_obj_set_pos(dim_card, 0, 136);
    lv_obj_set_size(dim_card, 376, 252);
    style_card(dim_card, COL_BORDER);

    s_ui.light_slider = create_slider_row(dim_card, 0, "LED Leistung",
                                          COL_LIGHT_AMBER, 0, 100,
                                          on_light_slider, &s_ui.light_slider_lbl);
    s_ui.exhaust_slider = create_slider_row(dim_card, 68, "Abluft Drehzahl",
                                            COL_RH_CYAN, 0, 100,
                                            on_exhaust_slider, &s_ui.exhaust_slider_lbl);
    s_ui.bright_slider = create_slider_row(dim_card, 136, "Display Helligkeit",
                                           COL_LIGHT_AMBER, 20, 255,
                                           on_bright_slider, &s_ui.bright_slider_lbl);
    s_ui.spark_light = make_sparkline(dim_card, 50, COL_LIGHT_AMBER, s_ui.spark_light_pts);
    s_ui.spark_exhaust = make_sparkline(dim_card, 118, COL_RH_CYAN, s_ui.spark_exhaust_pts);
    s_ui.spark_bright = make_sparkline(dim_card, 186, COL_LIGHT_AMBER, s_ui.spark_bright_pts);

    lv_obj_t *sw_card = lv_obj_create(page);
    lv_obj_set_pos(sw_card, 392, 136);
    lv_obj_set_size(sw_card, 376, 252);
    style_card(sw_card, COL_BORDER);

    s_ui.sub_switches_btn = lv_button_create(sw_card);
    lv_obj_set_pos(s_ui.sub_switches_btn, 0, 0);
    lv_obj_set_size(s_ui.sub_switches_btn, 100, 32);
    lv_obj_set_style_radius(s_ui.sub_switches_btn, 10, 0);
    lv_obj_set_style_shadow_width(s_ui.sub_switches_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.sub_switches_btn, on_subtab, LV_EVENT_CLICKED, (void *)(uintptr_t)0);
    lv_obj_t *sub_l = lv_label_create(s_ui.sub_switches_btn);
    lv_label_set_text(sub_l, "Schalter");
    lv_obj_set_style_text_font(sub_l, &lv_font_montserrat_14, 0);
    lv_obj_center(sub_l);

    s_ui.sub_interval_btn = lv_button_create(sw_card);
    lv_obj_set_pos(s_ui.sub_interval_btn, 106, 0);
    lv_obj_set_size(s_ui.sub_interval_btn, 148, 32);
    lv_obj_set_style_radius(s_ui.sub_interval_btn, 10, 0);
    lv_obj_set_style_shadow_width(s_ui.sub_interval_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.sub_interval_btn, on_subtab, LV_EVENT_CLICKED, (void *)(uintptr_t)1);
    lv_obj_t *sub_r = lv_label_create(s_ui.sub_interval_btn);
    lv_label_set_text(sub_r, "Zeitintervalle");
    lv_obj_set_style_text_font(sub_r, &lv_font_montserrat_14, 0);
    lv_obj_center(sub_r);

    s_ui.switch_box = lv_obj_create(sw_card);
    lv_obj_set_pos(s_ui.switch_box, 0, 40);
    lv_obj_set_size(s_ui.switch_box, 340, 180);
    lv_obj_set_style_bg_opa(s_ui.switch_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.switch_box, 0, 0);
    lv_obj_set_style_pad_all(s_ui.switch_box, 0, 0);
    lv_obj_clear_flag(s_ui.switch_box, LV_OBJ_FLAG_SCROLLABLE);

    s_ui.sw_light   = create_switch_row(s_ui.switch_box, 0,  "Hauptlicht", "an 0:00",
                                        COL_LIGHT_AMBER, 0, &s_ui.sw_light_sub);
    s_ui.sw_exhaust = create_switch_row(s_ui.switch_box, 44, "Abluft", "an 0:00",
                                        COL_RH_CYAN, 1, &s_ui.sw_exhaust_sub);
    s_ui.sw_fan     = create_switch_row(s_ui.switch_box, 88, "Umluft", "an 0:00",
                                        COL_FAN_SLATE, 2, &s_ui.sw_fan_sub);
    s_ui.sw_pump    = create_switch_row(s_ui.switch_box, 132, "Bewaesserung", "5 s an, 5 min aus",
                                        COL_SOIL_TEAL, 3, &s_ui.pump_sub_lbl);

    s_ui.interval_box = lv_obj_create(sw_card);
    lv_obj_set_pos(s_ui.interval_box, 0, 40);
    lv_obj_set_size(s_ui.interval_box, 340, 180);
    lv_obj_set_style_bg_opa(s_ui.interval_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.interval_box, 0, 0);
    lv_obj_set_style_pad_all(s_ui.interval_box, 0, 0);
    lv_obj_clear_flag(s_ui.interval_box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *spray_title = lv_label_create(s_ui.interval_box);
    lv_label_set_text(spray_title, "Spruehen");
    lv_obj_set_pos(spray_title, 4, 4);
    lv_obj_set_style_text_font(spray_title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(spray_title, COL_TEXT_MAIN, 0);

    lv_obj_t *spray_minus = lv_button_create(s_ui.interval_box);
    lv_obj_set_pos(spray_minus, 150, 0);
    lv_obj_set_size(spray_minus, 40, 32);
    lv_obj_set_style_radius(spray_minus, 16, 0);
    lv_obj_set_style_bg_color(spray_minus, COL_BG_ELEVATED, 0);
    lv_obj_set_style_shadow_width(spray_minus, 0, 0);
    lv_obj_add_event_cb(spray_minus, on_interval_step, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_t *sm = lv_label_create(spray_minus);
    lv_label_set_text(sm, "-");
    lv_obj_set_style_text_font(sm, &lv_font_montserrat_20, 0);
    lv_obj_center(sm);

    s_ui.spray_lbl = lv_label_create(s_ui.interval_box);
    lv_obj_set_pos(s_ui.spray_lbl, 198, 6);
    lv_obj_set_style_text_font(s_ui.spray_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_ui.spray_lbl, COL_SOIL_TEAL, 0);

    lv_obj_t *spray_plus = lv_button_create(s_ui.interval_box);
    lv_obj_set_pos(spray_plus, 268, 0);
    lv_obj_set_size(spray_plus, 40, 32);
    lv_obj_set_style_radius(spray_plus, 16, 0);
    lv_obj_set_style_bg_color(spray_plus, COL_BG_ELEVATED, 0);
    lv_obj_set_style_shadow_width(spray_plus, 0, 0);
    lv_obj_add_event_cb(spray_plus, on_interval_step, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_t *sp = lv_label_create(spray_plus);
    lv_label_set_text(sp, "+");
    lv_obj_set_style_text_font(sp, &lv_font_montserrat_20, 0);
    lv_obj_center(sp);

    lv_obj_t *pause_title = lv_label_create(s_ui.interval_box);
    lv_label_set_text(pause_title, "Pause");
    lv_obj_set_pos(pause_title, 4, 56);
    lv_obj_set_style_text_font(pause_title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(pause_title, COL_TEXT_MAIN, 0);

    lv_obj_t *pause_minus = lv_button_create(s_ui.interval_box);
    lv_obj_set_pos(pause_minus, 150, 52);
    lv_obj_set_size(pause_minus, 40, 32);
    lv_obj_set_style_radius(pause_minus, 16, 0);
    lv_obj_set_style_bg_color(pause_minus, COL_BG_ELEVATED, 0);
    lv_obj_set_style_shadow_width(pause_minus, 0, 0);
    lv_obj_add_event_cb(pause_minus, on_interval_step, LV_EVENT_CLICKED, (void *)(intptr_t)-2);
    lv_obj_t *pm = lv_label_create(pause_minus);
    lv_label_set_text(pm, "-");
    lv_obj_set_style_text_font(pm, &lv_font_montserrat_20, 0);
    lv_obj_center(pm);

    s_ui.pause_lbl = lv_label_create(s_ui.interval_box);
    lv_obj_set_pos(s_ui.pause_lbl, 198, 58);
    lv_obj_set_style_text_font(s_ui.pause_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(s_ui.pause_lbl, COL_SOIL_TEAL, 0);

    lv_obj_t *pause_plus = lv_button_create(s_ui.interval_box);
    lv_obj_set_pos(pause_plus, 268, 52);
    lv_obj_set_size(pause_plus, 40, 32);
    lv_obj_set_style_radius(pause_plus, 16, 0);
    lv_obj_set_style_bg_color(pause_plus, COL_BG_ELEVATED, 0);
    lv_obj_set_style_shadow_width(pause_plus, 0, 0);
    lv_obj_add_event_cb(pause_plus, on_interval_step, LV_EVENT_CLICKED, (void *)(intptr_t)2);
    lv_obj_t *pp = lv_label_create(pause_plus);
    lv_label_set_text(pp, "+");
    lv_obj_set_style_text_font(pp, &lv_font_montserrat_20, 0);
    lv_obj_center(pp);

    s_ui.interval_status_lbl = lv_label_create(s_ui.interval_box);
    lv_label_set_text(s_ui.interval_status_lbl, "Hochdruckpumpe");
    lv_obj_set_pos(s_ui.interval_status_lbl, 4, 112);
    lv_obj_set_style_text_font(s_ui.interval_status_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.interval_status_lbl, COL_TEXT_MUTED, 0);
    lv_label_set_long_mode(s_ui.interval_status_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_ui.interval_status_lbl, 320);

    s_ui.sub_ai_btn = lv_button_create(sw_card);
    lv_obj_set_pos(s_ui.sub_ai_btn, 260, 0);
    lv_obj_set_size(s_ui.sub_ai_btn, 80, 32);
    lv_obj_set_style_radius(s_ui.sub_ai_btn, 10, 0);
    lv_obj_set_style_shadow_width(s_ui.sub_ai_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.sub_ai_btn, on_subtab, LV_EVENT_CLICKED, (void *)(uintptr_t)2);
    lv_obj_t *sub_ai = lv_label_create(s_ui.sub_ai_btn);
    lv_label_set_text(sub_ai, "KI");
    lv_obj_set_style_text_font(sub_ai, &lv_font_montserrat_14, 0);
    lv_obj_center(sub_ai);

    s_ui.ai_box = lv_obj_create(sw_card);
    lv_obj_set_pos(s_ui.ai_box, 0, 40);
    lv_obj_set_size(s_ui.ai_box, 340, 180);
    lv_obj_set_style_bg_opa(s_ui.ai_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.ai_box, 0, 0);
    lv_obj_set_style_pad_all(s_ui.ai_box, 0, 0);
    lv_obj_clear_flag(s_ui.ai_box, LV_OBJ_FLAG_SCROLLABLE);
    s_ui.sw_ai = create_switch_row(s_ui.ai_box, 4, "KI-Modus", "Haelt den Phasen-VPD",
                                   COL_VPD_OK, 4, NULL);
    s_ui.ai_status_lbl = lv_label_create(s_ui.ai_box);
    lv_obj_set_pos(s_ui.ai_status_lbl, 4, 78);
    lv_obj_set_width(s_ui.ai_status_lbl, 320);
    lv_label_set_long_mode(s_ui.ai_status_lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(s_ui.ai_status_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_ui.ai_status_lbl, COL_TEXT_MUTED, 0);
}

void grow_ui_init(const grow_ui_config_t *cfg)
{
    memset(&s_ui, 0, sizeof(s_ui));
    s_ui.state         = cfg->state;
    s_ui.on_brightness = cfg->on_brightness;
    s_ui.cb_ctx        = cfg->cb_ctx;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, COL_BG_DEEP, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    build_top_bar(scr);
    build_dashboard_page(scr);
    build_controls_page(scr);

    set_active_page(PAGE_DASHBOARD);
    grow_ui_refresh();
}

void grow_ui_refresh(void)
{
    if (s_updating) {
        return;
    }
    s_updating = true;

    const grow_state_t *s = s_ui.state;
    const grow_stage_profile_t *p = grow_stage_profile(s->stage);
    lv_color_t stage_col = lv_color_hex(p->accent_hex);

    char buf[48];

    /* Top bar */
    lv_obj_set_style_bg_color(s_ui.stage_pill, stage_col, 0);
    lv_obj_set_style_text_color(s_ui.stage_pill_lbl, ink_on_accent(p->accent_hex), 0);
    snprintf(buf, sizeof(buf), "%s  Tag %u", p->name, (unsigned)s->day_in_stage);
    lv_label_set_text(s_ui.stage_pill_lbl, buf);

    snprintf(buf, sizeof(buf), "%02u:%02u",
             (unsigned)(s->cycle_minute / 60),
             (unsigned)(s->cycle_minute % 60));
    lv_label_set_text(s_ui.clock_lbl, buf);

    /* VPD hero */
    int32_t vpd_c = (int32_t)(s->vpd_kpa * 100.0f + 0.5f);
    if (vpd_c > 240) vpd_c = 240;
    lv_arc_set_value(s_ui.vpd_arc, vpd_c);

    lv_color_t vpd_col = COL_VPD_OK;
    const char *zone_txt = "OPTIMAL";
    switch (grow_classify_vpd(s)) {
    case GROW_VPD_LOW:
        vpd_col  = COL_VPD_LOW;
        zone_txt = "ZU FEUCHT";
        break;
    case GROW_VPD_HIGH:
        vpd_col  = COL_VPD_HIGH;
        zone_txt = "ZU TROCKEN";
        break;
    case GROW_VPD_OPTIMAL:
    default:
        vpd_col  = stage_col;
        zone_txt = "OPTIMAL";
        break;
    }
    lv_obj_set_style_arc_color(s_ui.vpd_arc, vpd_col, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(s_ui.vpd_zone_lbl, vpd_col, 0);
    lv_label_set_text(s_ui.vpd_zone_lbl, zone_txt);

    snprintf(buf, sizeof(buf), "%.2f", (double)s->vpd_kpa);
    lv_label_set_text(s_ui.vpd_val_lbl, buf);

    snprintf(buf, sizeof(buf), "Ziel %.2f-%.2f",
             (double)p->vpd_min_kpa, (double)p->vpd_max_kpa);
    lv_label_set_text(s_ui.vpd_target_lbl, buf);

    snprintf(buf, sizeof(buf), "CO2 %u ppm", (unsigned)s->co2_ppm);
    lv_label_set_text(s_ui.co2_lbl, buf);

    /* Metric tiles */
    snprintf(buf, sizeof(buf), "%.1f C", (double)s->temp_c);
    lv_label_set_text(s_ui.temp_val_lbl, buf);
    int32_t temp_pct = (int32_t)((s->temp_c - 15.0f) * 100.0f / 20.0f);
    if (temp_pct < 0) temp_pct = 0;
    if (temp_pct > 100) temp_pct = 100;
    lv_bar_set_value(s_ui.temp_bar, temp_pct, LV_ANIM_OFF);

    snprintf(buf, sizeof(buf), "%.0f %%", (double)s->humidity_pct);
    lv_label_set_text(s_ui.rh_val_lbl, buf);
    lv_bar_set_value(s_ui.rh_bar, (int32_t)s->humidity_pct, LV_ANIM_OFF);

    snprintf(buf, sizeof(buf), "%.0f %%", (double)s->soil_moisture_pct);
    lv_label_set_text(s_ui.soil_val_lbl, buf);
    lv_bar_set_value(s_ui.soil_bar, (int32_t)s->soil_moisture_pct, LV_ANIM_OFF);
    if (s->pump_on) {
        lv_label_set_text(s_ui.soil_sub_lbl, "Sprueht...");
    } else if (s->pump_enabled && s->soil_moisture_pct >= 82.0f) {
        lv_label_set_text(s_ui.soil_sub_lbl, "Pause, voll");
    } else if (s->pump_enabled) {
        lv_label_set_text(s_ui.soil_sub_lbl, "Pause");
    } else if (s->soil_moisture_pct < 45.0f) {
        lv_label_set_text(s_ui.soil_sub_lbl, "Bald giessen");
    } else {
        lv_label_set_text(s_ui.soil_sub_lbl, "Feuchte gut");
    }

    snprintf(buf, sizeof(buf), "%u %%", s->light_on ? (unsigned)s->light_intensity : 0U);
    lv_label_set_text(s_ui.light_val_lbl, buf);
    lv_bar_set_value(s_ui.light_bar, s->light_on ? s->light_intensity : 0, LV_ANIM_OFF);
    snprintf(buf, sizeof(buf), "%s  %s",
             p->schedule_label, s->light_on ? "AN" : "NACHT");
    lv_label_set_text(s_ui.light_sub_lbl, buf);

    /* Quick toggle pills */
    style_quick_btn(s_ui.quick_light_btn,   s->light_on,    COL_LIGHT_AMBER);
    style_quick_btn(s_ui.quick_exhaust_btn, s->exhaust_on,  COL_RH_CYAN);
    style_quick_btn(s_ui.quick_fan_btn,     s->circ_fan_on, COL_FAN_SLATE);
    style_quick_btn(s_ui.quick_pump_btn,    s->pump_enabled, COL_SOIL_TEAL);

    /* Controls page */
    for (int i = 0; i < GROW_STAGE_COUNT; i++) {
        const grow_stage_profile_t *sp = grow_stage_profile((grow_stage_t)i);
        lv_color_t sc = lv_color_hex(sp->accent_hex);
        bool sel = (s->stage == (grow_stage_t)i);
        lv_obj_set_style_bg_color(s_ui.stage_btns[i], sel ? sc : COL_BG_ELEVATED, 0);
        lv_obj_set_style_border_color(s_ui.stage_btns[i], sc, 0);
        lv_obj_set_style_text_color(s_ui.stage_btns[i], sel ? ink_on_accent(sp->accent_hex) : COL_TEXT_MAIN, 0);
    }

    lv_slider_set_value(s_ui.light_slider, s->light_intensity, LV_ANIM_OFF);
    snprintf(buf, sizeof(buf), "%u %%", (unsigned)s->light_intensity);
    lv_label_set_text(s_ui.light_slider_lbl, buf);

    lv_slider_set_value(s_ui.exhaust_slider, s->exhaust_pct, LV_ANIM_OFF);
    snprintf(buf, sizeof(buf), "%u %%", (unsigned)s->exhaust_pct);
    lv_label_set_text(s_ui.exhaust_slider_lbl, buf);

    lv_slider_set_value(s_ui.bright_slider, s->display_brightness, LV_ANIM_OFF);
    snprintf(buf, sizeof(buf), "%u %%", (unsigned)((s->display_brightness * 100U) / 255U));
    lv_label_set_text(s_ui.bright_slider_lbl, buf);

    if (s->light_on)    lv_obj_add_state(s_ui.sw_light, LV_STATE_CHECKED);
    else                lv_obj_clear_state(s_ui.sw_light, LV_STATE_CHECKED);

    if (s->exhaust_on)  lv_obj_add_state(s_ui.sw_exhaust, LV_STATE_CHECKED);
    else                lv_obj_clear_state(s_ui.sw_exhaust, LV_STATE_CHECKED);

    if (s->circ_fan_on) lv_obj_add_state(s_ui.sw_fan, LV_STATE_CHECKED);
    else                lv_obj_clear_state(s_ui.sw_fan, LV_STATE_CHECKED);

    if (s->pump_enabled) lv_obj_add_state(s_ui.sw_pump, LV_STATE_CHECKED);
    else                 lv_obj_clear_state(s_ui.sw_pump, LV_STATE_CHECKED);

    {
        char rt[16];
        fmt_runtime(rt, sizeof(rt), s->light_on_s);
        snprintf(buf, sizeof(buf), "an %s", rt);
        lv_label_set_text(s_ui.sw_light_sub, buf);
        fmt_runtime(rt, sizeof(rt), s->exhaust_on_s);
        snprintf(buf, sizeof(buf), "an %s", rt);
        lv_label_set_text(s_ui.sw_exhaust_sub, buf);
        fmt_runtime(rt, sizeof(rt), s->fan_on_s);
        snprintf(buf, sizeof(buf), "an %s", rt);
        lv_label_set_text(s_ui.sw_fan_sub, buf);
        snprintf(buf, sizeof(buf), "%u Stosse, %us",
                 (unsigned)s->spray_count, (unsigned)s->spray_on_s);
        lv_label_set_text(s_ui.pump_sub_lbl, buf);
    }
    load_sparkline(s_ui.spark_light, s_ui.spark_light_pts, s->hist_light, s->hist_n, s->hist_i);
    load_sparkline(s_ui.spark_exhaust, s_ui.spark_exhaust_pts, s->hist_exhaust, s->hist_n, s->hist_i);
    load_sparkline(s_ui.spark_bright, s_ui.spark_bright_pts, s->hist_bright, s->hist_n, s->hist_i);

    lv_obj_t *tabs[3] = { s_ui.sub_switches_btn, s_ui.sub_interval_btn, s_ui.sub_ai_btn };
    lv_obj_t *panes[3] = { s_ui.switch_box, s_ui.interval_box, s_ui.ai_box };
    for (int i = 0; i < 3; i++) {
        bool on = s_ui.ctrl_tab == (uint8_t)i;
        lv_obj_set_style_bg_color(tabs[i], on ? stage_col : COL_BG_ELEVATED, 0);
        lv_obj_set_style_text_color(tabs[i], on ? ink_on_accent(p->accent_hex) : COL_TEXT_MAIN, 0);
        if (on) lv_obj_clear_flag(panes[i], LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(panes[i], LV_OBJ_FLAG_HIDDEN);
    }
    snprintf(buf, sizeof(buf), "%u s", (unsigned)s->pump_spray_sec);
    lv_label_set_text(s_ui.spray_lbl, buf);
    snprintf(buf, sizeof(buf), "%u min", (unsigned)(s->pump_pause_sec / 60));
    lv_label_set_text(s_ui.pause_lbl, buf);
    if (!s->pump_enabled) {
        snprintf(buf, sizeof(buf), "%u s spruehen, dann %u min aus",
                 (unsigned)s->pump_spray_sec, (unsigned)(s->pump_pause_sec / 60));
    } else if (s->soil_moisture_pct >= 82.0f) {
        snprintf(buf, sizeof(buf), "Stopp bei 82%%, Substrat voll");
    } else if (s->pump_spraying) {
        snprintf(buf, sizeof(buf), "Sprueht noch %u s", (unsigned)s->pump_phase_left);
    } else {
        unsigned left = s->pump_phase_left;
        snprintf(buf, sizeof(buf), "Pause noch %u:%02u", left / 60, left % 60);
    }
    lv_label_set_text(s_ui.interval_status_lbl, buf);

    if (s->ai_enabled) lv_obj_add_state(s_ui.sw_ai, LV_STATE_CHECKED);
    else               lv_obj_clear_state(s_ui.sw_ai, LV_STATE_CHECKED);
    lv_label_set_text(s_ui.vpd_hdr, s->ai_enabled ? "VPD  KI-MODUS" : "VPD  BLATT-KLIMA");
    {
        const float goal = (p->vpd_min_kpa + p->vpd_max_kpa) * 0.5f;
        if (!s->ai_enabled) {
            snprintf(buf, sizeof(buf), "Ziel %.2f kPa. Schieber beendet KI.", (double)goal);
        } else if (s->ai_samples < 12) {
            snprintf(buf, sizeof(buf), "Lernt. Abluft %u %%. %u Korr.",
                     (unsigned)s->exhaust_pct, (unsigned)s->ai_moves);
        } else {
            snprintf(buf, sizeof(buf), "Haelt %.2f. Abluft %u %%. %u Korr.",
                     (double)goal, (unsigned)s->exhaust_pct, (unsigned)s->ai_moves);
        }
        lv_label_set_text(s_ui.ai_status_lbl, buf);
    }

    snprintf(buf, sizeof(buf), "Tag %u", (unsigned)s->day_in_stage);
    lv_label_set_text(s_ui.day_lbl, buf);
    snprintf(buf, sizeof(buf), "Ziel %.0f C   %.0f %%   VPD %.2f-%.2f   %s",
             (double)p->target_temp_c, (double)p->target_rh_pct,
             (double)p->vpd_min_kpa, (double)p->vpd_max_kpa, p->schedule_label);
    lv_label_set_text(s_ui.target_lbl, buf);

    s_updating = false;
}
