#pragma once

#include <stdint.h>
#include "grow_state.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*grow_ui_brightness_cb_t)(uint8_t brightness, void *user_ctx);

typedef struct {
    grow_state_t *state;
    grow_ui_brightness_cb_t on_brightness;
    void *cb_ctx;
} grow_ui_config_t;

void grow_ui_init(const grow_ui_config_t *cfg);
void grow_ui_refresh(void);

#ifdef __cplusplus
}
#endif
