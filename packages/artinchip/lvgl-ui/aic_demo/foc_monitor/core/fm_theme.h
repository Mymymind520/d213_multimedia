/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Colour palettes and common visual styles.
 */

#ifndef FM_THEME_H
#define FM_THEME_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool       dark;
    lv_color_t bg;
    lv_color_t bg2;
    lv_color_t surface;
    lv_color_t surface2;
    lv_color_t text;
    lv_color_t text_dim;
    lv_color_t border;
    lv_color_t accent;
    lv_color_t accent2;
    lv_color_t success;
    lv_color_t warn;
    lv_color_t danger;
    lv_color_t grid;
} fm_palette_t;

#define FM_THEME_COUNT 6

void                    fm_theme_init(void);
void                    fm_theme_set(int index);
int                     fm_theme_index(void);
const fm_palette_t     *fm_theme(void);

void fm_style_screen(lv_obj_t *obj);
void fm_style_card(lv_obj_t *obj);
void fm_style_card_alt(lv_obj_t *obj);
void fm_style_chip(lv_obj_t *obj, lv_color_t color);
void fm_style_button(lv_obj_t *obj, bool primary);
void fm_style_icon_button(lv_obj_t *obj);
void fm_style_title(lv_obj_t *obj);
void fm_style_dim(lv_obj_t *obj);
void fm_style_accent(lv_obj_t *obj);

#ifdef __cplusplus
}
#endif

#endif /* FM_THEME_H */
