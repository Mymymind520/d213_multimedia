/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Persistent display/user settings stored in /data/user_settings.txt.
 */

#ifndef FM_SETTINGS_H
#define FM_SETTINGS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FM_SETTINGS_PATH       "/data/user_settings.txt"
#define FM_SETTINGS_TMP_PATH   "/data/user_settings.tmp"

#define FM_SCOPE_CH_MAX        16

typedef struct {
    uint8_t  version;
    uint8_t  lang;          /* fm_lang_t */
    uint8_t  theme;         /* 0..5 */
    uint8_t  font_size;     /* 0 small, 1 normal, 2 large */
    uint8_t  orient;        /* 0..3 -> 0/90/180/270 */
    uint8_t  brightness;    /* 10..100 */
    uint16_t sleep_s;       /* 0 = never */
    uint8_t  logo;          /* boot logo on/off */
    uint8_t  last_page;
    uint8_t  baud_code;     /* 0..7 -> 9600..921600 */
    uint8_t  scope_mode;    /* 0 live, 1 capture */
    uint16_t scope_mask;    /* selected channels */
} fm_settings_t;

extern const int fm_baud_table[8];

void        fm_settings_init(void);
void        fm_settings_load(void);
void        fm_settings_save_now(void);
void        fm_settings_mark_dirty(void);
bool        fm_settings_flush(uint32_t now_ms);
bool        fm_settings_dirty(void);
fm_settings_t *fm_settings(void);
int         fm_settings_baud(void);
void        fm_settings_set_baud_code(int code);
void        fm_settings_apply_display(void);

/* Backlight, percent 0..100. */
void        fm_backlight_set(int percent);
int         fm_backlight_get(void);

#ifdef __cplusplus
}
#endif

#endif /* FM_SETTINGS_H */
