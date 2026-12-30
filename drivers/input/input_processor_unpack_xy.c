/*
 * SPDX-License-Identifier: MIT
 *
 * Runs on the left half. The trackpad driver on the right half sends x and y in
 * one INPUT_REL_Z message (CONFIG_INPUT_TPS43_PACK_XY), which halves the radio
 * traffic. This input processor turns it back into INPUT_REL_X and INPUT_REL_Y.
 * It has to be the first processor in every list of the trackpad listener.
 */
#define DT_DRV_COMPAT toucan_input_processor_unpack_xy

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <drivers/input_processor.h>

static int unpack_xy_handle_event(const struct device *dev, struct input_event *event,
                                  uint32_t param1, uint32_t param2,
                                  struct zmk_input_processor_state *state) {
    if (event->type != INPUT_EV_REL || event->code != INPUT_REL_Z) {
        return ZMK_INPUT_PROC_CONTINUE;
    }

    const int16_t x = (int16_t)((uint32_t)event->value >> 16);
    const int16_t y = (int16_t)((uint32_t)event->value & 0xFFFF);

    /* This is the input thread itself, so it must not wait for room in its own queue */
    if (input_report_rel(event->dev, INPUT_REL_X, x, false, K_NO_WAIT) == 0) {
        input_report_rel(event->dev, INPUT_REL_Y, y, true, K_NO_WAIT);
    }

    /* The listener may still look at this event, do not let it send an empty mouse report */
    event->sync = false;
    return ZMK_INPUT_PROC_STOP;
}

static struct zmk_input_processor_driver_api unpack_xy_driver_api = {
    .handle_event = unpack_xy_handle_event,
};

#define UNPACK_XY_INST(n)                                                                          \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                                  \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &unpack_xy_driver_api);

DT_INST_FOREACH_STATUS_OKAY(UNPACK_XY_INST)
