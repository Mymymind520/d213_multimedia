/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Reusable widgets of the FOC monitor.
 */

#ifndef FM_WIDGETS_H
#define FM_WIDGETS_H

#include "lvgl.h"
#include "fm_types.h"
#include "fm_i18n.h"
#include "fm_font.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*fm_action_cb_t)(void *user);
typedef void (*fm_seg_cb_t)(int index, void *user);

lv_obj_t *fm_card_create(lv_obj_t *parent);
lv_obj_t *fm_label_create(lv_obj_t *parent, const char *text,
                          fm_font_id_t font, lv_color_t color);
lv_obj_t *fm_button_create(lv_obj_t *parent, const char *icon, const char *text,
                           bool primary, fm_action_cb_t cb, void *user);
lv_obj_t *fm_icon_button_create(lv_obj_t *parent, const char *icon, int size,
                                fm_action_cb_t cb, void *user);
lv_obj_t *fm_chip_create(lv_obj_t *parent, const char *text, lv_color_t color);

lv_obj_t *fm_seg_create(lv_obj_t *parent, const char *const *labels, int count,
                        int active, fm_seg_cb_t cb, void *user);
void      fm_seg_set_active(lv_obj_t *seg, int index);
int       fm_seg_get_active(lv_obj_t *seg);

void      fm_set_text(lv_obj_t *label, const char *text);
void      fm_set_text_fmt(lv_obj_t *label, const char *fmt, ...);
void      fm_press_anim(lv_obj_t *obj);

void      fm_dialog_confirm(fm_str_t title, fm_str_t msg,
                            fm_action_cb_t ok_cb, void *user);
void      fm_dialog_close(void);
bool      fm_dialog_is_open(void);

void      fm_param_editor_open(int index);
void      fm_param_editor_close(void);

bool      fm_param_is_enum(uint16_t id);
int       fm_param_enum_build(uint16_t id, char *options, size_t optlen,
                              int32_t *values, int max_values, int *current);
void      fm_param_title(const fm_param_t *p, char *buf, size_t len);
int       fm_param_index_of_id(uint16_t id);
int32_t   fm_param_value(uint16_t id, int32_t fallback);
int32_t   fm_param_value_index(int index, int32_t fallback);
void      fm_param_apply(int index, uint16_t id, int32_t raw);

const lv_color_t *fm_chart_colors(void);

#ifdef __cplusplus
}
#endif

#endif /* FM_WIDGETS_H */
