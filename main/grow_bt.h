#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* BLE name phones can see. The C6 has no classic Bluetooth.
 * A connected Mac writes "light ON" and reads back "light=1 fan=1 ...". */
void grow_bt_start(void);
void grow_bt_set_visible(bool on);
bool grow_bt_visible(void);
void grow_bt_publish_state(void);

#ifdef __cplusplus
}
#endif
