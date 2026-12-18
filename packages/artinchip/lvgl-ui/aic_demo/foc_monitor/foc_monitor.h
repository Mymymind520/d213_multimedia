/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * FOC dual motor monitor - public entry points.
 */

#ifndef FOC_MONITOR_H
#define FOC_MONITOR_H

#ifdef __cplusplus
extern "C" {
#endif

/* Called by aic_ui_init() from the LVGL thread. */
void ui_init(void);

#ifdef __cplusplus
}
#endif

#endif /* FOC_MONITOR_H */
