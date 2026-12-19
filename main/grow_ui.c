#include "grow_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_log.h"
#include "lvgl.h"
#include "nvs.h"

#include "grow_link.h"
#include "grow_bt.h"

#define COL_BG        lv_color_hex(0x080A10)
#define COL_SURFACE   lv_color_hex(0x12151C)
#define COL_ELEV      lv_color_hex(0x1A1E28)
#define COL_BORDER    lv_color_hex(0x2C3342)
#define COL_TEXT      lv_color_hex(0xEEF2F6)
#define COL_MUTED     lv_color_hex(0x93A0B3)
#define COL_TEMP      lv_color_hex(0xC16B64)
#define COL_RH        lv_color_hex(0x6E92B0)
#define COL_SOIL      lv_color_hex(0xA07850)
#define COL_LIGHT     lv_color_hex(0xC6B15E)
#define COL_FAN       lv_color_hex(0x8A96A3)
#define COL_VPD       lv_color_hex(0xB08980)
#define COL_PH        lv_color_hex(0x9C615C)
#define COL_EC        lv_color_hex(0xA39B62)
#define COL_NOTES     lv_color_hex(0x8F959E)
#define COL_ALARM     lv_color_hex(0xE15B54)
#define COL_CHART_BG  lv_color_hex(0x0C0F14)

#define HIST_N 32
#define CAL_MAX 24

typedef enum {
    PAGE_OVERVIEW = 0,
    PAGE_SETTINGS,
    PAGE_NOTES,
    PAGE_CALENDAR,
} ui_page_t;

typedef struct {
    char key[11];
    char text[48];
} cal_item_t;

typedef struct {
    lv_obj_t *arc;
    lv_obj_t *value;
    lv_obj_t *sub;
    int min;
    int max;
} dial_t;

typedef struct {
    grow_state_t *state;
    grow_ui_brightness_cb_t on_brightness;
    void *cb_ctx;
    ui_page_t page;

    lv_obj_t *stage_pill;
    lv_obj_t *stage_lbl;
    lv_obj_t *notes_btn;
    lv_obj_t *clock_lbl;
    lv_obj_t *cal_btn;
    lv_obj_t *overview_btn;
    lv_obj_t *gear_btn;

    lv_obj_t *page_overview;
    lv_obj_t *page_settings;
    lv_obj_t *page_notes;
    lv_obj_t *page_calendar;

    lv_obj_t *chip_level;
    lv_obj_t *temp_val;
    lv_obj_t *rh_val;
    lv_obj_t *soil_val;
    lv_obj_t *light_val;
    lv_obj_t *vpd_val;
    lv_obj_t *vpd_zone;
    lv_obj_t *vpd_ziel;
    lv_obj_t *wx_lbl;
    lv_obj_t *ph_val;
    lv_obj_t *ph_ziel;
    lv_obj_t *ec_val;
    lv_obj_t *ec_ziel;
    lv_obj_t *chart_temp;
    lv_obj_t *chart_rh;
    lv_obj_t *chart_soil;
    lv_obj_t *chart_lux;
    lv_obj_t *chart_ph;
    lv_obj_t *chart_ec;
    lv_obj_t *chart_climate;
    lv_chart_series_t *ser_temp;
    lv_chart_series_t *ser_rh;
    lv_chart_series_t *ser_soil;
    lv_chart_series_t *ser_lux;
    lv_chart_series_t *ser_ph;
    lv_chart_series_t *ser_ec;
    lv_chart_series_t *ser_cl_temp;
    lv_chart_series_t *ser_cl_rh;
    lv_chart_series_t *ser_cl_vpd;

    lv_obj_t *dev_light;
    lv_obj_t *dev_pump;
    lv_obj_t *dev_fan;
    lv_obj_t *dev_exhaust;
    lv_obj_t *light_state;
    lv_obj_t *pump_state;
    lv_obj_t *fan_state;
    lv_obj_t *ex_state;
    lv_obj_t *spray_state;
    lv_obj_t *pause_state;
    lv_obj_t *ring_light;
    lv_obj_t *ring_ex;
    lv_obj_t *ring_fan;
    lv_obj_t *ring_spray;
    lv_obj_t *ring_pause;

    lv_obj_t *day_lbl;
    lv_obj_t *target_lbl;
    lv_obj_t *phase_btn[GROW_STAGE_COUNT];
    dial_t dial_led;
    dial_t dial_ex;
    dial_t dial_pump;
    dial_t dial_fan;
    dial_t dial_lv;
    dial_t dial_root;
    dial_t dial_bar;
    dial_t dial_ph;
    dial_t dial_ec;
    dial_t dial_br;
    lv_obj_t *stat_led;
    lv_obj_t *stat_ex;
    lv_obj_t *stat_pump;
    lv_obj_t *stat_fan;
    lv_obj_t *stat_lv;
    lv_obj_t *stat_root;
    lv_obj_t *stat_bar;
    lv_obj_t *stat_ph;
    lv_obj_t *stat_ec;
    lv_obj_t *stat_br;
    lv_obj_t *lv_box;
    lv_obj_t *dry_row;
    lv_obj_t *dry_stat;
    lv_obj_t *sw_dry;
    lv_obj_t *spray_lbl;
    lv_obj_t *pause_lbl;
    lv_obj_t *interval_lbl;
    lv_obj_t *sw_ai;
    lv_obj_t *ai_lbl;
    lv_obj_t *sw_wifi;
    lv_obj_t *wifi_stat;
    lv_obj_t *wifi_panel;
    lv_obj_t *wifi_scan_btn;
    lv_obj_t *wifi_list;
    lv_obj_t *wifi_msg;
    lv_obj_t *wifi_pass;
    lv_obj_t *sw_bt;
    lv_obj_t *bt_stat;
    lv_obj_t *note_pad;
    lv_obj_t *keyboard;
    lv_obj_t *cal_title;
    lv_obj_t *cal_grid;
    lv_obj_t *cal_day_title;
    lv_obj_t *cal_list;
    lv_obj_t *cal_input;

    int cal_year;
    int cal_month;
    int cal_sel_day;
    char wifi_pick[33];
    char wifi_ssid[12][33];
    int wifi_seen;
    bool wifi_was_scanning;
    bool bt_on;
    cal_item_t cal[CAL_MAX];
    int cal_n;
} grow_ui_t;

static grow_ui_t s_ui;
static bool s_updating;
static const char *TAG = "growui";

static const char *k_months[] = {
    "Januar", "Februar", "Maerz", "April", "Mai", "Juni",
    "Juli", "August", "September", "Oktober", "November", "Dezember"
};
static const char *k_months_short[] = {
    "Jan", "Feb", "Mae", "Apr", "Mai", "Jun",
    "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"
};

static lv_color_t ink_on(uint32_t hex)
{
    uint32_t r = (hex >> 16) & 255u;
    uint32_t g = (hex >> 8) & 255u;
    uint32_t b = hex & 255u;
    uint32_t y = r * 299u + g * 587u + b * 114u;
    return y > 120000u ? lv_color_hex(0x120910) : lv_color_hex(0xF4F1F6);
}

static void style_card(lv_obj_t *obj)
{
    lv_obj_set_style_bg_color(obj, COL_SURFACE, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, COL_BORDER, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, 14, 0);
    lv_obj_set_style_pad_all(obj, 8, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, font, 0);
    lv_obj_set_style_text_color(lbl, color, 0);
    return lbl;
}

static lv_obj_t *make_chart(lv_obj_t *parent, int32_t w, int32_t h, bool framed)
{
    lv_obj_t *chart = lv_chart_create(parent);
    lv_obj_set_size(chart, w, h);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, HIST_N);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_obj_set_style_bg_color(chart, framed ? COL_CHART_BG : COL_SURFACE, 0);
    lv_obj_set_style_bg_opa(chart, framed ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chart, framed ? 1 : 0, 0);
    lv_obj_set_style_border_color(chart, COL_BORDER, 0);
    lv_obj_set_style_radius(chart, framed ? 8 : 0, 0);
    lv_obj_set_style_pad_all(chart, 2, 0);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_clear_flag(chart, LV_OBJ_FLAG_CLICKABLE);
    return chart;
}

static void fill_chart(lv_obj_t *chart, lv_chart_series_t *ser, const uint8_t *hist, uint8_t n, uint8_t head)
{
    for (uint8_t k = 0; k < HIST_N; k++) {
        int32_t v = 0;
        if (n > 0) {
            uint8_t src_i = (k < (HIST_N - n)) ? 0 : (uint8_t)(k - (HIST_N - n));
            uint8_t src = (uint8_t)((head + HIST_N - n + src_i) % HIST_N);
            v = hist[src];
        }
        lv_chart_set_value_by_id(chart, ser, k, v);
    }
    lv_chart_refresh(chart);
}

static void fmt_dur(char *buf, size_t n, uint32_t sec)
{
    uint32_t mins = sec / 60;
    if (mins < 60) {
        snprintf(buf, n, "%u:%02u", (unsigned)mins, (unsigned)(sec % 60));
    } else {
        snprintf(buf, n, "%uh %um", (unsigned)(mins / 60), (unsigned)(mins % 60));
    }
}

static void set_hidden(lv_obj_t *obj, bool hidden)
{
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

static void show_page(ui_page_t page)
{
    s_ui.page = page;
    set_hidden(s_ui.page_overview, page != PAGE_OVERVIEW);
    set_hidden(s_ui.page_settings, page != PAGE_SETTINGS);
    set_hidden(s_ui.page_notes, page != PAGE_NOTES);
    set_hidden(s_ui.page_calendar, page != PAGE_CALENDAR);
    if (s_ui.keyboard) {
        lv_obj_add_flag(s_ui.keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

static void on_nav(lv_event_t *e)
{
    show_page((ui_page_t)(uintptr_t)lv_event_get_user_data(e));
    grow_ui_refresh();
}

static void save_notes(void)
{
    nvs_handle_t nvs;
    if (nvs_open("growui", NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    nvs_set_str(nvs, "notes", lv_textarea_get_text(s_ui.note_pad));
    nvs_commit(nvs);
    nvs_close(nvs);
}

static void save_calendar(void)
{
    nvs_handle_t nvs;
    if (nvs_open("growui", NVS_READWRITE, &nvs) != ESP_OK) {
        return;
    }
    char blob[CAL_MAX * 64];
    size_t used = 0;
    blob[0] = 0;
    for (int i = 0; i < s_ui.cal_n; i++) {
        int n = snprintf(blob + used, sizeof(blob) - used, "%s|%s\n", s_ui.cal[i].key, s_ui.cal[i].text);
        if (n < 0 || (size_t)n >= sizeof(blob) - used) {
            break;
        }
        used += (size_t)n;
    }
    nvs_set_str(nvs, "cal", blob);
    nvs_commit(nvs);
    nvs_close(nvs);
}

static void load_store(void)
{
    nvs_handle_t nvs;
    if (nvs_open("growui", NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    char notes[512];
    size_t len = sizeof(notes);
    if (nvs_get_str(nvs, "notes", notes, &len) == ESP_OK) {
        lv_textarea_set_text(s_ui.note_pad, notes);
    }
    char blob[CAL_MAX * 64];
    len = sizeof(blob);
    if (nvs_get_str(nvs, "cal", blob, &len) == ESP_OK) {
        char *save = NULL;
        for (char *line = strtok_r(blob, "\n", &save); line && s_ui.cal_n < CAL_MAX; line = strtok_r(NULL, "\n", &save)) {
            char *bar = strchr(line, '|');
            if (!bar) {
                continue;
            }
            *bar = 0;
            strncpy(s_ui.cal[s_ui.cal_n].key, line, sizeof(s_ui.cal[0].key) - 1);
            strncpy(s_ui.cal[s_ui.cal_n].text, bar + 1, sizeof(s_ui.cal[0].text) - 1);
            s_ui.cal_n++;
        }
    }
    nvs_close(nvs);
}

static void keyboard_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_obj_add_flag(s_ui.keyboard, LV_OBJ_FLAG_HIDDEN);
        if (lv_keyboard_get_textarea(s_ui.keyboard) == s_ui.note_pad) {
            save_notes();
        }
    }
}

static void textarea_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta = lv_event_get_target(e);
    if (code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(s_ui.keyboard, ta);
        lv_obj_clear_flag(s_ui.keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_ui.keyboard);
    } else if (code == LV_EVENT_DEFOCUSED && ta == s_ui.note_pad) {
        save_notes();
    }
}

static void paint_calendar(void);

static void on_cal_day(lv_event_t *e)
{
    s_ui.cal_sel_day = (int)(intptr_t)lv_event_get_user_data(e);
    paint_calendar();
}

static void on_cal_del(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= s_ui.cal_n) {
        return;
    }
    memmove(&s_ui.cal[idx], &s_ui.cal[idx + 1], (size_t)(s_ui.cal_n - idx - 1) * sizeof(cal_item_t));
    s_ui.cal_n--;
    save_calendar();
    paint_calendar();
}

static void cal_key(char *buf, size_t n, int year, int month, int day)
{
    snprintf(buf, n, "%04d-%02d-%02d", year, month, day);
}

static int days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int d = days[month - 1];
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) {
        d = 29;
    }
    return d;
}

static void paint_calendar(void)
{
    if (!s_ui.cal_grid) {
        return;
    }
    const grow_stage_profile_t *p = grow_stage_profile(s_ui.state->stage);
    char buf[40];
    snprintf(buf, sizeof(buf), "%s %d", k_months[s_ui.cal_month - 1], s_ui.cal_year);
    lv_label_set_text(s_ui.cal_title, buf);
    snprintf(buf, sizeof(buf), "%d. %s %d", s_ui.cal_sel_day, k_months[s_ui.cal_month - 1], s_ui.cal_year);
    lv_label_set_text(s_ui.cal_day_title, buf);

    lv_obj_clean(s_ui.cal_grid);
    static const char *wd[] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
    for (int i = 0; i < 7; i++) {
        lv_obj_t *lbl = make_label(s_ui.cal_grid, wd[i], &lv_font_montserrat_12, COL_MUTED);
        lv_obj_set_grid_cell(lbl, LV_GRID_ALIGN_CENTER, i, 1, LV_GRID_ALIGN_CENTER, 0, 1);
    }

    struct tm first = {0};
    first.tm_year = s_ui.cal_year - 1900;
    first.tm_mon = s_ui.cal_month - 1;
    first.tm_mday = 1;
    mktime(&first);
    int start = (first.tm_wday + 6) % 7;
    int count = days_in_month(s_ui.cal_year, s_ui.cal_month);
    time_t now = time(NULL);
    struct tm today;
    localtime_r(&now, &today);

    for (int day = 1; day <= count; day++) {
        int slot = start + day - 1;
        int col = slot % 7;
        int row = 1 + slot / 7;
        lv_obj_t *btn = lv_button_create(s_ui.cal_grid);
        lv_obj_set_size(btn, 36, 28);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_set_style_bg_color(btn, COL_ELEV, 0);
        bool selected = day == s_ui.cal_sel_day;
        if (selected) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(p->accent_hex), 0);
        }
        lv_obj_set_grid_cell(btn, LV_GRID_ALIGN_CENTER, col, 1, LV_GRID_ALIGN_CENTER, row, 1);
        lv_obj_add_event_cb(btn, on_cal_day, LV_EVENT_CLICKED, (void *)(intptr_t)day);
        snprintf(buf, sizeof(buf), "%d", day);
        lv_obj_t *lbl = make_label(btn, buf, &lv_font_montserrat_12,
                                   selected ? ink_on(p->accent_hex) : COL_TEXT);
        lv_obj_center(lbl);
        if (today.tm_year + 1900 == s_ui.cal_year && today.tm_mon + 1 == s_ui.cal_month && today.tm_mday == day) {
            lv_obj_set_style_border_width(btn, 1, 0);
            lv_obj_set_style_border_color(btn, COL_LIGHT, 0);
        }
    }

    lv_obj_clean(s_ui.cal_list);
    char key[11];
    cal_key(key, sizeof(key), s_ui.cal_year, s_ui.cal_month, s_ui.cal_sel_day);
    int shown = 0;
    for (int i = 0; i < s_ui.cal_n; i++) {
        if (strcmp(s_ui.cal[i].key, key) != 0) {
            continue;
        }
        lv_obj_t *row = lv_obj_create(s_ui.cal_list);
        lv_obj_set_size(row, lv_pct(100), 32);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *txt = make_label(row, s_ui.cal[i].text, &lv_font_montserrat_14, COL_TEXT);
        lv_obj_align(txt, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t *del = lv_button_create(row);
        lv_obj_set_size(del, 28, 28);
        lv_obj_align(del, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_style_bg_color(del, lv_color_hex(0x2A1828), 0);
        lv_obj_add_event_cb(del, on_cal_del, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *x = make_label(del, "x", &lv_font_montserrat_14, COL_TEXT);
        lv_obj_center(x);
        shown++;
    }
    if (shown == 0) {
        make_label(s_ui.cal_list, "Keine Termine", &lv_font_montserrat_14, COL_MUTED);
    }
}

static void on_cal_month(lv_event_t *e)
{
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    s_ui.cal_month += delta;
    if (s_ui.cal_month < 1) {
        s_ui.cal_month = 12;
        s_ui.cal_year--;
    } else if (s_ui.cal_month > 12) {
        s_ui.cal_month = 1;
        s_ui.cal_year++;
    }
    int maxd = days_in_month(s_ui.cal_year, s_ui.cal_month);
    if (s_ui.cal_sel_day > maxd) {
        s_ui.cal_sel_day = maxd;
    }
    paint_calendar();
}

static void on_cal_add(lv_event_t *e)
{
    (void)e;
    const char *text = lv_textarea_get_text(s_ui.cal_input);
    if (!text || !text[0] || s_ui.cal_n >= CAL_MAX) {
        return;
    }
    cal_key(s_ui.cal[s_ui.cal_n].key, sizeof(s_ui.cal[0].key), s_ui.cal_year, s_ui.cal_month, s_ui.cal_sel_day);
    strncpy(s_ui.cal[s_ui.cal_n].text, text, sizeof(s_ui.cal[0].text) - 1);
    s_ui.cal_n++;
    lv_textarea_set_text(s_ui.cal_input, "");
    save_calendar();
    paint_calendar();
}

static void on_day_step(lv_event_t *e)
{
    grow_state_adjust_day(s_ui.state, (int)(intptr_t)lv_event_get_user_data(e));
    grow_ui_refresh();
}

static void on_stage(lv_event_t *e)
{
    grow_state_set_stage(s_ui.state, (grow_stage_t)(uintptr_t)lv_event_get_user_data(e));
    grow_ui_refresh();
}

static void on_dev(lv_event_t *e)
{
    uintptr_t id = (uintptr_t)lv_event_get_user_data(e);
    grow_state_t *s = s_ui.state;
    if (id == 0) {
        s->light_on = !s->light_on;
    } else if (id == 1) {
        grow_state_set_pump_enabled(s, !s->pump_enabled);
    } else if (id == 2) {
        s->circ_fan_on = !s->circ_fan_on;
    } else if (id == 3) {
        s->ai_enabled = false;
        s->exhaust_on = !s->exhaust_on;
    }
    grow_ui_refresh();
}

static void on_dial(lv_event_t *e)
{
    dial_t *dial = lv_event_get_user_data(e);
    int value = lv_arc_get_value(dial->arc);
    grow_state_t *s = s_ui.state;
    if (dial == &s_ui.dial_led) {
        grow_state_set_light_pct(s, (uint8_t)value);
    } else if (dial == &s_ui.dial_ex) {
        grow_state_set_exhaust_pct(s, (uint8_t)value);
    } else if (dial == &s_ui.dial_lv) {
        s->min_level_pct = (uint8_t)value;
    } else if (dial == &s_ui.dial_root) {
        s->root_target_c = (uint8_t)value;
    } else if (dial == &s_ui.dial_bar) {
        s->bar_target_x10 = (uint8_t)value;
    } else if (dial == &s_ui.dial_ph) {
        s->ph_target_x10 = (uint8_t)value;
    } else if (dial == &s_ui.dial_ec) {
        s->ec_target_x10 = (uint8_t)value;
    } else if (dial == &s_ui.dial_br) {
        s->display_brightness = (uint8_t)value;
        if (s_ui.on_brightness) {
            s_ui.on_brightness(s->display_brightness, s_ui.cb_ctx);
        }
    }
    grow_ui_refresh();
}

static void on_dial_toggle(lv_event_t *e)
{
    dial_t *dial = lv_event_get_user_data(e);
    grow_state_t *s = s_ui.state;
    if (dial == &s_ui.dial_led) {
        s->light_on = !s->light_on;
    } else if (dial == &s_ui.dial_ex) {
        s->ai_enabled = false;
        s->exhaust_on = !s->exhaust_on;
    } else if (dial == &s_ui.dial_fan) {
        s->circ_fan_on = !s->circ_fan_on;
    } else if (dial == &s_ui.dial_pump) {
        grow_state_set_pump_enabled(s, !s->pump_enabled);
    }
    grow_ui_refresh();
}

static void on_switch(lv_event_t *e)
{
    lv_obj_t *sw = lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    if (sw == s_ui.sw_dry) {
        s_ui.state->dry_armed = on;
        if (!on) {
            s_ui.state->dry_trip = false;
            s_ui.state->dry_low_s = 0;
        }
    } else if (sw == s_ui.sw_ai) {
        grow_state_set_ai_enabled(s_ui.state, on);
    } else if (sw == s_ui.sw_wifi) {
        grow_link_wifi_set_enabled(on);
    } else if (sw == s_ui.sw_bt) {
        s_ui.bt_on = on;
        grow_bt_set_visible(on);
    }
    grow_ui_refresh();
}

static void on_interval(lv_event_t *e)
{
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    if (code == 1 || code == -1) {
        grow_state_adjust_spray_sec(s_ui.state, code);
    } else {
        grow_state_adjust_pause_min(s_ui.state, code > 0 ? 1 : -1);
    }
    grow_ui_refresh();
}

static void paint_wifi_list(void);

static void on_wifi_scan(lv_event_t *e)
{
    (void)e;
    grow_link_wifi_scan();
    grow_ui_refresh();
}

static void on_wifi_pick(lv_event_t *e)
{
    const char *ssid = lv_event_get_user_data(e);
    if (!ssid) {
        return;
    }
    strncpy(s_ui.wifi_pick, ssid, sizeof(s_ui.wifi_pick) - 1);
    paint_wifi_list();
}

static void on_wifi_join(lv_event_t *e)
{
    (void)e;
    const char *pass = s_ui.wifi_pass ? lv_textarea_get_text(s_ui.wifi_pass) : "";
    if (s_ui.wifi_pick[0] == 0) {
        return;
    }
    if (pass && strlen(pass) > 0 && strlen(pass) < 8) {
        lv_label_set_text(s_ui.wifi_msg, "Mindestens 8 Zeichen");
        return;
    }
    grow_link_wifi_join(s_ui.wifi_pick, pass ? pass : "");
    s_ui.wifi_pick[0] = 0;
    lv_obj_add_flag(s_ui.keyboard, LV_OBJ_FLAG_HIDDEN);
    grow_ui_refresh();
}

static void paint_wifi_list(void)
{
    if (!s_ui.wifi_list) {
        return;
    }
    lv_obj_clean(s_ui.wifi_list);
    s_ui.wifi_pass = NULL;
    if (grow_link_wifi_scanning()) {
        make_label(s_ui.wifi_list, "Sucht Netze", &lv_font_montserrat_14, COL_MUTED);
        return;
    }
    int n = grow_link_wifi_count();
    if (n == 0) {
        make_label(s_ui.wifi_list, grow_link_wifi_ready() ? "Keine Netze" : "WLAN startet",
                   &lv_font_montserrat_14, COL_MUTED);
        return;
    }
    for (int i = 0; i < n; i++) {
        char ssid[33];
        int rssi = 0;
        bool secure = true;
        if (!grow_link_wifi_get(i, ssid, sizeof(ssid), &rssi, &secure)) {
            continue;
        }
        strncpy(s_ui.wifi_ssid[i], ssid, sizeof(s_ui.wifi_ssid[i]) - 1);
        lv_obj_t *btn = lv_button_create(s_ui.wifi_list);
        lv_obj_set_width(btn, lv_pct(100));
        lv_obj_set_height(btn, 32);
        lv_obj_set_style_bg_color(btn, COL_CHART_BG, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_add_event_cb(btn, on_wifi_pick, LV_EVENT_CLICKED, s_ui.wifi_ssid[i]);
        char line[48];
        snprintf(line, sizeof(line), "%s  %s", ssid, secure ? "gesichert" : "offen");
        lv_obj_t *lbl = make_label(btn, line, &lv_font_montserrat_12, COL_TEXT);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 4, 0);
        if (strcmp(s_ui.wifi_pick, ssid) == 0) {
            s_ui.wifi_pass = lv_textarea_create(s_ui.wifi_list);
            lv_obj_set_width(s_ui.wifi_pass, lv_pct(100));
            lv_textarea_set_one_line(s_ui.wifi_pass, true);
            lv_textarea_set_password_mode(s_ui.wifi_pass, true);
            lv_textarea_set_placeholder_text(s_ui.wifi_pass, "Passwort");
            lv_obj_add_event_cb(s_ui.wifi_pass, textarea_event, LV_EVENT_ALL, NULL);
            lv_obj_t *join = lv_button_create(s_ui.wifi_list);
            lv_obj_set_size(join, 120, 30);
            lv_obj_set_style_bg_color(join, COL_RH, 0);
            lv_obj_add_event_cb(join, on_wifi_join, LV_EVENT_CLICKED, NULL);
            lv_obj_t *jl = make_label(join, "Anmelden", &lv_font_montserrat_14, lv_color_hex(0x120910));
            lv_obj_center(jl);
        }
    }
}

static void make_dial(dial_t *dial, lv_obj_t *parent, const char *title, int min, int max, lv_color_t color, bool toggle)
{
    memset(dial, 0, sizeof(*dial));
    dial->min = min;
    dial->max = max;
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_size(box, 140, 128);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *h = make_label(box, title, &lv_font_montserrat_12, COL_TEXT);
    lv_obj_align(h, LV_ALIGN_TOP_MID, 0, 0);

    dial->arc = lv_arc_create(box);
    lv_obj_set_size(dial->arc, 78, 78);
    lv_obj_align(dial->arc, LV_ALIGN_TOP_MID, 0, 16);
    lv_arc_set_rotation(dial->arc, 270);
    lv_arc_set_bg_angles(dial->arc, 0, 360);
    lv_arc_set_range(dial->arc, min, max);
    lv_obj_set_style_arc_width(dial->arc, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_width(dial->arc, 7, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(dial->arc, lv_color_hex(0x2A3142), LV_PART_MAIN);
    lv_obj_set_style_arc_color(dial->arc, color, LV_PART_INDICATOR);
    lv_obj_remove_style(dial->arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(dial->arc, LV_OBJ_FLAG_CLICKABLE);
    if (!toggle || dial == &s_ui.dial_led || dial == &s_ui.dial_ex) {
        lv_obj_add_flag(dial->arc, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(dial->arc, on_dial, LV_EVENT_VALUE_CHANGED, dial);
    }

    dial->value = make_label(box, "", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(dial->value, LV_ALIGN_TOP_MID, 0, 42);
    dial->sub = make_label(box, "", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(dial->sub, LV_ALIGN_TOP_MID, 0, 60);
    if (toggle) {
        lv_obj_add_flag(dial->value, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(dial->value, on_dial_toggle, LV_EVENT_CLICKED, dial);
    }
}

static void set_dial(dial_t *dial, int value, const char *text, const char *sub)
{
    lv_arc_set_value(dial->arc, value);
    lv_label_set_text(dial->value, text);
    lv_label_set_text(dial->sub, sub ? sub : "");
}

static lv_obj_t *make_ring(lv_obj_t *parent, lv_color_t color)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, 34, 34);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_range(arc, 0, 100);
    lv_obj_set_style_arc_width(arc, 4, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x2A3142), LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    return arc;
}

static lv_obj_t *make_dev(lv_obj_t *parent, int32_t x, const char *name, uintptr_t id)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_pos(btn, x, 0);
    lv_obj_set_size(btn, 186, 96);
    lv_obj_set_style_bg_color(btn, COL_SURFACE, 0);
    lv_obj_set_style_border_color(btn, COL_BORDER, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_radius(btn, 14, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, on_dev, LV_EVENT_CLICKED, (void *)id);
    lv_obj_t *title = make_label(btn, name, &lv_font_montserrat_12, COL_TEXT);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 48, -10);
    return btn;
}

static void build_top(lv_obj_t *scr)
{
    lv_obj_t *bar = lv_obj_create(scr);
    lv_obj_set_pos(bar, 16, 12);
    lv_obj_set_size(bar, 768, 56);
    style_card(bar);
    lv_obj_set_style_radius(bar, 16, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);

    s_ui.stage_pill = lv_obj_create(bar);
    lv_obj_set_pos(s_ui.stage_pill, 10, 12);
    lv_obj_set_size(s_ui.stage_pill, 168, 32);
    lv_obj_set_style_radius(s_ui.stage_pill, 16, 0);
    lv_obj_set_style_border_width(s_ui.stage_pill, 0, 0);
    lv_obj_set_style_pad_all(s_ui.stage_pill, 0, 0);
    lv_obj_clear_flag(s_ui.stage_pill, LV_OBJ_FLAG_SCROLLABLE);
    s_ui.stage_lbl = make_label(s_ui.stage_pill, "Vegetation  Tag 24", &lv_font_montserrat_14, COL_BG);
    lv_obj_center(s_ui.stage_lbl);

    s_ui.notes_btn = lv_button_create(bar);
    lv_obj_set_pos(s_ui.notes_btn, 186, 16);
    lv_obj_set_size(s_ui.notes_btn, 64, 24);
    lv_obj_set_style_radius(s_ui.notes_btn, 8, 0);
    lv_obj_set_style_bg_color(s_ui.notes_btn, COL_NOTES, 0);
    lv_obj_set_style_shadow_width(s_ui.notes_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.notes_btn, on_nav, LV_EVENT_CLICKED, (void *)(uintptr_t)PAGE_NOTES);
    lv_obj_t *nl = make_label(s_ui.notes_btn, "Notizen", &lv_font_montserrat_12, lv_color_hex(0x1C1E22));
    lv_obj_center(nl);

    s_ui.clock_lbl = make_label(bar, "11:25", &lv_font_montserrat_20, COL_MUTED);
    lv_obj_align(s_ui.clock_lbl, LV_ALIGN_CENTER, -36, 0);

    s_ui.cal_btn = lv_button_create(bar);
    lv_obj_set_size(s_ui.cal_btn, 72, 32);
    lv_obj_align(s_ui.cal_btn, LV_ALIGN_CENTER, 40, 0);
    lv_obj_set_style_radius(s_ui.cal_btn, 10, 0);
    lv_obj_set_style_bg_color(s_ui.cal_btn, lv_color_hex(0x2A1828), 0);
    lv_obj_set_style_shadow_width(s_ui.cal_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.cal_btn, on_nav, LV_EVENT_CLICKED, (void *)(uintptr_t)PAGE_CALENDAR);
    lv_obj_t *cl = make_label(s_ui.cal_btn, "19. Dez", &lv_font_montserrat_12, COL_TEXT);
    lv_obj_center(cl);

    s_ui.overview_btn = lv_button_create(bar);
    lv_obj_set_pos(s_ui.overview_btn, 612, 9);
    lv_obj_set_size(s_ui.overview_btn, 100, 38);
    lv_obj_set_style_radius(s_ui.overview_btn, 12, 0);
    lv_obj_set_style_shadow_width(s_ui.overview_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.overview_btn, on_nav, LV_EVENT_CLICKED, (void *)(uintptr_t)PAGE_OVERVIEW);
    lv_obj_t *ol = make_label(s_ui.overview_btn, "Uebersicht", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_center(ol);

    s_ui.gear_btn = lv_button_create(bar);
    lv_obj_set_pos(s_ui.gear_btn, 720, 9);
    lv_obj_set_size(s_ui.gear_btn, 38, 38);
    lv_obj_set_style_radius(s_ui.gear_btn, 12, 0);
    lv_obj_set_style_bg_color(s_ui.gear_btn, COL_ELEV, 0);
    lv_obj_set_style_shadow_width(s_ui.gear_btn, 0, 0);
    lv_obj_add_event_cb(s_ui.gear_btn, on_nav, LV_EVENT_CLICKED, (void *)(uintptr_t)PAGE_SETTINGS);
    lv_obj_t *gl = make_label(s_ui.gear_btn, LV_SYMBOL_SETTINGS, &lv_font_montserrat_16, COL_TEXT);
    lv_obj_center(gl);
}

static lv_obj_t *make_chip(lv_obj_t *parent, int32_t x, const char *title, lv_color_t color, lv_obj_t **val, lv_obj_t **chart)
{
    lv_obj_t *chip = lv_obj_create(parent);
    lv_obj_set_pos(chip, x, 0);
    lv_obj_set_size(chip, 186, 72);
    style_card(chip);
    lv_obj_t *ico = lv_obj_create(chip);
    lv_obj_set_size(ico, 26, 26);
    lv_obj_set_pos(ico, 2, 14);
    lv_obj_set_style_radius(ico, 8, 0);
    lv_obj_set_style_bg_color(ico, color, 0);
    lv_obj_set_style_bg_opa(ico, LV_OPA_30, 0);
    lv_obj_set_style_border_width(ico, 0, 0);
    lv_obj_clear_flag(ico, LV_OBJ_FLAG_SCROLLABLE);
    make_label(chip, title, &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(lv_obj_get_child(chip, 1), LV_ALIGN_TOP_LEFT, 36, 2);
    *val = make_label(chip, "--", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_align(*val, LV_ALIGN_TOP_LEFT, 36, 18);
    *chart = make_chart(chip, 130, 18, false);
    lv_obj_align(*chart, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    return chip;
}

static void build_overview(lv_obj_t *scr)
{
    s_ui.page_overview = lv_obj_create(scr);
    lv_obj_set_pos(s_ui.page_overview, 16, 80);
    lv_obj_set_size(s_ui.page_overview, 768, 388);
    lv_obj_set_style_bg_opa(s_ui.page_overview, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.page_overview, 0, 0);
    lv_obj_set_style_pad_all(s_ui.page_overview, 0, 0);
    lv_obj_clear_flag(s_ui.page_overview, LV_OBJ_FLAG_SCROLLABLE);

    make_chip(s_ui.page_overview, 0, "TEMPERATUR", COL_TEMP, &s_ui.temp_val, &s_ui.chart_temp);
    make_chip(s_ui.page_overview, 194, "LUFTFEUCHTE", COL_RH, &s_ui.rh_val, &s_ui.chart_rh);
    s_ui.chip_level = make_chip(s_ui.page_overview, 388, "FUELLSTAND", COL_SOIL, &s_ui.soil_val, &s_ui.chart_soil);
    make_chip(s_ui.page_overview, 582, "LICHT", COL_LIGHT, &s_ui.light_val, &s_ui.chart_lux);
    s_ui.ser_temp = lv_chart_add_series(s_ui.chart_temp, COL_TEMP, LV_CHART_AXIS_PRIMARY_Y);
    s_ui.ser_rh = lv_chart_add_series(s_ui.chart_rh, COL_RH, LV_CHART_AXIS_PRIMARY_Y);
    s_ui.ser_soil = lv_chart_add_series(s_ui.chart_soil, COL_SOIL, LV_CHART_AXIS_PRIMARY_Y);
    s_ui.ser_lux = lv_chart_add_series(s_ui.chart_lux, COL_LIGHT, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t *vpd = lv_obj_create(s_ui.page_overview);
    lv_obj_set_pos(vpd, 0, 80);
    lv_obj_set_size(vpd, 186, 196);
    style_card(vpd);
    make_label(vpd, "VPD", &lv_font_montserrat_12, COL_MUTED);
    s_ui.vpd_val = make_label(vpd, "0.00", &lv_font_montserrat_36, COL_VPD);
    lv_obj_align(s_ui.vpd_val, LV_ALIGN_TOP_LEFT, 0, 18);
    s_ui.vpd_zone = make_label(vpd, "OPTIMAL", &lv_font_montserrat_14, COL_VPD);
    lv_obj_align(s_ui.vpd_zone, LV_ALIGN_TOP_LEFT, 0, 62);
    s_ui.vpd_ziel = make_label(vpd, "Ziel 0.80-1.20", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.vpd_ziel, LV_ALIGN_TOP_LEFT, 0, 82);
    make_label(vpd, "DARMSTADT", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(lv_obj_get_child(vpd, 4), LV_ALIGN_BOTTOM_LEFT, 0, -18);
    s_ui.wx_lbl = make_label(vpd, "Wetter nicht erreichbar", &lv_font_montserrat_12, COL_TEXT);
    lv_obj_align(s_ui.wx_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *ph = lv_obj_create(s_ui.page_overview);
    lv_obj_set_pos(ph, 194, 80);
    lv_obj_set_size(ph, 186, 196);
    style_card(ph);
    lv_obj_t *phk = make_label(ph, "pH", &lv_font_montserrat_12, COL_PH);
    (void)phk;
    s_ui.ph_val = make_label(ph, "5.8", &lv_font_montserrat_48, COL_PH);
    lv_obj_align(s_ui.ph_val, LV_ALIGN_TOP_LEFT, 0, 22);
    s_ui.ph_ziel = make_label(ph, "Ziel 5.8", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_ui.ph_ziel, LV_ALIGN_TOP_LEFT, 0, 84);
    s_ui.chart_ph = make_chart(ph, 166, 36, true);
    lv_obj_align(s_ui.chart_ph, LV_ALIGN_BOTTOM_MID, 0, 0);
    s_ui.ser_ph = lv_chart_add_series(s_ui.chart_ph, COL_PH, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t *ec = lv_obj_create(s_ui.page_overview);
    lv_obj_set_pos(ec, 388, 80);
    lv_obj_set_size(ec, 186, 196);
    style_card(ec);
    make_label(ec, "EC", &lv_font_montserrat_12, COL_EC);
    s_ui.ec_val = make_label(ec, "1.4", &lv_font_montserrat_48, COL_EC);
    lv_obj_align(s_ui.ec_val, LV_ALIGN_TOP_LEFT, 0, 22);
    s_ui.ec_ziel = make_label(ec, "Ziel 1.4 mS", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_ui.ec_ziel, LV_ALIGN_TOP_LEFT, 0, 84);
    s_ui.chart_ec = make_chart(ec, 166, 36, true);
    lv_obj_align(s_ui.chart_ec, LV_ALIGN_BOTTOM_MID, 0, 0);
    s_ui.ser_ec = lv_chart_add_series(s_ui.chart_ec, COL_EC, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t *clim = lv_obj_create(s_ui.page_overview);
    lv_obj_set_pos(clim, 582, 80);
    lv_obj_set_size(clim, 186, 196);
    style_card(clim);
    make_label(clim, "Temp  Feuchte  VPD", &lv_font_montserrat_12, COL_MUTED);
    s_ui.chart_climate = make_chart(clim, 166, 150, true);
    lv_obj_align(s_ui.chart_climate, LV_ALIGN_BOTTOM_MID, 0, 0);
    s_ui.ser_cl_temp = lv_chart_add_series(s_ui.chart_climate, COL_TEMP, LV_CHART_AXIS_PRIMARY_Y);
    s_ui.ser_cl_rh = lv_chart_add_series(s_ui.chart_climate, COL_RH, LV_CHART_AXIS_PRIMARY_Y);
    s_ui.ser_cl_vpd = lv_chart_add_series(s_ui.chart_climate, COL_VPD, LV_CHART_AXIS_PRIMARY_Y);

    lv_obj_t *devs = lv_obj_create(s_ui.page_overview);
    lv_obj_set_pos(devs, 0, 284);
    lv_obj_set_size(devs, 768, 104);
    lv_obj_set_style_bg_opa(devs, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(devs, 0, 0);
    lv_obj_set_style_pad_all(devs, 0, 0);
    lv_obj_clear_flag(devs, LV_OBJ_FLAG_SCROLLABLE);

    s_ui.dev_light = make_dev(devs, 0, "Licht", 0);
    s_ui.ring_light = make_ring(s_ui.dev_light, COL_LIGHT);
    lv_obj_align(s_ui.ring_light, LV_ALIGN_LEFT_MID, 0, 0);
    s_ui.light_state = make_label(s_ui.dev_light, "80 %", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.light_state, LV_ALIGN_LEFT_MID, 48, 10);

    s_ui.dev_pump = make_dev(devs, 194, "Bewaesserung", 1);
    s_ui.ring_spray = make_ring(s_ui.dev_pump, COL_RH);
    lv_obj_align(s_ui.ring_spray, LV_ALIGN_LEFT_MID, -4, -8);
    s_ui.ring_pause = make_ring(s_ui.dev_pump, COL_SOIL);
    lv_obj_align(s_ui.ring_pause, LV_ALIGN_LEFT_MID, 28, -8);
    s_ui.spray_state = make_label(s_ui.dev_pump, "5s", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.spray_state, LV_ALIGN_LEFT_MID, 0, 22);
    s_ui.pause_state = make_label(s_ui.dev_pump, "5m", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.pause_state, LV_ALIGN_LEFT_MID, 32, 22);
    s_ui.pump_state = make_label(s_ui.dev_pump, "An", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.pump_state, LV_ALIGN_LEFT_MID, 68, 10);
    lv_obj_align(lv_obj_get_child(s_ui.dev_pump, 1), LV_ALIGN_LEFT_MID, 68, -10);

    s_ui.dev_fan = make_dev(devs, 388, "Umluft", 2);
    s_ui.ring_fan = make_ring(s_ui.dev_fan, COL_FAN);
    lv_obj_align(s_ui.ring_fan, LV_ALIGN_LEFT_MID, 0, 0);
    s_ui.fan_state = make_label(s_ui.dev_fan, "An", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.fan_state, LV_ALIGN_LEFT_MID, 48, 10);

    s_ui.dev_exhaust = make_dev(devs, 582, "Abluft", 3);
    s_ui.ring_ex = make_ring(s_ui.dev_exhaust, COL_RH);
    lv_obj_align(s_ui.ring_ex, LV_ALIGN_LEFT_MID, 0, 0);
    s_ui.ex_state = make_label(s_ui.dev_exhaust, "55 %", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.ex_state, LV_ALIGN_LEFT_MID, 48, 10);
}

static lv_obj_t *settings_block(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    style_card(card);
    lv_obj_set_style_pad_all(card, 10, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 6, 0);
    return card;
}

static lv_obj_t *step_btn(lv_obj_t *parent, const char *txt, int code)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 32, 26);
    lv_obj_set_style_radius(btn, 12, 0);
    lv_obj_set_style_bg_color(btn, COL_ELEV, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, on_interval, LV_EVENT_CLICKED, (void *)(intptr_t)code);
    lv_obj_t *lbl = make_label(btn, txt, &lv_font_montserrat_16, COL_TEXT);
    lv_obj_center(lbl);
    return btn;
}

static void build_settings(lv_obj_t *scr)
{
    s_ui.page_settings = lv_obj_create(scr);
    lv_obj_set_pos(s_ui.page_settings, 16, 80);
    lv_obj_set_size(s_ui.page_settings, 768, 388);
    lv_obj_set_style_bg_opa(s_ui.page_settings, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.page_settings, 0, 0);
    lv_obj_set_style_pad_all(s_ui.page_settings, 0, 0);
    lv_obj_set_flex_flow(s_ui.page_settings, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_ui.page_settings, 6, 0);
    lv_obj_add_flag(s_ui.page_settings, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *head = settings_block(s_ui.page_settings);
    lv_obj_t *row = lv_obj_create(head);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_height(row, 32);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    make_label(row, "EINSTELLUNGEN", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_t *minus = lv_button_create(row);
    lv_obj_set_size(minus, 32, 26);
    lv_obj_align(minus, LV_ALIGN_RIGHT_MID, -78, 0);
    lv_obj_set_style_bg_color(minus, COL_ELEV, 0);
    lv_obj_add_event_cb(minus, on_day_step, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_center(make_label(minus, "-", &lv_font_montserrat_16, COL_TEXT));
    s_ui.day_lbl = make_label(row, "Tag 24", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_ui.day_lbl, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_t *plus = lv_button_create(row);
    lv_obj_set_size(plus, 32, 26);
    lv_obj_align(plus, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(plus, COL_ELEV, 0);
    lv_obj_add_event_cb(plus, on_day_step, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_center(make_label(plus, "+", &lv_font_montserrat_16, COL_TEXT));

    lv_obj_t *phases = lv_obj_create(head);
    lv_obj_set_width(phases, lv_pct(100));
    lv_obj_set_height(phases, 34);
    lv_obj_set_style_bg_opa(phases, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(phases, 0, 0);
    lv_obj_set_style_pad_all(phases, 0, 0);
    lv_obj_set_flex_flow(phases, LV_FLEX_FLOW_ROW);
    lv_obj_clear_flag(phases, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < GROW_STAGE_COUNT; i++) {
        const grow_stage_profile_t *p = grow_stage_profile((grow_stage_t)i);
        s_ui.phase_btn[i] = lv_button_create(phases);
        lv_obj_set_size(s_ui.phase_btn[i], 360, 30);
        lv_obj_set_style_radius(s_ui.phase_btn[i], 10, 0);
        lv_obj_set_style_shadow_width(s_ui.phase_btn[i], 0, 0);
        lv_obj_add_event_cb(s_ui.phase_btn[i], on_stage, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_center(make_label(s_ui.phase_btn[i], p->name, &lv_font_montserrat_14, COL_TEXT));
    }
    s_ui.target_lbl = make_label(head, "", &lv_font_montserrat_12, COL_MUTED);

    lv_obj_t *dials = settings_block(s_ui.page_settings);
    lv_obj_t *drow = lv_obj_create(dials);
    lv_obj_set_width(drow, lv_pct(100));
    lv_obj_set_height(drow, 150);
    lv_obj_set_style_bg_opa(drow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(drow, 0, 0);
    lv_obj_set_style_pad_all(drow, 0, 0);
    lv_obj_set_flex_flow(drow, LV_FLEX_FLOW_ROW);
    lv_obj_clear_flag(drow, LV_OBJ_FLAG_SCROLLABLE);
    make_dial(&s_ui.dial_led, drow, "Licht", 0, 100, COL_LIGHT, true);
    make_dial(&s_ui.dial_ex, drow, "Abluft", 0, 100, COL_RH, true);
    make_dial(&s_ui.dial_pump, drow, "Bewaesserung", 0, 1, COL_SOIL, true);
    make_dial(&s_ui.dial_fan, drow, "Umluft", 0, 1, COL_FAN, true);

    lv_obj_t *stats = lv_obj_create(dials);
    lv_obj_set_width(stats, lv_pct(100));
    lv_obj_set_height(stats, 18);
    lv_obj_set_style_bg_opa(stats, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(stats, 0, 0);
    lv_obj_set_style_pad_all(stats, 0, 0);
    lv_obj_clear_flag(stats, LV_OBJ_FLAG_SCROLLABLE);
    s_ui.stat_led = make_label(stats, "an 0:00", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_ex = make_label(stats, "an 0:00", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_pump = make_label(stats, "0 Stoesse, 0 s", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_fan = make_label(stats, "an 0:00", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.stat_led, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_align(s_ui.stat_ex, LV_ALIGN_LEFT_MID, 200, 0);
    lv_obj_align(s_ui.stat_pump, LV_ALIGN_LEFT_MID, 360, 0);
    lv_obj_align(s_ui.stat_fan, LV_ALIGN_LEFT_MID, 560, 0);

    lv_obj_t *hp = settings_block(s_ui.page_settings);
    s_ui.lv_box = hp;
    make_label(hp, "HOCHDRUCK", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_t *hrow = lv_obj_create(hp);
    lv_obj_set_width(hrow, lv_pct(100));
    lv_obj_set_height(hrow, 140);
    lv_obj_set_style_bg_opa(hrow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hrow, 0, 0);
    lv_obj_set_style_pad_all(hrow, 0, 0);
    lv_obj_set_flex_flow(hrow, LV_FLEX_FLOW_ROW);
    lv_obj_add_flag(hrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(hrow, LV_DIR_HOR);
    make_dial(&s_ui.dial_lv, hrow, "Fuellstand", 5, 80, COL_SOIL, false);
    make_dial(&s_ui.dial_root, hrow, "Wurzel", 16, 24, COL_TEMP, false);
    make_dial(&s_ui.dial_bar, hrow, "Druck", 40, 80, COL_RH, false);
    make_dial(&s_ui.dial_ph, hrow, "pH", 52, 66, COL_PH, false);
    make_dial(&s_ui.dial_ec, hrow, "EC", 8, 26, COL_EC, false);
    lv_obj_t *hst = lv_obj_create(hp);
    lv_obj_set_width(hst, lv_pct(100));
    lv_obj_set_height(hst, 18);
    lv_obj_set_style_bg_opa(hst, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hst, 0, 0);
    lv_obj_set_style_pad_all(hst, 0, 0);
    s_ui.stat_lv = make_label(hst, "ist 62 %", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_root = make_label(hst, "ist 19.4 C", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_bar = make_label(hst, "ist 6.4 bar", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_ph = make_label(hst, "ist 5.8", &lv_font_montserrat_12, COL_MUTED);
    s_ui.stat_ec = make_label(hst, "ist 1.4 mS", &lv_font_montserrat_12, COL_MUTED);

    s_ui.dry_row = lv_obj_create(hp);
    lv_obj_set_width(s_ui.dry_row, lv_pct(100));
    lv_obj_set_height(s_ui.dry_row, 44);
    lv_obj_set_style_bg_opa(s_ui.dry_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.dry_row, 0, 0);
    lv_obj_set_style_pad_all(s_ui.dry_row, 0, 0);
    make_label(s_ui.dry_row, "Trockenlaufschutz", &lv_font_montserrat_14, COL_TEXT);
    s_ui.dry_stat = make_label(s_ui.dry_row, "", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.dry_stat, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    s_ui.sw_dry = lv_switch_create(s_ui.dry_row);
    lv_obj_align(s_ui.sw_dry, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(s_ui.sw_dry, on_switch, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *iv = settings_block(s_ui.page_settings);
    make_label(iv, "Zeitintervalle", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_t *sr = lv_obj_create(iv);
    lv_obj_set_width(sr, lv_pct(100));
    lv_obj_set_height(sr, 30);
    lv_obj_set_style_bg_opa(sr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sr, 0, 0);
    lv_obj_set_style_pad_all(sr, 0, 0);
    make_label(sr, "Spruehen", &lv_font_montserrat_14, COL_TEXT);
    step_btn(sr, "-", -1);
    lv_obj_align(lv_obj_get_child(sr, 1), LV_ALIGN_RIGHT_MID, -70, 0);
    s_ui.spray_lbl = make_label(sr, "5 s", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_ui.spray_lbl, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_t *sp = step_btn(sr, "+", 1);
    lv_obj_align(sp, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_t *pr = lv_obj_create(iv);
    lv_obj_set_width(pr, lv_pct(100));
    lv_obj_set_height(pr, 30);
    lv_obj_set_style_bg_opa(pr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pr, 0, 0);
    lv_obj_set_style_pad_all(pr, 0, 0);
    make_label(pr, "Pause", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_t *pm = step_btn(pr, "-", -2);
    lv_obj_align(pm, LV_ALIGN_RIGHT_MID, -70, 0);
    s_ui.pause_lbl = make_label(pr, "5 min", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_align(s_ui.pause_lbl, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_t *pp = step_btn(pr, "+", 2);
    lv_obj_align(pp, LV_ALIGN_RIGHT_MID, 0, 0);
    s_ui.interval_lbl = make_label(iv, "", &lv_font_montserrat_12, COL_MUTED);

    lv_obj_t *ai = settings_block(s_ui.page_settings);
    lv_obj_t *ar = lv_obj_create(ai);
    lv_obj_set_width(ar, lv_pct(100));
    lv_obj_set_height(ar, 40);
    lv_obj_set_style_bg_opa(ar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ar, 0, 0);
    lv_obj_set_style_pad_all(ar, 0, 0);
    make_label(ar, "KI-Modus", &lv_font_montserrat_14, COL_TEXT);
    lv_obj_t *ais = make_label(ar, "Haelt den VPD der Phase", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(ais, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    s_ui.sw_ai = lv_switch_create(ar);
    lv_obj_align(s_ui.sw_ai, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(s_ui.sw_ai, on_switch, LV_EVENT_VALUE_CHANGED, NULL);
    s_ui.ai_lbl = make_label(ai, "", &lv_font_montserrat_12, COL_MUTED);

    lv_obj_t *panel = settings_block(s_ui.page_settings);
    make_label(panel, "PANEL", &lv_font_montserrat_12, COL_MUTED);
    make_label(panel, "Bildschirmhelligkeit", &lv_font_montserrat_14, COL_TEXT);
    make_label(panel, "Helligkeit des Displays, nicht der Lampe", &lv_font_montserrat_12, COL_MUTED);
    make_dial(&s_ui.dial_br, panel, "", 20, 255, COL_LIGHT, false);
    s_ui.stat_br = make_label(panel, "Schnitt 90 %", &lv_font_montserrat_12, COL_MUTED);

    lv_obj_t *wr = lv_obj_create(panel);
    lv_obj_set_width(wr, lv_pct(100));
    lv_obj_set_height(wr, 40);
    lv_obj_set_style_bg_opa(wr, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wr, 0, 0);
    lv_obj_set_style_pad_all(wr, 0, 0);
    make_label(wr, "Wi-Fi", &lv_font_montserrat_14, COL_TEXT);
    s_ui.wifi_stat = make_label(wr, "Nicht verbunden", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.wifi_stat, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    s_ui.sw_wifi = lv_switch_create(wr);
    lv_obj_align(s_ui.sw_wifi, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_state(s_ui.sw_wifi, LV_STATE_CHECKED);
    lv_obj_add_event_cb(s_ui.sw_wifi, on_switch, LV_EVENT_VALUE_CHANGED, NULL);

    s_ui.wifi_panel = lv_obj_create(panel);
    lv_obj_set_width(s_ui.wifi_panel, lv_pct(100));
    lv_obj_set_height(s_ui.wifi_panel, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_ui.wifi_panel, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.wifi_panel, 0, 0);
    lv_obj_set_style_pad_all(s_ui.wifi_panel, 0, 0);
    lv_obj_set_flex_flow(s_ui.wifi_panel, LV_FLEX_FLOW_COLUMN);
    s_ui.wifi_scan_btn = lv_button_create(s_ui.wifi_panel);
    lv_obj_set_width(s_ui.wifi_scan_btn, lv_pct(100));
    lv_obj_set_height(s_ui.wifi_scan_btn, 28);
    lv_obj_set_style_bg_color(s_ui.wifi_scan_btn, lv_color_hex(0x1C2433), 0);
    lv_obj_add_event_cb(s_ui.wifi_scan_btn, on_wifi_scan, LV_EVENT_CLICKED, NULL);
    lv_obj_center(make_label(s_ui.wifi_scan_btn, "Suchen", &lv_font_montserrat_14, COL_TEXT));
    s_ui.wifi_list = lv_obj_create(s_ui.wifi_panel);
    lv_obj_set_width(s_ui.wifi_list, lv_pct(100));
    lv_obj_set_height(s_ui.wifi_list, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_ui.wifi_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.wifi_list, 0, 0);
    lv_obj_set_style_pad_all(s_ui.wifi_list, 0, 0);
    lv_obj_set_flex_flow(s_ui.wifi_list, LV_FLEX_FLOW_COLUMN);
    s_ui.wifi_msg = make_label(s_ui.wifi_panel, "", &lv_font_montserrat_12, COL_TEMP);

    lv_obj_t *br = lv_obj_create(panel);
    lv_obj_set_width(br, lv_pct(100));
    lv_obj_set_height(br, 40);
    lv_obj_set_style_bg_opa(br, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(br, 0, 0);
    lv_obj_set_style_pad_all(br, 0, 0);
    make_label(br, "Bluetooth", &lv_font_montserrat_14, COL_TEXT);
    s_ui.bt_stat = make_label(br, "Bluetooth aus", &lv_font_montserrat_12, COL_MUTED);
    lv_obj_align(s_ui.bt_stat, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    s_ui.sw_bt = lv_switch_create(br);
    lv_obj_align(s_ui.sw_bt, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(s_ui.sw_bt, on_switch, LV_EVENT_VALUE_CHANGED, NULL);
}

static void build_notes(lv_obj_t *scr)
{
    s_ui.page_notes = lv_obj_create(scr);
    lv_obj_set_pos(s_ui.page_notes, 16, 80);
    lv_obj_set_size(s_ui.page_notes, 768, 388);
    style_card(s_ui.page_notes);
    lv_obj_set_style_radius(s_ui.page_notes, 18, 0);
    make_label(s_ui.page_notes, "PFLANZEN IM ZELT", &lv_font_montserrat_12, COL_MUTED);
    s_ui.note_pad = lv_textarea_create(s_ui.page_notes);
    lv_obj_set_size(s_ui.note_pad, 740, 330);
    lv_obj_align(s_ui.note_pad, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_textarea_set_placeholder_text(s_ui.note_pad, "Sorte, Anzahl, seit wann sie im Zelt stehen...");
    lv_obj_set_style_bg_color(s_ui.note_pad, COL_CHART_BG, 0);
    lv_obj_set_style_text_color(s_ui.note_pad, COL_TEXT, 0);
    lv_obj_add_event_cb(s_ui.note_pad, textarea_event, LV_EVENT_ALL, NULL);
}

static void build_calendar(lv_obj_t *scr)
{
    s_ui.page_calendar = lv_obj_create(scr);
    lv_obj_set_pos(s_ui.page_calendar, 16, 80);
    lv_obj_set_size(s_ui.page_calendar, 768, 388);
    style_card(s_ui.page_calendar);
    lv_obj_set_style_radius(s_ui.page_calendar, 18, 0);

    lv_obj_t *prev = lv_button_create(s_ui.page_calendar);
    lv_obj_set_size(prev, 32, 28);
    lv_obj_set_pos(prev, 8, 4);
    lv_obj_add_event_cb(prev, on_cal_month, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
    lv_obj_center(make_label(prev, "<", &lv_font_montserrat_16, COL_TEXT));
    s_ui.cal_title = make_label(s_ui.page_calendar, "", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_align(s_ui.cal_title, LV_ALIGN_TOP_MID, -140, 8);
    lv_obj_t *next = lv_button_create(s_ui.page_calendar);
    lv_obj_set_size(next, 32, 28);
    lv_obj_align(next, LV_ALIGN_TOP_MID, -20, 4);
    lv_obj_add_event_cb(next, on_cal_month, LV_EVENT_CLICKED, (void *)(intptr_t)1);
    lv_obj_center(make_label(next, ">", &lv_font_montserrat_16, COL_TEXT));

    s_ui.cal_grid = lv_obj_create(s_ui.page_calendar);
    lv_obj_set_pos(s_ui.cal_grid, 4, 40);
    lv_obj_set_size(s_ui.cal_grid, 300, 320);
    lv_obj_set_style_bg_opa(s_ui.cal_grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.cal_grid, 0, 0);
    lv_obj_set_style_pad_all(s_ui.cal_grid, 0, 0);
    static int32_t cols[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
    static int32_t rows[] = {22, 32, 32, 32, 32, 32, 32, LV_GRID_TEMPLATE_LAST};
    lv_obj_set_grid_dsc_array(s_ui.cal_grid, cols, rows);

    s_ui.cal_day_title = make_label(s_ui.page_calendar, "", &lv_font_montserrat_16, COL_TEXT);
    lv_obj_align(s_ui.cal_day_title, LV_ALIGN_TOP_RIGHT, -40, 8);
    s_ui.cal_list = lv_obj_create(s_ui.page_calendar);
    lv_obj_set_size(s_ui.cal_list, 420, 250);
    lv_obj_align(s_ui.cal_list, LV_ALIGN_TOP_RIGHT, -8, 40);
    lv_obj_set_style_bg_opa(s_ui.cal_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_ui.cal_list, 0, 0);
    lv_obj_set_flex_flow(s_ui.cal_list, LV_FLEX_FLOW_COLUMN);

    s_ui.cal_input = lv_textarea_create(s_ui.page_calendar);
    lv_obj_set_size(s_ui.cal_input, 360, 36);
    lv_obj_align(s_ui.cal_input, LV_ALIGN_BOTTOM_RIGHT, -56, -8);
    lv_textarea_set_one_line(s_ui.cal_input, true);
    lv_textarea_set_placeholder_text(s_ui.cal_input, "Termin");
    lv_obj_add_event_cb(s_ui.cal_input, textarea_event, LV_EVENT_ALL, NULL);
    lv_obj_t *add = lv_button_create(s_ui.page_calendar);
    lv_obj_set_size(add, 40, 36);
    lv_obj_align(add, LV_ALIGN_BOTTOM_RIGHT, -8, -8);
    lv_obj_set_style_bg_color(add, lv_color_hex(0x2A1828), 0);
    lv_obj_add_event_cb(add, on_cal_add, LV_EVENT_CLICKED, NULL);
    lv_obj_center(make_label(add, "+", &lv_font_montserrat_20, COL_TEXT));
}

void grow_ui_init(const grow_ui_config_t *cfg)
{
    memset(&s_ui, 0, sizeof(s_ui));
    s_ui.bt_on = true;
    s_ui.state = cfg->state;
    s_ui.on_brightness = cfg->on_brightness;
    s_ui.cb_ctx = cfg->cb_ctx;

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    s_ui.cal_year = tm_now.tm_year + 1900;
    s_ui.cal_month = tm_now.tm_mon + 1;
    s_ui.cal_sel_day = tm_now.tm_mday;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    build_top(scr);
    build_overview(scr);
    build_settings(scr);
    build_notes(scr);
    build_calendar(scr);

    s_ui.keyboard = lv_keyboard_create(scr);
    lv_obj_add_flag(s_ui.keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_ui.keyboard, keyboard_event, LV_EVENT_ALL, NULL);

    load_store();
    paint_calendar();
    show_page(PAGE_OVERVIEW);
    grow_ui_refresh();
    ESP_LOGI(TAG, "Mac-Design geladen");
}

void grow_ui_refresh(void)
{
    if (s_updating || !s_ui.state) {
        return;
    }
    s_updating = true;

    grow_state_t *s = s_ui.state;
    const grow_stage_profile_t *p = grow_stage_profile(s->stage);
    lv_color_t accent = lv_color_hex(p->accent_hex);
    char buf[80];

    lv_obj_set_style_bg_color(s_ui.stage_pill, accent, 0);
    lv_obj_set_style_text_color(s_ui.stage_lbl, ink_on(p->accent_hex), 0);
    snprintf(buf, sizeof(buf), "%s  Tag %u", p->name, (unsigned)s->day_in_stage);
    lv_label_set_text(s_ui.stage_lbl, buf);

    snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned)(s->cycle_minute / 60), (unsigned)(s->cycle_minute % 60));
    lv_label_set_text(s_ui.clock_lbl, buf);

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    snprintf(buf, sizeof(buf), "%d. %s", tm_now.tm_mday, k_months_short[tm_now.tm_mon]);
    lv_label_set_text(lv_obj_get_child(s_ui.cal_btn, 0), buf);

    lv_obj_set_style_bg_color(s_ui.overview_btn, s_ui.page == PAGE_OVERVIEW ? accent : COL_ELEV, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(s_ui.overview_btn, 0),
                                s_ui.page == PAGE_OVERVIEW ? ink_on(p->accent_hex) : COL_TEXT, 0);
    lv_obj_set_style_bg_color(s_ui.gear_btn, s_ui.page == PAGE_SETTINGS ? accent : COL_ELEV, 0);
    lv_obj_set_style_bg_color(s_ui.cal_btn, s_ui.page == PAGE_CALENDAR ? accent : lv_color_hex(0x2A1828), 0);

    snprintf(buf, sizeof(buf), "%.1f C", s->temp_c);
    lv_label_set_text(s_ui.temp_val, buf);
    snprintf(buf, sizeof(buf), "%d %%", (int)(s->humidity_pct + 0.5f));
    lv_label_set_text(s_ui.rh_val, buf);
    snprintf(buf, sizeof(buf), "%d %%", (int)(s->soil_moisture_pct + 0.5f));
    lv_label_set_text(s_ui.soil_val, buf);
    snprintf(buf, sizeof(buf), "%u %%", s->light_on ? s->light_intensity : 0);
    lv_label_set_text(s_ui.light_val, buf);

    const char *zone = "OPTIMAL";
    if (grow_classify_vpd(s) == GROW_VPD_LOW) {
        zone = "ZU FEUCHT";
    } else if (grow_classify_vpd(s) == GROW_VPD_HIGH) {
        zone = "ZU TROCKEN";
    }
    snprintf(buf, sizeof(buf), "%.2f", s->vpd_kpa);
    lv_label_set_text(s_ui.vpd_val, buf);
    lv_label_set_text(s_ui.vpd_zone, zone);
    snprintf(buf, sizeof(buf), "Ziel %.2f-%.2f", p->vpd_min_kpa, p->vpd_max_kpa);
    lv_label_set_text(s_ui.vpd_ziel, buf);

    snprintf(buf, sizeof(buf), "%.1f", s->ph);
    lv_label_set_text(s_ui.ph_val, buf);
    snprintf(buf, sizeof(buf), "Ziel %.1f", s->ph_target_x10 / 10.0f);
    lv_label_set_text(s_ui.ph_ziel, buf);
    snprintf(buf, sizeof(buf), "%.1f", s->ec);
    lv_label_set_text(s_ui.ec_val, buf);
    snprintf(buf, sizeof(buf), "Ziel %.1f mS", s->ec_target_x10 / 10.0f);
    lv_label_set_text(s_ui.ec_ziel, buf);

    fill_chart(s_ui.chart_temp, s_ui.ser_temp, s->hist_temp, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_rh, s_ui.ser_rh, s->hist_rh, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_soil, s_ui.ser_soil, s->hist_soil, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_lux, s_ui.ser_lux, s->hist_lux, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_ph, s_ui.ser_ph, s->hist_ph, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_ec, s_ui.ser_ec, s->hist_ec, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_climate, s_ui.ser_cl_temp, s->hist_temp, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_climate, s_ui.ser_cl_rh, s->hist_rh, s->hist_n, s->hist_i);
    fill_chart(s_ui.chart_climate, s_ui.ser_cl_vpd, s->hist_vpd, s->hist_n, s->hist_i);

    bool level_alarm = s->soil_moisture_pct < (float)s->min_level_pct;
    lv_obj_set_style_bg_color(s_ui.chip_level, level_alarm ? COL_ALARM : COL_SURFACE, 0);

    lv_arc_set_value(s_ui.ring_light, s->light_on ? s->light_intensity : 0);
    lv_arc_set_value(s_ui.ring_ex, s->exhaust_on ? s->exhaust_pct : 0);
    lv_arc_set_value(s_ui.ring_fan, s->circ_fan_on ? 100 : 0);
    int spray_pct = 0;
    if (s->pump_enabled && s->pump_spray_sec) {
        spray_pct = s->pump_spraying ? (100 * (s->pump_spray_sec - s->pump_phase_left) / s->pump_spray_sec) : 100;
    }
    int pause_pct = 0;
    if (s->pump_enabled && !s->pump_spraying && s->pump_pause_sec) {
        pause_pct = 100 * (s->pump_pause_sec - s->pump_phase_left) / s->pump_pause_sec;
    }
    lv_arc_set_value(s_ui.ring_spray, spray_pct);
    lv_arc_set_value(s_ui.ring_pause, pause_pct);
    snprintf(buf, sizeof(buf), "%u %%", s->light_on ? s->light_intensity : 0);
    lv_label_set_text(s_ui.light_state, buf);
    snprintf(buf, sizeof(buf), "%u %%", s->exhaust_on ? s->exhaust_pct : 0);
    lv_label_set_text(s_ui.ex_state, buf);
    lv_label_set_text(s_ui.fan_state, s->circ_fan_on ? "An" : "Aus");
    snprintf(buf, sizeof(buf), "%us", (unsigned)(s->pump_spraying ? s->pump_phase_left : s->pump_spray_sec));
    lv_label_set_text(s_ui.spray_state, buf);
    if (s->pump_enabled && !s->pump_spraying) {
        snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(s->pump_phase_left / 60), (unsigned)(s->pump_phase_left % 60));
    } else {
        snprintf(buf, sizeof(buf), "%um", (unsigned)(s->pump_pause_sec / 60));
    }
    lv_label_set_text(s_ui.pause_state, buf);
    const char *pump_txt = "Aus";
    if (s->pump_enabled) {
        if (s->dry_trip) pump_txt = "Trockenlauf";
        else if (level_alarm) pump_txt = "Leer";
        else pump_txt = s->pump_on ? "Sprueht" : "Pause";
    }
    lv_label_set_text(s_ui.pump_state, pump_txt);
    lv_obj_set_style_border_color(s_ui.dev_pump, (s->dry_armed && s->dry_trip) ? COL_ALARM : COL_BORDER, 0);

    snprintf(buf, sizeof(buf), "Tag %u", (unsigned)s->day_in_stage);
    lv_label_set_text(s_ui.day_lbl, buf);
    snprintf(buf, sizeof(buf), "Ziel %.0f C   %.0f %%   VPD %.2f-%.2f   %s",
             p->target_temp_c, p->target_rh_pct, p->vpd_min_kpa, p->vpd_max_kpa, p->schedule_label);
    lv_label_set_text(s_ui.target_lbl, buf);
    for (int i = 0; i < GROW_STAGE_COUNT; i++) {
        const grow_stage_profile_t *sp = grow_stage_profile((grow_stage_t)i);
        bool on = s->stage == (grow_stage_t)i;
        lv_obj_set_style_bg_color(s_ui.phase_btn[i], on ? lv_color_hex(sp->accent_hex) : lv_color_hex(0x2A1828), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_ui.phase_btn[i], 0), on ? ink_on(sp->accent_hex) : COL_TEXT, 0);
    }

    snprintf(buf, sizeof(buf), "%u %%", s->light_intensity);
    set_dial(&s_ui.dial_led, s->light_intensity, buf, s->light_on ? "An" : "Aus");
    snprintf(buf, sizeof(buf), "%u %%", s->exhaust_pct);
    set_dial(&s_ui.dial_ex, s->exhaust_pct, buf, s->exhaust_on ? "An" : "Aus");
    set_dial(&s_ui.dial_pump, s->pump_enabled ? 1 : 0, s->pump_enabled ? "An" : "Aus", "");
    set_dial(&s_ui.dial_fan, s->circ_fan_on ? 1 : 0, s->circ_fan_on ? "An" : "Aus", "");
    snprintf(buf, sizeof(buf), "%u %%", s->min_level_pct);
    set_dial(&s_ui.dial_lv, s->min_level_pct, buf, "Min");
    snprintf(buf, sizeof(buf), "%u C", s->root_target_c);
    set_dial(&s_ui.dial_root, s->root_target_c, buf, "Ziel");
    snprintf(buf, sizeof(buf), "%.1f", s->bar_target_x10 / 10.0f);
    set_dial(&s_ui.dial_bar, s->bar_target_x10, buf, "bar");
    snprintf(buf, sizeof(buf), "%.1f", s->ph_target_x10 / 10.0f);
    set_dial(&s_ui.dial_ph, s->ph_target_x10, buf, "Ziel");
    snprintf(buf, sizeof(buf), "%.1f", s->ec_target_x10 / 10.0f);
    set_dial(&s_ui.dial_ec, s->ec_target_x10, buf, "mS");
    snprintf(buf, sizeof(buf), "%u %%", (unsigned)(s->display_brightness * 100 / 255));
    set_dial(&s_ui.dial_br, s->display_brightness, buf, "");

    char dur[16];
    fmt_dur(dur, sizeof(dur), s->light_on_s);
    snprintf(buf, sizeof(buf), "an %s", dur);
    lv_label_set_text(s_ui.stat_led, buf);
    fmt_dur(dur, sizeof(dur), s->exhaust_on_s);
    snprintf(buf, sizeof(buf), "an %s", dur);
    lv_label_set_text(s_ui.stat_ex, buf);
    fmt_dur(dur, sizeof(dur), s->fan_on_s);
    snprintf(buf, sizeof(buf), "an %s", dur);
    lv_label_set_text(s_ui.stat_fan, buf);
    snprintf(buf, sizeof(buf), "%u Stoesse, %u s", (unsigned)s->spray_count, (unsigned)s->spray_on_s);
    lv_label_set_text(s_ui.stat_pump, buf);
    snprintf(buf, sizeof(buf), "ist %d %%", (int)(s->soil_moisture_pct + 0.5f));
    lv_label_set_text(s_ui.stat_lv, buf);
    snprintf(buf, sizeof(buf), "ist %.1f C", s->root_c);
    lv_label_set_text(s_ui.stat_root, buf);
    snprintf(buf, sizeof(buf), "ist %.1f bar", s->pressure_bar);
    lv_label_set_text(s_ui.stat_bar, buf);
    snprintf(buf, sizeof(buf), "ist %.1f", s->ph);
    lv_label_set_text(s_ui.stat_ph, buf);
    snprintf(buf, sizeof(buf), "ist %.1f mS", s->ec);
    lv_label_set_text(s_ui.stat_ec, buf);

    if (!s->dry_armed) {
        lv_label_set_text(s_ui.dry_stat, "Schutz aus. Pumpe laeuft ohne Druckpruefung.");
    } else if (s->dry_trip) {
        lv_label_set_text(s_ui.dry_stat, "Trockenlauf. Pumpe gesperrt, kein Druck.");
    } else {
        lv_label_set_text(s_ui.dry_stat, "Sensor ok. Pumpe aus unter 1.5 bar.");
    }
    if (s->dry_armed) lv_obj_add_state(s_ui.sw_dry, LV_STATE_CHECKED);
    else lv_obj_clear_state(s_ui.sw_dry, LV_STATE_CHECKED);

    snprintf(buf, sizeof(buf), "%u s", s->pump_spray_sec);
    lv_label_set_text(s_ui.spray_lbl, buf);
    snprintf(buf, sizeof(buf), "%u min", (unsigned)(s->pump_pause_sec / 60));
    lv_label_set_text(s_ui.pause_lbl, buf);
    if (!s->pump_enabled) {
        snprintf(buf, sizeof(buf), "%u s spruehen, dann %u min aus", s->pump_spray_sec, (unsigned)(s->pump_pause_sec / 60));
    } else if (s->dry_trip) {
        snprintf(buf, sizeof(buf), "Trockenlaufschutz: Pumpe gesperrt");
    } else if (level_alarm) {
        snprintf(buf, sizeof(buf), "Fuellstand unter Minimum %u %%", s->min_level_pct);
    } else if (s->pump_spraying) {
        snprintf(buf, sizeof(buf), "Sprueht noch %u s, %.1f bar", (unsigned)s->pump_phase_left, s->pressure_bar);
    } else {
        snprintf(buf, sizeof(buf), "Pause noch %u:%02u", (unsigned)(s->pump_phase_left / 60), (unsigned)(s->pump_phase_left % 60));
    }
    lv_label_set_text(s_ui.interval_lbl, buf);

    if (s->ai_enabled) lv_obj_add_state(s_ui.sw_ai, LV_STATE_CHECKED);
    else lv_obj_clear_state(s_ui.sw_ai, LV_STATE_CHECKED);
    float goal = (p->vpd_min_kpa + p->vpd_max_kpa) * 0.5f;
    if (!s->ai_enabled) {
        snprintf(buf, sizeof(buf), "Ziel %.2f kPa. Der Abluft-Kreis beendet den KI-Modus.", goal);
    } else if (s->ai_samples < 12) {
        snprintf(buf, sizeof(buf), "Lernt das Zelt. Abluft %u %%. %u Korrekturen.", s->exhaust_pct, (unsigned)s->ai_moves);
    } else {
        snprintf(buf, sizeof(buf), "Haelt VPD %.2f. Abluft %u %%. %u Korrekturen.", goal, s->exhaust_pct, (unsigned)s->ai_moves);
    }
    lv_label_set_text(s_ui.ai_lbl, buf);

    snprintf(buf, sizeof(buf), "Schnitt %u %%", (unsigned)(s->display_brightness * 100 / 255));
    lv_label_set_text(s_ui.stat_br, buf);

    if (grow_link_wifi_enabled()) lv_obj_add_state(s_ui.sw_wifi, LV_STATE_CHECKED);
    else lv_obj_clear_state(s_ui.sw_wifi, LV_STATE_CHECKED);
    set_hidden(s_ui.wifi_panel, !grow_link_wifi_enabled());
    if (!grow_link_wifi_enabled()) {
        lv_label_set_text(s_ui.wifi_stat, "Aus");
    } else if (grow_link_wifi_scanning()) {
        lv_label_set_text(s_ui.wifi_stat, "Sucht Netze");
    } else if (grow_link_wifi_connected()) {
        snprintf(buf, sizeof(buf), "Verbunden · %s", grow_link_wifi_ssid());
        lv_label_set_text(s_ui.wifi_stat, buf);
    } else {
        lv_label_set_text(s_ui.wifi_stat, "Nicht verbunden");
    }
    lv_label_set_text(s_ui.wifi_msg, grow_link_wifi_message());
    if (s_ui.page == PAGE_SETTINGS) {
        bool scanning = grow_link_wifi_scanning();
        int count = grow_link_wifi_count();
        if (scanning != s_ui.wifi_was_scanning || count != s_ui.wifi_seen) {
            s_ui.wifi_was_scanning = scanning;
            s_ui.wifi_seen = count;
            paint_wifi_list();
        }
    }

    if (!s_ui.bt_on) {
        lv_label_set_text(s_ui.bt_stat, "Bluetooth aus");
    } else if (grow_bt_visible()) {
        lv_label_set_text(s_ui.bt_stat, "Sichtbar als Growpanel");
    } else {
        lv_label_set_text(s_ui.bt_stat, "Bluetooth startet");
    }
    if (s_ui.bt_on) lv_obj_add_state(s_ui.sw_bt, LV_STATE_CHECKED);
    else lv_obj_clear_state(s_ui.sw_bt, LV_STATE_CHECKED);

    s_updating = false;
}
