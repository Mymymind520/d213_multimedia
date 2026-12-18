/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Doom demo - LVGL front end.
 *
 * The game core (doom_lib) renders 320x200 8 bit frames.  The port layer
 * (doom_port.c) converts them to the display pixel format and parks them
 * until this file has copied them into an LVGL canvas; everything that
 * touches LVGL runs in the LVGL thread:
 *
 *   +-------------------------------------+----------------+
 *   |                                     |  status / fps  |
 *   |       LVGL canvas (320x200 x N)     |  movement pad  |
 *   |       the Doom frame buffer         |  action keys   |
 *   |                                     |  weapon keys   |
 *   +-------------------------------------+----------------+
 *
 * Touching the canvas drives the movement pad (8 directions); the panel
 * provides fire/use/run/strafe/map/menu and weapon keys.
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

// Doom headers first: doomtype.h defines its own false/true enum values,
// which must not be replaced by the <stdbool.h> macros pulled in by LVGL.
#include "config.h"
#include "doomtype.h"
#include "doomkeys.h"
#include "m_controls.h"
#include "i_video.h"
#include "d_main.h"

#include "lvgl.h"

#include "aic_osal.h"

#include "i_port.h"
#include "doom_port.h"

// D_DoomMain() is the game entry point; d_main.h does not declare it.
extern void D_DoomMain(void);

//----------------------------------------------------------------------------
// LVGL 8 / 9 compatibility

#if LVGL_VERSION_MAJOR >= 9
#define DD_SCREEN()                 lv_screen_active()
#define DD_HOR_RES()                lv_display_get_horizontal_resolution(NULL)
#define DD_VER_RES()                lv_display_get_vertical_resolution(NULL)
#define DD_OBJ_DELETE(o)            lv_obj_delete(o)
#define DD_TIMER_DELETE(t)          lv_timer_delete(t)
#define DD_BTN_CREATE(p)            lv_button_create(p)
#define DD_INDEV_ACTIVE()           lv_indev_active()
#define DD_OBJ_REMOVE_FLAG(o, f)    lv_obj_remove_flag((o), (f))
#define DD_OBJ_TO_BACKGROUND(o)     lv_obj_move_to_index((o), 0)
#else
#define DD_SCREEN()                 lv_scr_act()
#define DD_HOR_RES()                lv_disp_get_hor_res(NULL)
#define DD_VER_RES()                lv_disp_get_ver_res(NULL)
#define DD_OBJ_DELETE(o)            lv_obj_del(o)
#define DD_TIMER_DELETE(t)          lv_timer_del(t)
#define DD_BTN_CREATE(p)            lv_btn_create(p)
#define DD_INDEV_ACTIVE()           lv_indev_get_act()
#define DD_OBJ_REMOVE_FLAG(o, f)    lv_obj_clear_flag((o), (f))
#define DD_OBJ_TO_BACKGROUND(o)     lv_obj_move_background(o)
#endif

#if LV_COLOR_DEPTH == 16
#define DD_CANVAS_FORMAT            LV_COLOR_FORMAT_RGB565
#define DD_BPP                      2
#else
#define DD_CANVAS_FORMAT            LV_COLOR_FORMAT_ARGB8888
#define DD_BPP                      4
#endif

//----------------------------------------------------------------------------
// configuration

#define DD_MAX_SCALE        3
#define DD_FRAME_PERIOD_MS  10
#define DD_GAME_STACK_SIZE  65536
#define DD_GAME_PRIO        22

#define DD_PANEL_MIN_W      128
#define DD_PANEL_MAX_W      190

#define DD_PAD_BTN_W        54
#define DD_PAD_BTN_H        32
#define DD_IWAD_PROBE_MS    500

//----------------------------------------------------------------------------
// state

static lv_obj_t *s_canvas;
static lv_obj_t *s_panel;
static lv_obj_t *s_status_label;
static lv_obj_t *s_fps_label;
static lv_obj_t *s_key_label;
static lv_timer_t *s_timer;

#if LVGL_VERSION_MAJOR >= 9
static lv_draw_buf_t *s_draw_buf;
#endif

static void *s_canvas_data;
static int s_canvas_stride;
static int s_canvas_w;
static int s_canvas_h;
static int s_scale = 1;

static uint32_t s_frames;
static uint32_t s_fps_tick;
static uint32_t s_fps;

static int s_initialised;
static int s_stopped_shown;
static int s_running_shown;
static int s_game_started;
static uint32_t s_probe_tick;

// keys currently held by the on-screen movement pad (up, down, left, right)
static int s_pad_state[4];
static int s_pad_key[4];

//----------------------------------------------------------------------------
// prototypes

static void canvas_event_cb(lv_event_t *event);
static void pad_release_all(void);
static void doom_demo_start_game(const char *wad);

//----------------------------------------------------------------------------
// small helpers

static void post_key(int key, int pressed)
{
    doom_port_post_key(pressed, key);

    // On screen feedback: it shows that the touch panel and the buttons
    // deliver events even when the game itself is not running.
    if (s_key_label != NULL) {
        lv_label_set_text_fmt(s_key_label, "key %s 0x%02x",
                              pressed ? "down" : "up",
                              (unsigned)(key & 0xff));
    }
}

static void post_key_tap(int key)
{
    post_key(key, 1);
    post_key(key, 0);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, color, 0);

    return label;
}

static int panel_width(void)
{
    int panel_w = (int)DD_HOR_RES() / 4;

    if (panel_w < DD_PANEL_MIN_W)
        panel_w = DD_PANEL_MIN_W;
    if (panel_w > DD_PANEL_MAX_W)
        panel_w = DD_PANEL_MAX_W;

    return panel_w;
}

//----------------------------------------------------------------------------
// canvas

static void canvas_release(void)
{
    if (s_canvas) {
        DD_OBJ_DELETE(s_canvas);
        s_canvas = NULL;
    }

#if LVGL_VERSION_MAJOR >= 9
    if (s_draw_buf) {
        lv_draw_buf_destroy(s_draw_buf);
        s_draw_buf = NULL;
    }
#endif

    s_canvas_data = NULL;
    s_canvas_stride = 0;
    s_canvas_w = 0;
    s_canvas_h = 0;
}

static int canvas_create(int scale)
{
    int w = SCREENWIDTH * scale;
    int h = SCREENHEIGHT * scale;

    canvas_release();

#if LVGL_VERSION_MAJOR >= 9
    s_draw_buf = lv_draw_buf_create((uint32_t)w, (uint32_t)h, DD_CANVAS_FORMAT,
                                   LV_STRIDE_AUTO);
    if (s_draw_buf == NULL) {
        printf("doom_demo: canvas buffer allocation failed\n");
        return -1;
    }

    s_canvas_data = s_draw_buf->data;
    s_canvas_stride = (int)s_draw_buf->header.stride;

    // black until the first frame arrives
    memset(s_canvas_data, 0, s_draw_buf->data_size);
#else
    {
        size_t bytes = (size_t)w * h * DD_BPP;

        s_canvas_data = lv_mem_alloc(bytes);
        if (s_canvas_data == NULL) {
            printf("doom_demo: canvas buffer allocation failed\n");
            return -1;
        }
        memset(s_canvas_data, 0, bytes);
        s_canvas_stride = w * DD_BPP;
    }
#endif

    s_canvas = lv_canvas_create(DD_SCREEN());

#if LVGL_VERSION_MAJOR >= 9
    lv_canvas_set_draw_buf(s_canvas, s_draw_buf);
#else
    lv_canvas_set_buffer(s_canvas, s_canvas_data, w, h,
                         LV_IMG_CF_TRUE_COLOR_ALPHA);
#endif

    lv_obj_set_size(s_canvas, w, h);
    lv_obj_set_style_pad_all(s_canvas, 0, 0);
    lv_obj_set_style_border_width(s_canvas, 0, 0);
    lv_obj_set_style_radius(s_canvas, 0, 0);
    DD_OBJ_REMOVE_FLAG(s_canvas, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_add_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_canvas, canvas_event_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(s_canvas, canvas_event_cb, LV_EVENT_PRESS_LOST, NULL);

    s_canvas_w = w;
    s_canvas_h = h;
    s_scale = scale;

    return 0;
}

// Copy the 320x200 frame into the (possibly scaled) canvas buffer with
// nearest neighbour scaling.

static void blit16(void *dst, int stride, const void *src, int w, int h, int scale)
{
    const uint16_t *s = (const uint16_t *)src;
    unsigned char *d = (unsigned char *)dst;
    int x, y, sx, sy;

    for (y = 0; y < h; y++) {
        const uint16_t *srow = s + (size_t)y * w;

        for (sy = 0; sy < scale; sy++) {
            uint16_t *drow = (uint16_t *)(d + (size_t)(y * scale + sy) * stride);

            for (x = 0; x < w; x++) {
                uint16_t c = srow[x];
                uint16_t *p = drow + x * scale;

                for (sx = 0; sx < scale; sx++)
                    p[sx] = c;
            }
        }
    }
}

static void blit32(void *dst, int stride, const void *src, int w, int h, int scale)
{
    const uint32_t *s = (const uint32_t *)src;
    unsigned char *d = (unsigned char *)dst;
    int x, y, sx, sy;

    for (y = 0; y < h; y++) {
        const uint32_t *srow = s + (size_t)y * w;

        for (sy = 0; sy < scale; sy++) {
            uint32_t *drow = (uint32_t *)(d + (size_t)(y * scale + sy) * stride);

            for (x = 0; x < w; x++) {
                uint32_t c = srow[x];
                uint32_t *p = drow + x * scale;

                for (sx = 0; sx < scale; sx++)
                    p[sx] = c;
            }
        }
    }
}

static void blit_frame(const void *src, int w, int h, int bpp, int scale)
{
    if (s_canvas_data == NULL)
        return;

    if (w != SCREENWIDTH || h != SCREENHEIGHT)
        return;

    if (bpp == 2)
        blit16(s_canvas_data, s_canvas_stride, src, w, h, scale);
    else
        blit32(s_canvas_data, s_canvas_stride, src, w, h, scale);
}

//----------------------------------------------------------------------------
// movement pad: touching the canvas posts the four movement keys

static void pad_apply(int up, int down, int left, int right)
{
    int want[4];

    want[0] = up;
    want[1] = down;
    want[2] = left;
    want[3] = right;

    for (int i = 0; i < 4; i++) {
        if (want[i] == s_pad_state[i])
            continue;

        post_key(s_pad_key[i], want[i]);
        s_pad_state[i] = want[i];
    }
}

static void pad_release_all(void)
{
    pad_apply(0, 0, 0, 0);
}

static void canvas_event_cb(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *indev;
    lv_point_t point;
    lv_area_t area;
    int dx, dy;
    int up, down, left, right;

    if (s_canvas == NULL)
        return;

    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        pad_release_all();
        return;
    }

    indev = DD_INDEV_ACTIVE();
    if (indev == NULL) {
        pad_release_all();
        return;
    }

    lv_indev_get_point(indev, &point);
    lv_obj_get_coords(s_canvas, &area);

    dx = (int)point.x - (area.x1 + s_canvas_w / 2);
    dy = (int)point.y - (area.y1 + s_canvas_h / 2);

    // dead zone in the middle of the canvas
    up    = dy < -(s_canvas_h / 8);
    down  = dy >  (s_canvas_h / 8);
    left  = dx < -(s_canvas_w / 8);
    right = dx >  (s_canvas_w / 8);

    pad_apply(up, down, left, right);
}

//----------------------------------------------------------------------------
// control panel

// A key that is held while the button is pressed (fire, use, movement...).

static void hold_button_event_cb(lv_event_t *event)
{
    int key = (int)(intptr_t)lv_event_get_user_data(event);
    lv_event_code_t code = lv_event_get_code(event);

    if (code == LV_EVENT_PRESSED)
        post_key(key, 1);
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
        post_key(key, 0);
}

// A key that is only tapped (menu, map, weapon select...).

static void tap_button_event_cb(lv_event_t *event)
{
    int key = (int)(intptr_t)lv_event_get_user_data(event);

    if (lv_event_get_code(event) != LV_EVENT_CLICKED)
        return;

    post_key_tap(key);
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *text, int32_t w,
                             int32_t h, lv_event_cb_t cb, int key)
{
    lv_obj_t *btn = DD_BTN_CREATE(parent);
    lv_obj_t *label;

    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2a3a4a), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x3f6f9f), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_PRESSED, (void *)(intptr_t)key);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_RELEASED, (void *)(intptr_t)key);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_PRESS_LOST, (void *)(intptr_t)key);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, (void *)(intptr_t)key);

    label = make_label(btn, text, lv_color_white());
    lv_obj_center(label);

    return btn;
}

// Latched modifier key (run / strafe): the key stays pressed until the
// button is released again.

enum {
    DD_MOD_RUN = 0,
    DD_MOD_STRAFE,
};

static int s_mod_latched[2];

static void modifier_event_cb(lv_event_t *event)
{
    int which = (int)(intptr_t)lv_event_get_user_data(event);
    lv_obj_t *btn = lv_event_get_target(event);
    int key;
    int pressed;

    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED)
        return;

    key = (which == DD_MOD_RUN) ? key_speed : key_strafe;
    pressed = lv_obj_has_state(btn, LV_STATE_CHECKED) ? 1 : 0;

    if (s_mod_latched[which] == pressed)
        return;

    s_mod_latched[which] = pressed;
    post_key(key, pressed);
}

static lv_obj_t *make_modifier_button(lv_obj_t *parent, const char *text, int which)
{
    lv_obj_t *btn = DD_BTN_CREATE(parent);

    lv_obj_set_height(btn, 34);
    lv_obj_set_flex_grow(btn, 1);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2a3a4a), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2f7f4f), LV_STATE_CHECKED);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_event_cb(btn, modifier_event_cb, LV_EVENT_VALUE_CHANGED,
                        (void *)(intptr_t)which);

    make_label(btn, text, lv_color_white());

    return btn;
}

static lv_obj_t *make_row(lv_obj_t *parent)
{
    lv_obj_t *row = lv_obj_create(parent);

    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_column(row, 4, 0);
    lv_obj_set_style_pad_row(row, 4, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    DD_OBJ_REMOVE_FLAG(row, LV_OBJ_FLAG_SCROLLABLE);

    return row;
}

static void panel_create(void)
{
    lv_obj_t *scr = DD_SCREEN();
    lv_obj_t *title;
    lv_obj_t *row;
    lv_obj_t *pad;
    lv_obj_t *btn;
    int i;

    s_panel = lv_obj_create(scr);
    lv_obj_set_size(s_panel, panel_width(), lv_pct(100));
    lv_obj_align(s_panel, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(s_panel, lv_color_hex(0x101820), 0);
    lv_obj_set_style_bg_opa(s_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_panel, 0, 0);
    lv_obj_set_style_radius(s_panel, 0, 0);
    lv_obj_set_style_pad_all(s_panel, 6, 0);
    lv_obj_set_style_pad_row(s_panel, 6, 0);
    lv_obj_set_flex_flow(s_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_panel, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_panel, LV_SCROLLBAR_MODE_OFF);

    title = make_label(s_panel, "DOOM", lv_color_hex(0xffb020));
    lv_obj_set_style_text_letter_space(title, 2, 0);

    s_status_label = make_label(s_panel, "", lv_color_hex(0x9fb4c8));
    lv_label_set_long_mode(s_status_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_status_label, lv_pct(100));

    s_fps_label = make_label(s_panel, "FPS --", lv_color_hex(0x7fd4ff));

    s_key_label = make_label(s_panel, "key --", lv_color_hex(0x6f8090));

    // Movement pad, laid out like a d-pad: up above, down below, left and
    // right at the sides.
    s_pad_key[0] = key_up;
    s_pad_key[1] = key_down;
    s_pad_key[2] = key_left;
    s_pad_key[3] = key_right;

    pad = lv_obj_create(s_panel);
    lv_obj_set_width(pad, lv_pct(100));
    lv_obj_set_height(pad, DD_PAD_BTN_H * 3);
    lv_obj_set_style_bg_opa(pad, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pad, 0, 0);
    lv_obj_set_style_pad_all(pad, 0, 0);
    DD_OBJ_REMOVE_FLAG(pad, LV_OBJ_FLAG_SCROLLABLE);

    btn = make_button(pad, "^", DD_PAD_BTN_W, DD_PAD_BTN_H,
                      hold_button_event_cb, key_up);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, 0);

    btn = make_button(pad, "v", DD_PAD_BTN_W, DD_PAD_BTN_H,
                      hold_button_event_cb, key_down);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, 0);

    btn = make_button(pad, "<", DD_PAD_BTN_W, DD_PAD_BTN_H,
                      hold_button_event_cb, key_left);
    lv_obj_align(btn, LV_ALIGN_LEFT_MID, 0, 0);

    btn = make_button(pad, ">", DD_PAD_BTN_W, DD_PAD_BTN_H,
                      hold_button_event_cb, key_right);
    lv_obj_align(btn, LV_ALIGN_RIGHT_MID, 0, 0);

    // action keys
    row = make_row(s_panel);
    make_button(row, "FIRE", 52, 32, hold_button_event_cb, key_fire);
    make_button(row, "USE", 52, 32, hold_button_event_cb, key_use);

    row = make_row(s_panel);
    make_modifier_button(row, "RUN", DD_MOD_RUN);
    make_modifier_button(row, "STRAFE", DD_MOD_STRAFE);

    row = make_row(s_panel);
    make_button(row, "MENU", 52, 32, tap_button_event_cb, key_menu_activate);
    make_button(row, "MAP", 52, 32, tap_button_event_cb, key_map_toggle);
    make_button(row, "ENTER", 52, 32, tap_button_event_cb, KEY_ENTER);

    // weapon selection 1..7
    row = make_row(s_panel);
    for (i = 0; i < 7; i++) {
        char text[2];

        text[0] = (char)('1' + i);
        text[1] = '\0';
        make_button(row, text, 34, 30, tap_button_event_cb, (int)(unsigned char)text[0]);
    }
}

//----------------------------------------------------------------------------
// frame pump

static void frame_timer_cb(lv_timer_t *timer)
{
    const void *pixels;
    int w, h, bpp;
    uint32_t now = lv_tick_get();
    char wad[32];

    (void)timer;

    // The IWAD may appear only after boot (SD card mounted late, or
    // inserted later): keep probing until it is there.
    if (!s_game_started) {
        if (now - s_probe_tick < DD_IWAD_PROBE_MS)
            return;

        s_probe_tick = now;

        if (!doom_port_probe_iwad(NULL, 0, wad, sizeof(wad)))
            return;

        doom_demo_start_game(wad);
        return;
    }

    if (doom_port_take_frame(&pixels, &w, &h, &bpp)) {
        blit_frame(pixels, w, h, bpp, s_scale);
        doom_port_frame_done();

#if LVGL_VERSION_MAJOR >= 9
        if (s_draw_buf)
            lv_draw_buf_invalidate_cache(s_draw_buf, 0);
#endif
        lv_obj_invalidate(s_canvas);
        s_frames++;

        if (!s_running_shown) {
            s_running_shown = 1;
            if (s_status_label)
                lv_label_set_text(s_status_label, "Running");
        }
    }

    if (now - s_fps_tick >= 1000) {
        s_fps = s_frames * 1000u / (now - s_fps_tick);
        s_frames = 0;
        s_fps_tick = now;

        if (s_fps_label && s_canvas)
            lv_label_set_text_fmt(s_fps_label, "FPS %u  %dx%d",
                                  (unsigned)s_fps, SCREENWIDTH * s_scale,
                                  SCREENHEIGHT * s_scale);
    }

    if (doom_port_game_stopped() && !s_stopped_shown) {
        const char *error = doom_port_game_error();

        s_stopped_shown = 1;
        if (s_status_label) {
            if (error)
                lv_label_set_text_fmt(s_status_label, "Stopped:\n%s", error);
            else
                lv_label_set_text(s_status_label, "Game session ended");
        }
    }
}

//----------------------------------------------------------------------------
// game thread and start up

static void doom_game_thread(void *arg)
{
    (void)arg;

    D_DoomMain();

    doom_port_exit();
}

static void doom_demo_start_game(const char *wad)
{
    if (s_game_started)
        return;

    s_game_started = 1;

    if (s_status_label)
        lv_label_set_text_fmt(s_status_label, "WAD: %s\nStarting...", wad);

    printf("doom_demo: IWAD %s/%s, starting the game\n",
           doom_port_files_dir(), wad);

    s_fps_tick = lv_tick_get();
    s_frames = 0;

    if (aicos_thread_create("doom", DD_GAME_STACK_SIZE, DD_GAME_PRIO,
                            doom_game_thread, NULL) == NULL) {
        printf("doom_demo: cannot create the game thread\n");
        if (s_status_label)
            lv_label_set_text(s_status_label, "Cannot create the game thread");
    }
}

static int pick_scale(int *canvas_x, int *canvas_y)
{
    int scr_w = (int)DD_HOR_RES();
    int scr_h = (int)DD_VER_RES();
    int avail_w = scr_w - panel_width();
    int scale;

    scale = avail_w / SCREENWIDTH;
    if (scale > scr_h / SCREENHEIGHT)
        scale = scr_h / SCREENHEIGHT;
    if (scale > DD_MAX_SCALE)
        scale = DD_MAX_SCALE;
    if (scale < 1)
        scale = 1;

    *canvas_x = (avail_w - SCREENWIDTH * scale) / 2;
    *canvas_y = (scr_h - SCREENHEIGHT * scale) / 2;

    if (*canvas_x < 0)
        *canvas_x = 0;
    if (*canvas_y < 0)
        *canvas_y = 0;

    return scale;
}

static void ui_layout(void)
{
    lv_obj_t *scr = DD_SCREEN();
    int x, y;
    int scale = pick_scale(&x, &y);

    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    DD_OBJ_REMOVE_FLAG(scr, LV_OBJ_FLAG_SCROLLABLE);

    if (canvas_create(scale) != 0)
        return;

    lv_obj_set_pos(s_canvas, x, y);

    panel_create();

    // the canvas is the background layer: the panel must stay on top
    DD_OBJ_TO_BACKGROUND(s_canvas);
}

void doom_demo_init(void)
{
    rt_thread_delay(2000);  // wait for the SD card to be mounted
    if (s_initialised)
        return;

    doom_port_init();

    ui_layout();

    if (s_status_label)
        lv_label_set_text_fmt(s_status_label, "Looking for IWAD in\n%s",
                              doom_port_files_dir());

    // The frame timer also waits for the IWAD: the SD card may be mounted
    // only after the UI is up (or inserted later), so the game is started
    // as soon as an IWAD shows up.
    s_probe_tick = 0;
    s_timer = lv_timer_create(frame_timer_cb, DD_FRAME_PERIOD_MS, NULL);

    if (s_timer == NULL) {
        printf("doom_demo: cannot create the frame timer\n");
        return;
    }

    s_initialised = 1;
}

void doom_demo_stop(void)
{
    doom_port_request_quit();

    if (s_timer) {
        DD_TIMER_DELETE(s_timer);
        s_timer = NULL;
    }
}

int doom_demo_running(void)
{
    return s_initialised && s_timer != NULL && doom_port_game_running();
}

// the SDK calls ui_init() from aic_ui_init()
void ui_init(void)
{
    doom_demo_init();
}
