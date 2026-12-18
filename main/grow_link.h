#pragma once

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

#ifdef __cplusplus
}
#endif
