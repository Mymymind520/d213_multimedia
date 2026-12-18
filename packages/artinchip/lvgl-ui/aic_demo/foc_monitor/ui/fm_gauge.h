/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Circular speed gauge with a smooth needle free arc.
 */

#ifndef FM_GAUGE_H
#define FM_GAUGE_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *fm_gauge_create(lv_obj_t *parent, int size);
void      fm_gauge_set(lv_obj_t *obj, int32_t value, int32_t max, int32_t target,
                       bool reverse);
void      fm_gauge_tick(lv_obj_t *obj);

#ifdef __cplusplus
}
#endif

#endif /* FM_GAUGE_H */
