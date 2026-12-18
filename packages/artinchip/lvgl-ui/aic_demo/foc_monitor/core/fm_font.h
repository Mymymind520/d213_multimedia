/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Runtime FreeType font manager.
 */

#ifndef FM_FONT_H
#define FM_FONT_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FM_FONT_TINY = 0,
    FM_FONT_SMALL,
    FM_FONT_BODY,
    FM_FONT_TITLE,
    FM_FONT_LARGE,
    FM_FONT_HUGE,
    FM_FONT_LOGO,
    FM_FONT_COUNT
} fm_font_id_t;

void             fm_font_init(void);
void             fm_font_deinit(void);
void             fm_font_set_scale(uint8_t font_size_setting);
int              fm_font_px(fm_font_id_t id);
const lv_font_t *fm_font(fm_font_id_t id);
const lv_font_t *fm_icon_font(int px);

#ifdef __cplusplus
}
#endif

#endif /* FM_FONT_H */
