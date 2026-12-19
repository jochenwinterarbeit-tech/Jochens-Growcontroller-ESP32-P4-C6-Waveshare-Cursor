#pragma once

#include <stddef.h>
#include "grow_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Start Wi-Fi through the C6 and the MQTT link to Home Assistant.
 * Safe to call after the display is up. An empty SSID leaves the radio idle. */
void grow_link_start(grow_state_t *state);

/* Apply commands that arrived from Home Assistant. Call from the UI loop. */
void grow_link_apply(grow_state_t *state);

/* Publish the current readings. Call from the UI loop about once a second. */
void grow_link_publish(const grow_state_t *state);

bool grow_link_wifi_ready(void);
bool grow_link_wifi_connected(void);
const char *grow_link_wifi_ssid(void);
void grow_link_wifi_set_enabled(bool on);
bool grow_link_wifi_enabled(void);
void grow_link_wifi_scan(void);
bool grow_link_wifi_scanning(void);
int grow_link_wifi_count(void);
bool grow_link_wifi_get(int index, char *ssid, size_t ssid_len, int *rssi, bool *secure);
void grow_link_wifi_join(const char *ssid, const char *password);
const char *grow_link_wifi_message(void);

#ifdef __cplusplus
}
#endif
