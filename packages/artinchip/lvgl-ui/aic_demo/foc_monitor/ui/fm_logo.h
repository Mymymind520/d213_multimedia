/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Vector drawn product logo (no bitmap assets).
 */

#ifndef FM_LOGO_H
#define FM_LOGO_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *fm_logo_create(lv_obj_t *parent, int size);
void      fm_logo_tick(lv_obj_t *obj);
void      fm_logo_set_progress(lv_obj_t *obj, int percent);

#ifdef __cplusplus
}
#endif

#endif /* FM_LOGO_H */
