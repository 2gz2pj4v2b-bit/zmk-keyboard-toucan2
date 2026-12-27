#pragma once

#include <lvgl.h>
#include "util.h"

/**
 * "Instrument" status screen (CONFIG_TOUCAN_STATUS_SCREEN=3).
 * Redraws the complete screen: layer name and symbol, connection,
 * both batteries and a typing speed scale. Black on white.
 */
void draw_instrument(lv_obj_t *canvas, const struct status_state *state);

/** Shown right before the keyboard enters deep sleep. */
void draw_instrument_sleep(lv_obj_t *canvas);
