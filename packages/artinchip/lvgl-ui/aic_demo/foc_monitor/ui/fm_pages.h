/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Page descriptors.  Every page builds its widgets inside the content
 * container handed to create() and keeps its own static pointers.
 */

#ifndef FM_PAGES_H
#define FM_PAGES_H

#include "lvgl.h"
#include "fm_types.h"
#include "fm_i18n.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *icon;       /* LV_SYMBOL_* */
    fm_str_t    title;
    lv_obj_t *(*create)(lv_obj_t *parent);
    void      (*update)(const fm_state_t *st);
    void      (*enter)(void);
    void      (*leave)(void);
    void      (*destroy)(void);
} fm_page_desc_t;

extern const fm_page_desc_t fm_page_dashboard;
extern const fm_page_desc_t fm_page_params;
extern const fm_page_desc_t fm_page_scope;
extern const fm_page_desc_t fm_page_control;
extern const fm_page_desc_t fm_page_selftest;
extern const fm_page_desc_t fm_page_settings;
extern const fm_page_desc_t fm_page_about;

const fm_page_desc_t *fm_page_get(int index);

#ifdef __cplusplus
}
#endif

#endif /* FM_PAGES_H */
