/*
 * Copyright (c) 2024, ArtInChip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>

#include "lvgl.h"
#include "nes_ui.h"
#include "nes.h"
#include "SuperMario.h"

#define NES_UI_CONTROLS_HEIGHT  88
#define NES_UI_TIMER_PERIOD     16

typedef enum {
    NES_UI_KEY_UP,
    NES_UI_KEY_DOWN,
    NES_UI_KEY_LEFT,
    NES_UI_KEY_RIGHT,
    NES_UI_KEY_A,
    NES_UI_KEY_B,
    NES_UI_KEY_SELECT,
    NES_UI_KEY_START,
} nes_ui_key_t;

typedef struct {
    nes_ui_key_t key;
    const char *label;
} nes_ui_key_desc_t;

static nes_ui_key_desc_t nes_ui_keys[] = {
    { NES_UI_KEY_UP, "Up" },
    { NES_UI_KEY_DOWN, "Down" },
    { NES_UI_KEY_LEFT, "Left" },
    { NES_UI_KEY_RIGHT, "Right" },
    { NES_UI_KEY_A, "A" },
    { NES_UI_KEY_B, "B" },
    { NES_UI_KEY_SELECT, "Select" },
    { NES_UI_KEY_START, "Start" },
};

static nes_t *nes_instance;
static lv_obj_t *nes_canvas;
static lv_timer_t *nes_timer;

static void nes_ui_set_key(nes_ui_key_t key, uint8_t pressed)
{
    nes_joypad_t *joypad = &nes_instance->nes_cpu.joypad;

    switch (key) {
    case NES_UI_KEY_UP:
        joypad->U1 = pressed;
        break;
    case NES_UI_KEY_DOWN:
        joypad->D1 = pressed;
        break;
    case NES_UI_KEY_LEFT:
        joypad->L1 = pressed;
        break;
    case NES_UI_KEY_RIGHT:
        joypad->R1 = pressed;
        break;
    case NES_UI_KEY_A:
        joypad->A1 = pressed;
        break;
    case NES_UI_KEY_B:
        joypad->B1 = pressed;
        break;
    case NES_UI_KEY_SELECT:
        joypad->SE1 = pressed;
        break;
    case NES_UI_KEY_START:
        joypad->ST1 = pressed;
        break;
    }
}

static void nes_ui_key_event_cb(lv_event_t *event)
{
    nes_ui_key_desc_t *key = lv_event_get_user_data(event);
    lv_event_code_t code = lv_event_get_code(event);

    if (nes_instance == NULL || key == NULL)
        return;

    if (code == LV_EVENT_PRESSED) {
        nes_ui_set_key(key->key, 1);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        nes_ui_set_key(key->key, 0);
    }
}

static lv_obj_t *nes_ui_create_key(lv_obj_t *parent,
                                   nes_ui_key_desc_t *key,
                                   int32_t width, int32_t height)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_set_size(button, width, height);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, key->label);
    lv_obj_center(label);

    lv_obj_add_event_cb(button, nes_ui_key_event_cb, LV_EVENT_PRESSED, key);
    lv_obj_add_event_cb(button, nes_ui_key_event_cb, LV_EVENT_RELEASED, key);
    lv_obj_add_event_cb(button, nes_ui_key_event_cb, LV_EVENT_PRESS_LOST, key);
    return button;
}

static lv_obj_t *nes_ui_create_controls(lv_obj_t *screen, int32_t screen_width,
                                        int32_t screen_height)
{
    int32_t controls_height = screen_height < NES_UI_CONTROLS_HEIGHT ?
                              screen_height : NES_UI_CONTROLS_HEIGHT;
    int32_t button_width = screen_width / 12;
    int32_t button_height = controls_height / 3;
    int32_t section_width = screen_width / 3;
    lv_obj_t *controls = lv_obj_create(screen);

    lv_obj_remove_style_all(controls);
    lv_obj_set_size(controls, screen_width, controls_height);
    lv_obj_align(controls, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(controls, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *directions = lv_obj_create(controls);
    lv_obj_remove_style_all(directions);
    lv_obj_set_size(directions, section_width, controls_height);
    lv_obj_align(directions, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_clear_flag(directions, LV_OBJ_FLAG_SCROLLABLE);

    nes_ui_create_key(directions, &nes_ui_keys[NES_UI_KEY_UP],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(directions, 0), LV_ALIGN_TOP_MID, 0, 0);
    nes_ui_create_key(directions, &nes_ui_keys[NES_UI_KEY_LEFT],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(directions, 1), LV_ALIGN_LEFT_MID, 0, 0);
    nes_ui_create_key(directions, &nes_ui_keys[NES_UI_KEY_DOWN],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(directions, 2), LV_ALIGN_BOTTOM_MID, 0, 0);
    nes_ui_create_key(directions, &nes_ui_keys[NES_UI_KEY_RIGHT],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(directions, 3), LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *system_keys = lv_obj_create(controls);
    lv_obj_remove_style_all(system_keys);
    lv_obj_set_size(system_keys, section_width, controls_height);
    lv_obj_align(system_keys, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(system_keys, LV_OBJ_FLAG_SCROLLABLE);
    nes_ui_create_key(system_keys, &nes_ui_keys[NES_UI_KEY_SELECT],
                      button_width * 2, button_height);
    lv_obj_align(lv_obj_get_child(system_keys, 0), LV_ALIGN_LEFT_MID, 0, 0);
    nes_ui_create_key(system_keys, &nes_ui_keys[NES_UI_KEY_START],
                      button_width * 2, button_height);
    lv_obj_align(lv_obj_get_child(system_keys, 1), LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *action_keys = lv_obj_create(controls);
    lv_obj_remove_style_all(action_keys);
    lv_obj_set_size(action_keys, section_width, controls_height);
    lv_obj_align(action_keys, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_clear_flag(action_keys, LV_OBJ_FLAG_SCROLLABLE);
    nes_ui_create_key(action_keys, &nes_ui_keys[NES_UI_KEY_B],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(action_keys, 0), LV_ALIGN_CENTER, -button_width, 0);
    nes_ui_create_key(action_keys, &nes_ui_keys[NES_UI_KEY_A],
                      button_width, button_height);
    lv_obj_align(lv_obj_get_child(action_keys, 1), LV_ALIGN_CENTER, button_width, 0);
    return controls;
}

static void nes_ui_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    if (nes_instance == NULL)
        return;

    nes_run_frame(nes_instance);
}

static void nes_ui_screen_delete_cb(lv_event_t *event)
{
    (void)event;
    if (nes_timer != NULL) {
        lv_timer_delete(nes_timer);
        nes_timer = NULL;
    }
    if (nes_instance != NULL) {
        nes_instance->nes_quit = 1;
        nes_unload_rom(nes_instance);
        nes_deinit(nes_instance);
        nes_instance = NULL;
    }
    nes_canvas = NULL;
}

void nes_ui_present_frame(void)
{
    if (nes_canvas != NULL)
        lv_obj_invalidate(nes_canvas);
}

void nes_ui_init(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_display_t *display = lv_display_get_default();
    int32_t screen_width;
    int32_t screen_height;
    int32_t game_height;
    int32_t scale_x;
    int32_t scale_y;
    int32_t scale;
    lv_obj_t *controls;
    lv_timer_t *timer;

    if (screen == NULL || display == NULL) {
        LV_LOG_ERROR("NES UI requires an active LVGL display");
        return;
    }
    if (nes_instance != NULL)
        return;

    screen_width = lv_display_get_horizontal_resolution(display);
    screen_height = lv_display_get_vertical_resolution(display);
    if (screen_width <= 0 || screen_height <= 0) {
        LV_LOG_ERROR("NES UI received an invalid display resolution");
        return;
    }

    nes_instance = nes_init();
    if (nes_instance == NULL) {
        LV_LOG_ERROR("Failed to allocate NES instance");
        return;
    }
    if (nes_load_rom(nes_instance, acSuperMario) != NES_OK) {
        LV_LOG_ERROR("Failed to load embedded NES ROM");
        nes_unload_rom(nes_instance);
        nes_deinit(nes_instance);
        nes_instance = NULL;
        return;
    }

    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    nes_canvas = lv_canvas_create(screen);
    if (nes_canvas == NULL) {
        LV_LOG_ERROR("Failed to create NES canvas");
        nes_unload_rom(nes_instance);
        nes_deinit(nes_instance);
        nes_instance = NULL;
        return;
    }
    lv_canvas_set_buffer(nes_canvas, nes_instance->nes_draw_data, NES_WIDTH,
                         NES_HEIGHT, LV_COLOR_FORMAT_RGB565);
    lv_canvas_fill_bg(nes_canvas, lv_color_black(), LV_OPA_COVER);

    game_height = screen_height - (screen_height < NES_UI_CONTROLS_HEIGHT ?
                                   screen_height : NES_UI_CONTROLS_HEIGHT);
    scale_x = screen_width * LV_SCALE_NONE / NES_WIDTH;
    scale_y = game_height * LV_SCALE_NONE / NES_HEIGHT;
    scale = scale_x < scale_y ? scale_x : scale_y;
    if (scale <= 0)
        scale = 1;
    lv_image_set_scale(nes_canvas, (uint16_t)scale);
    lv_obj_align(nes_canvas, LV_ALIGN_TOP_MID, 0, (game_height - NES_HEIGHT) / 2);
    controls = nes_ui_create_controls(screen, screen_width, screen_height);

    nes_cpu_reset(nes_instance);
    timer = lv_timer_create(nes_ui_timer_cb, NES_UI_TIMER_PERIOD, NULL);
    if (timer == NULL) {
        LV_LOG_ERROR("Failed to create NES frame timer");
        lv_obj_delete(controls);
        lv_obj_delete(nes_canvas);
        nes_unload_rom(nes_instance);
        nes_deinit(nes_instance);
        nes_instance = NULL;
        nes_canvas = NULL;
        return;
    }
    nes_timer = timer;
    lv_obj_add_event_cb(screen, nes_ui_screen_delete_cb, LV_EVENT_DELETE, NULL);
}

void ui_init(void)
{
    nes_ui_init();
}
