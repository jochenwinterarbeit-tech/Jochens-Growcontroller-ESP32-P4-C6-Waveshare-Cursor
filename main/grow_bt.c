#include "grow_bt.h"

#include <string.h>

#include "esp_log.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "growbt";
static const char *NAME = "Growpanel";

static uint8_t s_addr_type;
static bool s_synced;
static bool s_want = true;

static void start_adv(void);

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        ESP_LOGI(TAG, "Verbindung, status %d", event->connect.status);
        if (event->connect.status != 0 && s_want) {
            start_adv();
        }
        return 0;
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Getrennt, grund %d", event->disconnect.reason);
        if (s_want) {
            start_adv();
        }
        return 0;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (s_want) {
            start_adv();
        }
        return 0;
    default:
        return 0;
    }
}

static void start_adv(void)
{
    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.tx_pwr_lvl_is_present = 1;
    fields.tx_pwr_lvl = BLE_HS_ADV_TX_PWR_LVL_AUTO;
    fields.name = (uint8_t *)NAME;
    fields.name_len = strlen(NAME);
    fields.name_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "Name fehlt in der Ankuendigung, rc %d", rc);
        return;
    }

    struct ble_gap_adv_params params;
    memset(&params, 0, sizeof(params));
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    rc = ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "Sichtbar machen fehlgeschlagen, rc %d", rc);
        return;
    }
    ESP_LOGI(TAG, "Bluetooth sichtbar als %s", NAME);
}

static void on_sync(void)
{
    int rc = ble_hs_util_ensure_addr(0);
    if (rc != 0) {
        ESP_LOGE(TAG, "Adresse fehlt, rc %d", rc);
        return;
    }
    rc = ble_hs_id_infer_auto(0, &s_addr_type);
    if (rc != 0) {
        ESP_LOGE(TAG, "Adresstyp fehlt, rc %d", rc);
        return;
    }
    uint8_t addr[6] = {0};
    ble_hs_id_copy_addr(s_addr_type, addr, NULL);
    ESP_LOGI(TAG, "Bluetooth-Adresse %02x:%02x:%02x:%02x:%02x:%02x",
             addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
    s_synced = true;
    if (s_want) {
        start_adv();
    }
}

static void on_reset(int reason)
{
    s_synced = false;
    ESP_LOGE(TAG, "Bluetooth Reset, grund %d", reason);
}

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void grow_bt_start(void)
{
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Bluetooth startet nicht: %s", esp_err_to_name(err));
        return;
    }
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set(NAME);
    nimble_port_freertos_init(host_task);
}

void grow_bt_set_visible(bool on)
{
    s_want = on;
    if (!s_synced) {
        return;
    }
    if (on) {
        if (!ble_gap_adv_active()) {
            start_adv();
        }
    } else {
        ble_gap_adv_stop();
        ESP_LOGI(TAG, "Bluetooth aus");
    }
}

bool grow_bt_visible(void)
{
    return s_want && s_synced && ble_gap_adv_active();
}
