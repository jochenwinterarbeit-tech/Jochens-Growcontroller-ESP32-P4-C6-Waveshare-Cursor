#include "grow_link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <sys/time.h>

#include "esp_sntp.h"
#include "mqtt_client.h"
#include "nvs_flash.h"

static const char *TAG = "growlink";

static grow_state_t *s_state;
static esp_mqtt_client_handle_t s_mqtt;
static SemaphoreHandle_t s_lock;
static bool s_wifi_up;
static bool s_mqtt_up;
static char s_id[24];
static int s_publish_div;
static bool s_radio_ready;
static bool s_wifi_enabled = true;
static volatile bool s_scan_req;
static volatile bool s_scan_busy;
static wifi_ap_record_t s_aps[12];
static uint16_t s_ap_n;
static char s_join_ssid[33];
static char s_join_pass[65];
static volatile bool s_join_req;
static volatile bool s_sta_started;
static TickType_t s_reconnect_at;
static char s_wifi_msg[48];
static bool s_sntp_started;

static void on_time_sync(struct timeval *tv)
{
    (void)tv;
    ESP_LOGI(TAG, "Uhr synchronisiert");
}

static void start_clock_sync(void)
{
    if (s_sntp_started) {
        return;
    }
    s_sntp_started = true;
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_set_time_sync_notification_cb(on_time_sync);
    esp_sntp_init();
}

typedef struct {
    bool light_on_set;
    bool light_on;
    bool exhaust_set;
    uint8_t exhaust;
    bool fan_set;
    bool fan;
    bool pump_set;
    bool pump;
    bool ai_set;
    bool ai;
    bool bright_set;
    uint8_t bright;
    bool stage_set;
    grow_stage_t stage;
    bool day_set;
    uint16_t day;
} grow_cmd_t;

static grow_cmd_t s_cmd;

static bool on_word(const char *payload, int len)
{
    return (len == 2 && strncasecmp(payload, "ON", 2) == 0) ||
           (len == 1 && payload[0] == '1') ||
           (len == 4 && strncasecmp(payload, "true", 4) == 0);
}

static bool off_word(const char *payload, int len)
{
    return (len == 3 && strncasecmp(payload, "OFF", 3) == 0) ||
           (len == 1 && payload[0] == '0') ||
           (len == 5 && strncasecmp(payload, "false", 5) == 0);
}

static int clamp_int(int value, int lo, int hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

static void remember_switch(const char *topic, const char *payload, int len)
{
    bool on = false;
    if (on_word(payload, len)) {
        on = true;
    } else if (!off_word(payload, len)) {
        return;
    }
    if (strcmp(topic, "light") == 0) {
        s_cmd.light_on_set = true;
        s_cmd.light_on = on;
    } else if (strcmp(topic, "fan") == 0) {
        s_cmd.fan_set = true;
        s_cmd.fan = on;
    } else if (strcmp(topic, "pump") == 0) {
        s_cmd.pump_set = true;
        s_cmd.pump = on;
    } else if (strcmp(topic, "ai") == 0) {
        s_cmd.ai_set = true;
        s_cmd.ai = on;
    }
}

void grow_link_command(const char *name, const char *payload)
{
    if (!s_lock || !name || !name[0] || !payload) {
        return;
    }
    int len = (int)strlen(payload);

    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (strcmp(name, "exhaust") == 0) {
        s_cmd.exhaust_set = true;
        s_cmd.exhaust = (uint8_t)clamp_int(atoi(payload), 0, 100);
        s_cmd.ai_set = true;
        s_cmd.ai = false;
    } else if (strcmp(name, "bright") == 0) {
        s_cmd.bright_set = true;
        s_cmd.bright = (uint8_t)clamp_int(atoi(payload), 15, 255);
    } else if (strcmp(name, "day") == 0) {
        s_cmd.day_set = true;
        s_cmd.day = (uint16_t)clamp_int(atoi(payload), 1, 120);
    } else if (strcmp(name, "stage") == 0) {
        if (strncasecmp(payload, "bluete", 6) == 0 || strncasecmp(payload, "flower", 6) == 0) {
            s_cmd.stage_set = true;
            s_cmd.stage = GROW_STAGE_FLOWER;
        } else if (strncasecmp(payload, "vegetation", 10) == 0 || strncasecmp(payload, "veg", 3) == 0) {
            s_cmd.stage_set = true;
            s_cmd.stage = GROW_STAGE_VEG;
        }
    } else {
        remember_switch(name, payload, len);
    }
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "Befehl %s %s", name, payload);
}

static void on_command(const char *topic, int topic_len, const char *payload, int len)
{
    const char *leaf = NULL;
    for (int i = 0; i < topic_len; i++) {
        if (topic[i] == '/') {
            leaf = topic + i + 1;
        }
    }
    if (!leaf || !*leaf) {
        return;
    }
    char name[16];
    size_t n = strlen(leaf);
    if (n >= sizeof(name)) {
        return;
    }
    memcpy(name, leaf, n + 1);

    char value[48];
    if (len < 0) {
        len = 0;
    }
    if (len >= (int)sizeof(value)) {
        len = (int)sizeof(value) - 1;
    }
    if (payload && len > 0) {
        memcpy(value, payload, (size_t)len);
    }
    value[len] = '\0';
    grow_link_command(name, value);
}

void grow_link_format_state(char *buf, size_t len)
{
    if (!buf || len == 0) {
        return;
    }
    buf[0] = '\0';
    if (!s_state) {
        return;
    }
    snprintf(buf, len,
             "light=%d fan=%d pump=%d ai=%d exhaust=%u bright=%u day=%u stage=%s",
             s_state->light_on ? 1 : 0,
             s_state->circ_fan_on ? 1 : 0,
             s_state->pump_enabled ? 1 : 0,
             s_state->ai_enabled ? 1 : 0,
             s_state->exhaust_pct,
             s_state->display_brightness,
             s_state->day_in_stage,
             s_state->stage == GROW_STAGE_FLOWER ? "bluete" : "vegetation");
}

static void publish_discovery_one(const char *component, const char *object, const char *json)
{
    char topic[96];
    snprintf(topic, sizeof(topic), "homeassistant/%s/%s/%s/config", component, s_id, object);
    esp_mqtt_client_publish(s_mqtt, topic, json, 0, 1, 1);
}

static void publish_discovery(void)
{
    char device[160];
    snprintf(device, sizeof(device),
             "\"device\":{\"identifiers\":[\"%s\"],\"name\":\"Growpanel\",\"mf\":\"Waveshare\",\"mdl\":\"ESP32-P4-C6\"}",
             s_id);

    char body[640];
    snprintf(body, sizeof(body),
             "{\"name\":\"Temperatur\",\"unique_id\":\"%s_temp\",\"state_topic\":\"growpanel/state\","
             "\"unit_of_measurement\":\"\\u00b0C\",\"device_class\":\"temperature\",\"state_class\":\"measurement\","
             "\"value_template\":\"{{ value_json.temp }}\",%s}",
             s_id, device);
    publish_discovery_one("sensor", "temp", body);

    snprintf(body, sizeof(body),
             "{\"name\":\"Luftfeuchte\",\"unique_id\":\"%s_rh\",\"state_topic\":\"growpanel/state\","
             "\"unit_of_measurement\":\"%%\",\"device_class\":\"humidity\",\"state_class\":\"measurement\","
             "\"value_template\":\"{{ value_json.rh }}\",%s}",
             s_id, device);
    publish_discovery_one("sensor", "rh", body);

    snprintf(body, sizeof(body),
             "{\"name\":\"VPD\",\"unique_id\":\"%s_vpd\",\"state_topic\":\"growpanel/state\","
             "\"unit_of_measurement\":\"kPa\",\"state_class\":\"measurement\","
             "\"value_template\":\"{{ value_json.vpd }}\",%s}",
             s_id, device);
    publish_discovery_one("sensor", "vpd", body);

    snprintf(body, sizeof(body),
             "{\"name\":\"Substrat\",\"unique_id\":\"%s_soil\",\"state_topic\":\"growpanel/state\","
             "\"unit_of_measurement\":\"%%\",\"state_class\":\"measurement\","
             "\"value_template\":\"{{ value_json.soil }}\",%s}",
             s_id, device);
    publish_discovery_one("sensor", "soil", body);

    const char *switches[][3] = {
        {"light", "Licht", "light_on"},
        {"fan", "Umluft", "fan"},
        {"pump", "Bewaesserung", "pump"},
        {"ai", "KI", "ai"},
    };
    for (size_t i = 0; i < 4; i++) {
        snprintf(body, sizeof(body),
                 "{\"name\":\"%s\",\"unique_id\":\"%s_%s\",\"state_topic\":\"growpanel/state\","
                 "\"command_topic\":\"growpanel/cmd/%s\",\"payload_on\":\"ON\",\"payload_off\":\"OFF\","
                 "\"value_template\":\"{{ 'ON' if value_json.%s else 'OFF' }}\",%s}",
                 switches[i][1], s_id, switches[i][0], switches[i][0], switches[i][2], device);
        publish_discovery_one("switch", switches[i][0], body);
    }

    snprintf(body, sizeof(body),
             "{\"name\":\"Abluft\",\"unique_id\":\"%s_exhaust\",\"state_topic\":\"growpanel/state\","
             "\"command_topic\":\"growpanel/cmd/exhaust\",\"min\":0,\"max\":100,\"step\":1,"
             "\"unit_of_measurement\":\"%%\",\"value_template\":\"{{ value_json.exhaust }}\",%s}",
             s_id, device);
    publish_discovery_one("number", "exhaust", body);

    snprintf(body, sizeof(body),
             "{\"name\":\"Bildschirmhelligkeit\",\"unique_id\":\"%s_bright\",\"state_topic\":\"growpanel/state\","
             "\"command_topic\":\"growpanel/cmd/bright\",\"min\":15,\"max\":255,\"step\":1,"
             "\"value_template\":\"{{ value_json.bright }}\",%s}",
             s_id, device);
    publish_discovery_one("number", "bright", body);

    snprintf(body, sizeof(body),
             "{\"name\":\"Tag\",\"unique_id\":\"%s_day\",\"state_topic\":\"growpanel/state\","
             "\"command_topic\":\"growpanel/cmd/day\",\"min\":1,\"max\":120,\"step\":1,"
             "\"value_template\":\"{{ value_json.day }}\",%s}",
             s_id, device);
    publish_discovery_one("number", "day", body);
}

static void mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t ev = data;
    (void)arg;
    (void)base;
    if (id == MQTT_EVENT_CONNECTED) {
        s_mqtt_up = true;
        esp_mqtt_client_subscribe(s_mqtt, "growpanel/cmd/#", 1);
        publish_discovery();
        s_publish_div = 0;
        ESP_LOGI(TAG, "MQTT verbunden, Home Assistant sieht das Panel");
    } else if (id == MQTT_EVENT_DISCONNECTED) {
        s_mqtt_up = false;
        ESP_LOGW(TAG, "MQTT getrennt");
    } else if (id == MQTT_EVENT_ERROR) {
        ESP_LOGE(TAG, "MQTT-Fehler, Broker %s", CONFIG_GROW_MQTT_URI);
    } else if (id == MQTT_EVENT_DATA) {
        char topic[64];
        int n = ev->topic_len < (int)sizeof(topic) - 1 ? ev->topic_len : (int)sizeof(topic) - 1;
        memcpy(topic, ev->topic, n);
        topic[n] = '\0';
        if (strncmp(topic, "growpanel/cmd/", 14) == 0) {
            on_command(topic, n, ev->data, ev->data_len);
        }
    }
}

static void start_mqtt(void)
{
    if (s_mqtt || !strlen(CONFIG_GROW_MQTT_URI)) {
        return;
    }
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_GROW_MQTT_URI,
    };
    if (strlen(CONFIG_GROW_MQTT_USERNAME)) {
        cfg.credentials.username = CONFIG_GROW_MQTT_USERNAME;
        cfg.credentials.authentication.password = CONFIG_GROW_MQTT_PASSWORD;
    }
    s_mqtt = esp_mqtt_client_init(&cfg);
    if (!s_mqtt) {
        ESP_LOGE(TAG, "MQTT-Client fehlt");
        return;
    }
    esp_mqtt_client_register_event(s_mqtt, ESP_EVENT_ANY_ID, mqtt_event, NULL);
    esp_mqtt_client_start(s_mqtt);
}

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        s_sta_started = true;
        ESP_LOGI(TAG, "WLAN-Radio bereit");
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disc = data;
        s_wifi_up = false;
        s_mqtt_up = false;
        ESP_LOGW(TAG, "WLAN getrennt, Grund %u", disc ? disc->reason : 0);
        if (s_wifi_enabled && s_join_ssid[0] && s_reconnect_at == 0) {
            s_reconnect_at = xTaskGetTickCount() + pdMS_TO_TICKS(12000);
            if (s_reconnect_at == 0) {
                s_reconnect_at = 1;
            }
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_reconnect_at = 0;
        s_wifi_up = true;
        ESP_LOGI(TAG, "WLAN steht, Broker %s", CONFIG_GROW_MQTT_URI);
        start_clock_sync();
        start_mqtt();
    }
}

static void scan_networks(void)
{
    wifi_scan_config_t scan = {
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active.min = 120,
        .scan_time.active.max = 350,
    };
    s_scan_busy = true;
    esp_err_t err = esp_wifi_scan_start(&scan, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "WLAN-Suche fehlgeschlagen: %s", esp_err_to_name(err));
        s_ap_n = 0;
        snprintf(s_wifi_msg, sizeof(s_wifi_msg), "Suche fehlgeschlagen");
        s_scan_busy = false;
        return;
    }
    uint16_t count = 0;
    esp_wifi_scan_get_ap_num(&count);
    ESP_LOGI(TAG, "WLAN an, %u Netze gefunden", count);
    if (count > 12) {
        count = 12;
    }
    s_ap_n = 0;
    if (count > 0 && esp_wifi_scan_get_ap_records(&count, s_aps) == ESP_OK) {
        s_ap_n = count;
        for (uint16_t i = 0; i < count; i++) {
            ESP_LOGI(TAG, "  %s  %d dBm", (const char *)s_aps[i].ssid, s_aps[i].rssi);
        }
    }
    if (s_ap_n == 0) {
        snprintf(s_wifi_msg, sizeof(s_wifi_msg), "Keine Netze gefunden");
    } else {
        s_wifi_msg[0] = 0;
    }
    s_scan_busy = false;
}

static void fill_sta_config(wifi_config_t *sta)
{
    memset(sta, 0, sizeof(*sta));
    strncpy((char *)sta->sta.ssid, s_join_ssid, sizeof(sta->sta.ssid) - 1);
    strncpy((char *)sta->sta.password, s_join_pass, sizeof(sta->sta.password) - 1);
    sta->sta.threshold.authmode = s_join_pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    sta->sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    sta->sta.pmf_cfg.capable = true;
    sta->sta.pmf_cfg.required = false;
    sta->sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
}

static void join_network(void)
{
    wifi_config_t sta;
    fill_sta_config(&sta);
    esp_wifi_disconnect();
    if (esp_wifi_set_config(WIFI_IF_STA, &sta) != ESP_OK || esp_wifi_connect() != ESP_OK) {
        snprintf(s_wifi_msg, sizeof(s_wifi_msg), "Anmeldung fehlgeschlagen");
        return;
    }
    snprintf(s_wifi_msg, sizeof(s_wifi_msg), "Verbinde %s", s_join_ssid);
}

static void link_task(void *arg)
{
    (void)arg;
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    err = esp_event_loop_create_default();
    if (err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_id, sizeof(s_id), "growpanel_%02x%02x%02x", mac[3], mac[4], mac[5]);

    esp_netif_create_default_wifi_sta();
    wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&wifi_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "C6-WLAN startet nicht: %s", esp_err_to_name(err));
        vTaskDelete(NULL);
        return;
    }
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_country_code("DE", false));

    if (strlen(CONFIG_GROW_WIFI_SSID)) {
        strncpy(s_join_ssid, CONFIG_GROW_WIFI_SSID, sizeof(s_join_ssid) - 1);
        strncpy(s_join_pass, CONFIG_GROW_WIFI_PASSWORD, sizeof(s_join_pass) - 1);
        wifi_config_t sta;
        fill_sta_config(&sta);
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    }

    ESP_ERROR_CHECK(esp_wifi_start());
    esp_wifi_set_ps(WIFI_PS_NONE);
    s_radio_ready = true;
    for (int i = 0; i < 50 && !s_sta_started; i++) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (s_join_ssid[0]) {
        bool seen = false;
        ESP_LOGI(TAG, "Suche %s ueber das C6", s_join_ssid);
        scan_networks();
        if (s_ap_n == 0) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            scan_networks();
        }
        for (uint16_t i = 0; i < s_ap_n; i++) {
            if (strcmp((const char *)s_aps[i].ssid, s_join_ssid) == 0) {
                seen = true;
                ESP_LOGI(TAG, "Netz sichtbar, %d dBm, auth %d", s_aps[i].rssi, s_aps[i].authmode);
            }
        }
        if (!seen) {
            ESP_LOGW(TAG, "Netz im 2.4-GHz-Band nicht sichtbar");
        }
        esp_wifi_connect();
    } else {
        ESP_LOGW(TAG, "WLAN ist an. Netz auf dem Panel waehlen.");
    }

    while (true) {
        if (s_join_req && s_wifi_enabled) {
            s_join_req = false;
            join_network();
        }
        if (s_scan_req && s_wifi_enabled) {
            s_scan_req = false;
            scan_networks();
        }
        if (s_reconnect_at && xTaskGetTickCount() >= s_reconnect_at && s_wifi_enabled && s_join_ssid[0]) {
            s_reconnect_at = 0;
            esp_wifi_connect();
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

void grow_link_start(grow_state_t *state)
{
    s_state = state;
    s_lock = xSemaphoreCreateMutex();
    xTaskCreate(link_task, "growlink", 8192, NULL, 4, NULL);
}

void grow_link_apply(grow_state_t *state)
{
    if (!s_lock) {
        return;
    }
    grow_cmd_t cmd;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    cmd = s_cmd;
    memset(&s_cmd, 0, sizeof(s_cmd));
    xSemaphoreGive(s_lock);

    if (cmd.ai_set) {
        grow_state_set_ai_enabled(state, cmd.ai);
    }
    if (cmd.light_on_set) {
        state->light_on = cmd.light_on;
    }
    if (cmd.exhaust_set) {
        state->exhaust_pct = cmd.exhaust;
        state->exhaust_on = cmd.exhaust > 0;
    }
    if (cmd.fan_set) {
        state->circ_fan_on = cmd.fan;
    }
    if (cmd.pump_set) {
        grow_state_set_pump_enabled(state, cmd.pump);
    }
    if (cmd.bright_set) {
        state->display_brightness = cmd.bright;
    }
    if (cmd.stage_set) {
        grow_state_set_stage(state, cmd.stage);
    }
    if (cmd.day_set) {
        state->day_in_stage = cmd.day;
    }
    (void)s_state;
}

bool grow_link_wifi_ready(void)
{
    return s_radio_ready;
}

bool grow_link_wifi_connected(void)
{
    return s_wifi_up;
}

const char *grow_link_wifi_ssid(void)
{
    return s_join_ssid;
}

bool grow_link_wifi_enabled(void)
{
    return s_wifi_enabled;
}

void grow_link_wifi_set_enabled(bool on)
{
    s_wifi_enabled = on;
    if (!s_radio_ready) {
        return;
    }
    if (on) {
        esp_wifi_start();
        s_scan_req = true;
    } else {
        s_wifi_up = false;
        s_scan_req = false;
        esp_wifi_disconnect();
        esp_wifi_stop();
        s_wifi_msg[0] = 0;
    }
}

void grow_link_wifi_scan(void)
{
    if (s_wifi_enabled && s_radio_ready) {
        s_scan_req = true;
        snprintf(s_wifi_msg, sizeof(s_wifi_msg), "Sucht Netze");
    }
}

bool grow_link_wifi_scanning(void)
{
    return s_scan_busy || s_scan_req;
}

int grow_link_wifi_count(void)
{
    return s_ap_n;
}

bool grow_link_wifi_get(int index, char *ssid, size_t ssid_len, int *rssi, bool *secure)
{
    if (index < 0 || index >= s_ap_n || !ssid || ssid_len == 0) {
        return false;
    }
    strncpy(ssid, (const char *)s_aps[index].ssid, ssid_len - 1);
    ssid[ssid_len - 1] = 0;
    if (rssi) {
        *rssi = s_aps[index].rssi;
    }
    if (secure) {
        *secure = s_aps[index].authmode != WIFI_AUTH_OPEN;
    }
    return true;
}

void grow_link_wifi_join(const char *ssid, const char *password)
{
    if (!ssid || !ssid[0]) {
        return;
    }
    strncpy(s_join_ssid, ssid, sizeof(s_join_ssid) - 1);
    s_join_ssid[sizeof(s_join_ssid) - 1] = 0;
    strncpy(s_join_pass, password ? password : "", sizeof(s_join_pass) - 1);
    s_join_pass[sizeof(s_join_pass) - 1] = 0;
    s_join_req = true;
}

const char *grow_link_wifi_message(void)
{
    return s_wifi_msg;
}

void grow_link_publish(const grow_state_t *state)
{
    if (!s_mqtt_up || !s_mqtt) {
        return;
    }
    if (++s_publish_div < 5) {
        return;
    }
    s_publish_div = 0;

    cJSON *root = cJSON_CreateObject();
    if (!root) {
        return;
    }
    cJSON_AddNumberToObject(root, "temp", state->temp_c);
    cJSON_AddNumberToObject(root, "rh", state->humidity_pct);
    cJSON_AddNumberToObject(root, "vpd", state->vpd_kpa);
    cJSON_AddNumberToObject(root, "soil", state->soil_moisture_pct);
    cJSON_AddNumberToObject(root, "co2", state->co2_ppm);
    cJSON_AddNumberToObject(root, "light", state->light_intensity);
    cJSON_AddBoolToObject(root, "light_on", state->light_on);
    cJSON_AddNumberToObject(root, "exhaust", state->exhaust_pct);
    cJSON_AddBoolToObject(root, "exhaust_on", state->exhaust_on);
    cJSON_AddBoolToObject(root, "fan", state->circ_fan_on);
    cJSON_AddBoolToObject(root, "pump", state->pump_enabled);
    cJSON_AddBoolToObject(root, "ai", state->ai_enabled);
    cJSON_AddNumberToObject(root, "bright", state->display_brightness);
    cJSON_AddNumberToObject(root, "day", state->day_in_stage);
    cJSON_AddStringToObject(root, "stage",
                            state->stage == GROW_STAGE_FLOWER ? "bluete" : "vegetation");
    char *text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!text) {
        return;
    }
    esp_mqtt_client_publish(s_mqtt, "growpanel/state", text, 0, 1, 1);
    cJSON_free(text);
}
