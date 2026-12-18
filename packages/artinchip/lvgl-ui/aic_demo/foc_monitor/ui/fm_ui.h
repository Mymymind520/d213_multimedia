/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * UI shell services shared by the pages.
 */

#ifndef FM_UI_H
#define FM_UI_H

#include "lvgl.h"
#include "fm_types.h"
#include "fm_i18n.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FM_PAGE_DASHBOARD = 0,
    FM_PAGE_PARAMS,
    FM_PAGE_SCOPE,
    FM_PAGE_CONTROL,
    FM_PAGE_SELFTEST,
    FM_PAGE_SETTINGS,
    FM_PAGE_ABOUT,
    FM_PAGE_COUNT
};

void      fm_ui_go_page(int page);
int       fm_ui_page_index(void);

void      fm_ui_schedule_rebuild(void);
void      fm_ui_rebuild_now(void);

lv_obj_t *fm_ui_content(void);
int       fm_ui_width(void);
int       fm_ui_height(void);
int       fm_ui_is_portrait(void);
int       fm_ui_nav_width(void);

void      fm_ui_toast(const char *text, lv_color_t color);
void      fm_ui_toast_str(fm_str_t id);

/* Apply a settings change that requires a full UI rebuild (theme/language/
 * font size/orientation).  The rebuild itself is deferred. */
void      fm_ui_apply_visual_change(void);

#ifdef __cplusplus
}
#endif

#endif /* FM_UI_H */
