#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* BLE name phones can see. The C6 has no classic Bluetooth. */
void grow_bt_start(void);
void grow_bt_set_visible(bool on);
bool grow_bt_visible(void);

#ifdef __cplusplus
}
#endif
