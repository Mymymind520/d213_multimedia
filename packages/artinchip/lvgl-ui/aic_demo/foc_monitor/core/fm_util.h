/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Small helpers shared by all pages.
 */

#ifndef FM_UTIL_H
#define FM_UTIL_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void     fm_backlight_set(int percent);
int      fm_backlight_get(void);

void     fm_fmt_int(char *buf, size_t len, int32_t raw, int decimals);
void     fm_fmt_signed(char *buf, size_t len, int32_t value, const char *unit);
void     fm_fmt_milli(char *buf, size_t len, int32_t milli, int decimals);

int32_t  fm_clamp(int32_t v, int32_t lo, int32_t hi);
int32_t  fm_lerp(int32_t from, int32_t to, int32_t num, int32_t den);
uint32_t fm_now_ms(void);
uint32_t fm_uptime_s(void);

const char *fm_fault_short(int bits, char *buf, size_t len);
const char *fm_dir_text(int dir);

#ifdef __cplusplus
}
#endif

#endif /* FM_UTIL_H */
