#include "grow_bt.h"

#include <string.h>

#include "esp_log.h"
#include "grow_link.h"
#include "host/ble_att.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "host/ble_hs_mbuf.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "growbt";
static const char *NAME = "Growpanel";

/* 8F1C0001-7B3A-4C2E-9D11-6A5B4C3D2E1F and the two characteristics, little endian. */
static const ble_uuid128_t s_svc_uuid =
    BLE_UUID128_INIT(0x1f, 0x2e, 0x3d, 0x4c, 0x5b, 0x6a, 0x11, 0x9d,
                     0x2e, 0x4c, 0x3a, 0x7b, 0x01, 0x00, 0x1c, 0x8f);
static const ble_uuid128_t s_cmd_uuid =
    BLE_UUID128_INIT(0x1f, 0x2e, 0x3d, 0x4c, 0x5b, 0x6a, 0x11, 0x9d,
                     0x2e, 0x4c, 0x3a, 0x7b, 0x02, 0x00, 0x1c, 0x8f);
static const ble_uuid128_t s_state_uuid =
    BLE_UUID128_INIT(0x1f, 0x2e, 0x3d, 0x4c, 0x5b, 0x6a, 0x11, 0x9d,
                     0x2e, 0x4c, 0x3a, 0x7b, 0x03, 0x00, 0x1c, 0x8f);

static uint8_t s_addr_type;
static bool s_synced;
static bool s_want = true;
static uint16_t s_cmd_handle;
static uint16_t s_state_handle;
static char s_last_state[160];

static void start_adv(void);

static void accept_command(const char *text)
{
    while (*text == ' ') {
        text++;
    }
    const char *sep = strpbrk(text, " =");
    if (!sep || sep == text) {
        ESP_LOGW(TAG, "Befehl unleserlich");
        return;
    }
    char name[16];
    size_t nlen = (size_t)(sep - text);
    if (nlen >= sizeof(name)) {
        return;
    }
    memcpy(name, text, nlen);
    name[nlen] = '\0';
    while (*sep == ' ' || *sep == '=') {
        sep++;
    }
    char value[32];
    strncpy(value, sep, sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0';
    size_t vlen = strlen(value);
    while (vlen > 0 && (value[vlen - 1] == ' ' || value[vlen - 1] == '\n' || value[vlen - 1] == '\r')) {
        value[--vlen] = '\0';
    }
    if (vlen == 0) {
        return;
    }
    grow_link_command(name, value);
}

static int gatt_access(uint16_t conn_handle, uint16_t attr_handle,
                       struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_handle;
    (void)arg;
    if (attr_handle == s_cmd_handle && ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        char buf[80];
        uint16_t len = 0;
        int rc = ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf) - 1, &len);
        if (rc != 0) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        buf[len] = '\0';
        accept_command(buf);
        return 0;
    }
    if (attr_handle == s_state_handle && ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        char text[160];
        grow_link_format_state(text, sizeof(text));
        int rc = os_mbuf_append(ctxt->om, text, strlen(text));
        return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static struct ble_gatt_chr_def s_chrs[] = {
    {
        .uuid = &s_cmd_uuid.u,
        .access_cb = gatt_access,
        .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
        .val_handle = &s_cmd_handle,
    },
    {
        .uuid = &s_state_uuid.u,
        .access_cb = gatt_access,
        .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
        .val_handle = &s_state_handle,
    },
    {0},
};

static struct ble_gatt_svc_def s_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &s_svc_uuid.u,
        .characteristics = s_chrs,
    },
    {0},
};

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
        s_last_state[0] = '\0';
        if (s_want) {
            start_adv();
        }
        return 0;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (s_want) {
            start_adv();
        }
        return 0;
    case BLE_GAP_EVENT_SUBSCRIBE:
        ESP_LOGI(TAG, "Zustand abonnieren %d", event->subscribe.cur_notify);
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
    ble_att_set_preferred_mtu(256);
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
    int rc = ble_gatts_count_cfg(s_svcs);
    if (rc == 0) {
        rc = ble_gatts_add_svcs(s_svcs);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Befehlskanal fehlt, rc %d", rc);
    }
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

void grow_bt_publish_state(void)
{
    if (!s_synced || s_state_handle == 0) {
        return;
    }
    char text[sizeof(s_last_state)];
    grow_link_format_state(text, sizeof(text));
    if (strcmp(text, s_last_state) == 0) {
        return;
    }
    strncpy(s_last_state, text, sizeof(s_last_state) - 1);
    s_last_state[sizeof(s_last_state) - 1] = '\0';
    ble_gatts_chr_updated(s_state_handle);
}
