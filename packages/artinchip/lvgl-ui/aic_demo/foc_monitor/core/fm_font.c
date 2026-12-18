/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * The UI text is rendered with FreeType from a single font that covers
 * Latin, Cyrillic, Greek, CJK ideographs, kana and Hangul, so all supported
 * languages and all font sizes share one asset.
 */

#include <rtthread.h>

#include "fm_font.h"
#include "fm_util.h"

#ifndef FM_FONT_PATH
#define FM_FONT_PATH "/rodata/font/Droid.ttf"
#endif

#ifndef FM_FONT_LATIN_PATH
#define FM_FONT_LATIN_PATH "/rodata/font/Lato.ttf"
#endif

#define FM_PX_MIN 9
#define FM_PX_MAX 96

static const int s_base_px[FM_FONT_COUNT] = {
    11, 13, 15, 19, 26, 38, 0
};

static lv_font_t *s_font[FM_FONT_COUNT];
static lv_font_t *s_latin[FM_FONT_COUNT];
static int        s_px[FM_FONT_COUNT];
static int        s_scale = 100;
static bool       s_inited;

static int display_short_side(void)
{
    int32_t w = lv_display_get_horizontal_resolution(NULL);
    int32_t h = lv_display_get_vertical_resolution(NULL);

    if (w <= 0 || h <= 0)
        return 480;
    return (w < h) ? w : h;
}

static int scaled_px(int base)
{
    int short_side = display_short_side();
    int v = (base * short_side * s_scale) / (480 * 100);

    if (v < FM_PX_MIN)
        v = FM_PX_MIN;
    if (v > FM_PX_MAX)
        v = FM_PX_MAX;
    return v;
}

static void destroy_fonts(void)
{
    int i;

#if LV_USE_FREETYPE
    for (i = 0; i < FM_FONT_COUNT; i++) {
        if (s_font[i] != NULL) {
            lv_freetype_font_delete(s_font[i]);
            s_font[i] = NULL;
        }
        if (s_latin[i] != NULL) {
            lv_freetype_font_delete(s_latin[i]);
            s_latin[i] = NULL;
        }
    }
#else
    for (i = 0; i < FM_FONT_COUNT; i++) {
        s_font[i] = NULL;
        s_latin[i] = NULL;
    }
#endif
}

static lv_font_t *create_font(const char *path, int px)
{
#if LV_USE_FREETYPE
    lv_font_t *font = lv_freetype_font_create(path,
                                              LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
                                              (uint32_t)px,
                                              LV_FREETYPE_FONT_STYLE_NORMAL);
    if (font == NULL) {
        rt_kprintf("foc_monitor: freetype %d px from %s failed\n", px, path);
        return NULL;
    }

    /* Compact line box: CJK glyphs are full height, the default metrics of
     * the fallback font leave too much leading for a dense dashboard. */
    font->line_height = (int32_t)((px * 135 + 50) / 100);
    font->base_line = font->line_height - (int32_t)((px * 96 + 50) / 100);
    return font;
#else
    (void)path;
    (void)px;
    return NULL;
#endif
}

void fm_font_set_scale(uint8_t font_size_setting)
{
    int i;

    switch (font_size_setting) {
    case 0:  s_scale = 88;  break;
    case 2:  s_scale = 116; break;
    default: s_scale = 100; break;
    }

    destroy_fonts();
    for (i = 0; i < FM_FONT_COUNT; i++) {
        if (s_base_px[i] == 0) {
            s_px[i] = 0;
            s_font[i] = NULL;
            s_latin[i] = NULL;
            continue;
        }
        s_px[i] = scaled_px(s_base_px[i]);
        s_font[i] = create_font(FM_FONT_PATH, s_px[i]);
        if (s_font[i] == NULL) {
            /* Do not retry every size: a missing /rodata font must not
             * keep the LVGL thread busy or block the first paint. */
            rt_kprintf("foc_monitor: freetype unavailable, use builtin font\n");
            destroy_fonts();
            return;
        }
        /* Latin-1 accents that the CJK fallback does not carry */
        s_latin[i] = create_font(FM_FONT_LATIN_PATH, s_px[i]);
        if (s_latin[i] != NULL)
            s_font[i]->fallback = s_latin[i];
    }
    rt_kprintf("foc_monitor: fonts ready, %d..%d px\n", s_px[0], s_px[FM_FONT_HUGE]);
}

void fm_font_init(void)
{
    if (s_inited)
        return;
    s_inited = true;
    s_scale = 100;
    /* ui_init() calls fm_font_set_scale() with the saved size right after
     * this. Do not create the faces here: destroying and recreating the
     * same FreeType faces twice can leave stale glyph caches. */
}

void fm_font_deinit(void)
{
    destroy_fonts();
    s_inited = false;
}

int fm_font_px(fm_font_id_t id)
{
    if ((int)id < 0 || (int)id >= FM_FONT_COUNT)
        id = FM_FONT_BODY;
    return s_px[id];
}

const lv_font_t *fm_font(fm_font_id_t id)
{
    if ((int)id < 0 || (int)id >= FM_FONT_COUNT)
        id = FM_FONT_BODY;
    if (s_font[id] != NULL)
        return s_font[id];
    return &lv_font_montserrat_16;
}

const lv_font_t *fm_icon_font(int px)
{
    if (px >= 22)
        return &lv_font_montserrat_24;
    if (px >= 18)
        return &lv_font_montserrat_20;
    if (px >= 15)
        return &lv_font_montserrat_16;
    return &lv_font_montserrat_12;
}




