/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Animated motor cross section: stator phases, rotating field and rotor.
 */

#ifndef FM_MOTOR_VIEW_H
#define FM_MOTOR_VIEW_H

#include "lvgl.h"
#include "fm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *fm_motor_view_create(lv_obj_t *parent, int size);
void      fm_motor_view_set(lv_obj_t *obj, const fm_motor_tele_t *tele,
                            const fm_feedback_t *fb);
void      fm_motor_view_set_angle(lv_obj_t *obj, float degrees);
void      fm_motor_view_set_forced(lv_obj_t *obj, bool forced);
void      fm_motor_view_tick(lv_obj_t *obj);

#ifdef __cplusplus
}
#endif

#endif /* FM_MOTOR_VIEW_H */
