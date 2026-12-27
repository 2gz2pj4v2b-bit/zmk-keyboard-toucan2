#include <zephyr/kernel.h>

#include "instrument.h"
#include "../assets/instrument_bitmaps.h"

/* Layout, in pixels on the 144x168 screen */
#define MARGIN 8
#define RIGHT_EDGE 137 /* small text ends just before this column */
#define NAME_Y 7
#define CONN_Y 23
#define SYMBOL_Y 42
#define BAR_W 10
#define BAR_H 70
#define BAR_L_X 110
#define BAR_R_X 127
#define BAR_LABEL_Y 114
#define NEEDLE_Y 130
#define SCALE_BOTTOM 148
#define SCALE_TEXT_Y 153

#define WPM_MAX 120
#define BATTERY_LOW 10

struct layer_look {
    const struct bitmap *name;
    const struct bitmap *solid;
    const struct bitmap *line;
};

/* Same order as the layers in config/toucan.keymap. Further layers use the last entry. */
static const struct layer_look looks[] = {
    {&name_base, &sym_base_solid, &sym_base_line},
    {&name_rhino, &sym_rhino_solid, &sym_rhino_line},
    {&name_blender, &sym_blender_solid, &sym_blender_line},
    {&name_num, &sym_num_solid, &sym_num_line},
    {&name_sym, &sym_sym_solid, &sym_sym_line},
    {&name_adj, &sym_adj_solid, &sym_adj_line},
    {&name_mou, &sym_mou_solid, &sym_mou_line},
};

static const struct bitmap *const digits[] = {
    &txt_d0, &txt_d1, &txt_d2, &txt_d3, &txt_d4, &txt_d5, &txt_d6, &txt_d7, &txt_d8, &txt_d9,
};

/*
 * LVGL_BACKGROUND is lv_color_black(): the Sharp panel driver inverts, so it is
 * the light, reflective state on the glass. Ink is LVGL_FOREGROUND.
 *
 * The canvas buffer is written directly, so one redraw is one invalidation.
 */
static lv_color_t *pixels(lv_obj_t *canvas) {
    return (lv_color_t *)lv_canvas_get_img(canvas)->data;
}

static void fill(lv_color_t *buf, int x, int y, int w, int h, bool ink) {
    const lv_color_t color = ink ? LVGL_FOREGROUND : LVGL_BACKGROUND;

    for (int row = MAX(y, 0); row < MIN(y + h, SCREEN_HEIGHT); row++) {
        for (int col = MAX(x, 0); col < MIN(x + w, SCREEN_WIDTH); col++) {
            buf[row * SCREEN_WIDTH + col] = color;
        }
    }
}

static void blit(lv_color_t *buf, int x, int y, const struct bitmap *bmp, bool ink) {
    const int stride = (bmp->w + 7) / 8;

    for (int row = 0; row < bmp->h; row++) {
        for (int col = 0; col < bmp->w; col++) {
            if (bmp->bits[row * stride + col / 8] & (0x80 >> (col % 8))) {
                fill(buf, x + col, y + row, 1, 1, ink);
            }
        }
    }
}

static void draw_connection(lv_color_t *buf, const struct status_state *state) {
    if (state->selected_endpoint.transport == ZMK_TRANSPORT_USB) {
        blit(buf, RIGHT_EDGE - txt_usb.w, CONN_Y, &txt_usb, true);
        return;
    }

    const struct bitmap *profile = digits[CLAMP(state->active_profile_index + 1, 0, 9)];
    const int x = RIGHT_EDGE - profile->w;

    blit(buf, x, CONN_Y, profile, true);
    blit(buf, x - 4 - txt_bt.w, CONN_Y, &txt_bt, true);
}

static void draw_battery(lv_color_t *buf, int x, uint8_t level, const struct bitmap *label) {
    const int filled = (BAR_H * MIN(level, 100) + 50) / 100;
    /* 0 means "not reported yet", e.g. while the right half is not connected */
    const bool low = level > 0 && level <= BATTERY_LOW;

    fill(buf, x, SYMBOL_Y, BAR_W, BAR_H, true);
    fill(buf, x + 1, SYMBOL_Y + 1, BAR_W - 2, BAR_H - 2, false);
    fill(buf, x, SYMBOL_Y + BAR_H - filled, BAR_W, filled, true);

    if (low) {
        fill(buf, x, BAR_LABEL_Y, BAR_W, 10, true);
    }
    blit(buf, x + (BAR_W - label->w) / 2, BAR_LABEL_Y + 2, label, !low);
}

static void draw_number(lv_color_t *buf, int center, int value) {
    const struct bitmap *tens = digits[value / 10];
    const struct bitmap *ones = digits[value % 10];
    const int x = center - (tens->w + 1 + ones->w) / 2;

    blit(buf, x, SCALE_TEXT_Y, tens, true);
    blit(buf, x + tens->w + 1, SCALE_TEXT_Y, ones, true);
}

/* One pixel is one word per minute. */
static void draw_speed(lv_color_t *buf, uint8_t wpm) {
    for (int v = 0; v <= 128; v += 4) {
        const int h = (v % 40 == 0) ? 10 : 4;
        fill(buf, MARGIN + v, SCALE_BOTTOM - h, 1, h, true);
    }

    blit(buf, MARGIN, SCALE_TEXT_Y, &txt_d0, true);
    draw_number(buf, MARGIN + 40, 40);
    draw_number(buf, MARGIN + 80, 80);
    blit(buf, RIGHT_EDGE - txt_wpm.w, SCALE_TEXT_Y, &txt_wpm, true);

    fill(buf, MARGIN - 1 + MIN(wpm, WPM_MAX), NEEDLE_Y, 3, SCALE_BOTTOM - NEEDLE_Y, true);
}

void draw_instrument(lv_obj_t *canvas, const struct status_state *state) {
    lv_color_t *buf = pixels(canvas);
    const struct layer_look *look = &looks[MIN(state->layer_index, ARRAY_SIZE(looks) - 1)];
    const bool connected = state->selected_endpoint.transport == ZMK_TRANSPORT_USB ||
                           state->active_profile_connected;

    fill(buf, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, false);

    blit(buf, MARGIN, NAME_Y, look->name, true);
    draw_connection(buf, state);
    blit(buf, MARGIN, SYMBOL_Y, connected ? look->solid : look->line, true);
    draw_battery(buf, BAR_L_X, state->battery, state->charging ? &txt_plus : &txt_l);
    draw_battery(buf, BAR_R_X, state->battery_p, &txt_r);
    draw_speed(buf, state->wpm);

    lv_obj_invalidate(canvas);
}

void draw_instrument_sleep(lv_obj_t *canvas) {
    lv_color_t *buf = pixels(canvas);

    fill(buf, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, false);
    blit(buf, MARGIN, NAME_Y, &name_sleep, true);
    blit(buf, MARGIN, SYMBOL_Y, &sym_sleep, true);

    lv_obj_invalidate(canvas);
}
