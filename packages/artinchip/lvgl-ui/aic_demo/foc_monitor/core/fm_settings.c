/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Persistent settings of the FOC monitor.
 *
 * The file is a plain, firmware readable text file so it can also be edited
 * from the serial console during bring-up:
 *
 *   # FOC monitor settings
 *   version=1
 *   lang=1
 *   theme=0
 *   font=1
 *   orient=1
 *   brightness=80
 *   sleep=60
 *   logo=1
 *   last_page=0
 *   baud=4
 *   scope_mode=0
 *   scope_mask=0x0003
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <rtthread.h>

#include "fm_settings.h"
#include "fm_i18n.h"

extern int lv_port_disp_set_rotation(int rotation);

const int fm_baud_table[8] = {
    9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600
};

static fm_settings_t s_set;
static bool s_loaded;
static bool s_dirty;
static uint32_t s_dirty_ms;

static int clamp_int(int v, int lo, int hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static void settings_defaults(void)
{
    memset(&s_set, 0, sizeof(s_set));
    s_set.version     = 1;
    s_set.lang        = FM_LANG_ZH;
    s_set.theme       = 0;
    s_set.font_size   = 1;
    s_set.orient      = 0;      /* 90 degree -> 480x800 portrait */
    s_set.brightness  = 80;
    s_set.sleep_s     = 10;
    s_set.logo        = 1;
    s_set.last_page   = 0;
    s_set.baud_code   = 4;      /* 115200 */
    s_set.scope_mode  = 0;
    s_set.scope_mask  = (1u << 0) | (1u << 2);  /* speed + Iq of motor 1 */
}

static int hex_value(const char *s)
{
    int v = 0;

    if (s == NULL)
        return 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2;
    while (*s) {
        int c = (unsigned char)*s++;
        if (c >= '0' && c <= '9')
            v = v * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f')
            v = v * 16 + (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F')
            v = v * 16 + (c - 'A' + 10);
        else
            break;
    }
    return v;
}

static void parse_line(char *line)
{
    char *eq;
    char *key;
    char *val;
    int v;

    if (line[0] == '#' || line[0] == '\n' || line[0] == '\r' || line[0] == '\0')
        return;

    eq = strchr(line, '=');
    if (eq == NULL)
        return;
    *eq = '\0';
    key = line;
    val = eq + 1;

    while (*val == ' ')
        val++;

    v = atoi(val);

    if (strcmp(key, "lang") == 0)
        s_set.lang = (uint8_t)clamp_int(v, 0, FM_LANG_COUNT - 1);
    else if (strcmp(key, "theme") == 0)
        s_set.theme = (uint8_t)clamp_int(v, 0, 5);
    else if (strcmp(key, "font") == 0)
        s_set.font_size = (uint8_t)clamp_int(v, 0, 2);
    else if (strcmp(key, "orient") == 0 || strcmp(key, "dir") == 0)
        s_set.orient = (uint8_t)clamp_int(v, 0, 3);
    else if (strcmp(key, "brightness") == 0 || strcmp(key, "bri") == 0)
        s_set.brightness = (uint8_t)clamp_int(v, 10, 100);
    else if (strcmp(key, "sleep") == 0 || strcmp(key, "sleep_s") == 0)
        s_set.sleep_s = (uint16_t)clamp_int(v, 0, 3600);
    else if (strcmp(key, "logo") == 0)
        s_set.logo = (uint8_t)clamp_int(v, 0, 1);
    else if (strcmp(key, "last_page") == 0)
        s_set.last_page = (uint8_t)clamp_int(v, 0, 5);
    else if (strcmp(key, "baud") == 0)
        s_set.baud_code = (uint8_t)clamp_int(v, 0, 7);
    else if (strcmp(key, "scope_mode") == 0)
        s_set.scope_mode = (uint8_t)clamp_int(v, 0, 1);
    else if (strcmp(key, "scope_mask") == 0)
        s_set.scope_mask = (uint16_t)(hex_value(val) & 0xFFFFu);
}

static void settings_read(void)
{
    FILE *fp = fopen(FM_SETTINGS_PATH, "r");
    char line[160];

    if (fp == NULL) {
        rt_kprintf("foc_monitor: %s not found, defaults used\n", FM_SETTINGS_PATH);
        return;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
        parse_line(line);
    fclose(fp);
    rt_kprintf("foc_monitor: settings loaded from %s\n", FM_SETTINGS_PATH);
}

static void settings_write(void)
{
    FILE *fp;
    int ret;

    fp = fopen(FM_SETTINGS_TMP_PATH, "w");
    if (fp == NULL)
        fp = fopen(FM_SETTINGS_PATH, "w");
    if (fp == NULL) {
        rt_kprintf("foc_monitor: cannot write %s\n", FM_SETTINGS_PATH);
        return;
    }

    fprintf(fp, "# FOC monitor settings (auto generated)\n");
    fprintf(fp, "version=1\n");
    fprintf(fp, "lang=%u\n", s_set.lang);
    fprintf(fp, "theme=%u\n", s_set.theme);
    fprintf(fp, "font=%u\n", s_set.font_size);
    fprintf(fp, "orient=%u\n", s_set.orient);
    fprintf(fp, "brightness=%u\n", s_set.brightness);
    fprintf(fp, "sleep=%u\n", s_set.sleep_s);
    fprintf(fp, "logo=%u\n", s_set.logo);
    fprintf(fp, "last_page=%u\n", s_set.last_page);
    fprintf(fp, "baud=%u\n", s_set.baud_code);
    fprintf(fp, "scope_mode=%u\n", s_set.scope_mode);
    fprintf(fp, "scope_mask=0x%04X\n", s_set.scope_mask);
    fclose(fp);

    /* replace atomically when the file system supports rename */
    ret = rename(FM_SETTINGS_TMP_PATH, FM_SETTINGS_PATH);
    if (ret != 0) {
        /* fall back: the temporary file has the full content, copy it */
        FILE *src = fopen(FM_SETTINGS_TMP_PATH, "r");
        FILE *dst = fopen(FM_SETTINGS_PATH, "w");
        char buf[128];
        size_t n;

        if (src && dst) {
            while ((n = fread(buf, 1, sizeof(buf), src)) > 0)
                fwrite(buf, 1, n, dst);
        }
        if (src)
            fclose(src);
        if (dst)
            fclose(dst);
    }

    s_dirty = false;
    rt_kprintf("foc_monitor: settings saved\n");
}

void fm_settings_init(void)
{
    settings_defaults();
    s_loaded = false;
    s_dirty = false;
}

void fm_settings_load(void)
{
    settings_defaults();
    settings_read();

    fm_i18n_set_lang((fm_lang_t)s_set.lang);
    s_loaded = true;
    s_dirty = false;

    /* rewrite the file with the canonical format on the next tick */
    fm_settings_mark_dirty();

    rt_kprintf("foc_monitor: lang=%u theme=%u font=%u orient=%u bri=%u sleep=%u\n",
               s_set.lang, s_set.theme, s_set.font_size, s_set.orient,
               s_set.brightness, s_set.sleep_s);
}

fm_settings_t *fm_settings(void)
{
    return &s_set;
}

bool fm_settings_dirty(void)
{
    return s_dirty;
}

void fm_settings_mark_dirty(void)
{
    s_dirty = true;
    s_dirty_ms = rt_tick_get_millisecond();
    if (!s_loaded)
        return;
}

bool fm_settings_flush(uint32_t now_ms)
{
    if (!s_dirty || !s_loaded)
        return false;
    if ((uint32_t)(now_ms - s_dirty_ms) < 700u)
        return false;

    settings_write();
    return true;
}

void fm_settings_save_now(void)
{
    if (!s_loaded)
        return;
    settings_write();
}

int fm_settings_baud(void)
{
    int code = clamp_int(s_set.baud_code, 0, 7);
    return fm_baud_table[code];
}

void fm_settings_set_baud_code(int code)
{
    s_set.baud_code = (uint8_t)clamp_int(code, 0, 7);
    fm_settings_mark_dirty();
}

void fm_settings_apply_display(void)
{
    if (lv_port_disp_set_rotation((int)s_set.orient) != 0)
        rt_kprintf("foc_monitor: set rotation %u failed\n", s_set.orient);
}
