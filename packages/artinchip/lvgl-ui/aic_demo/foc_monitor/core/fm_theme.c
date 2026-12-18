/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "fm_theme.h"

static fm_palette_t s_pal[FM_THEME_COUNT];
static bool s_inited;
static int s_index;

static void set_palette(int i, bool dark,
                        uint32_t bg, uint32_t bg2, uint32_t surface, uint32_t surface2,
                        uint32_t text, uint32_t dim, uint32_t border,
                        uint32_t accent, uint32_t accent2, uint32_t success,
                        uint32_t warn, uint32_t danger, uint32_t grid)
{
    fm_palette_t *p = &s_pal[i];

    p->dark      = dark;
    p->bg        = lv_color_hex(bg);
    p->bg2       = lv_color_hex(bg2);
    p->surface   = lv_color_hex(surface);
    p->surface2  = lv_color_hex(surface2);
    p->text      = lv_color_hex(text);
    p->text_dim  = lv_color_hex(dim);
    p->border    = lv_color_hex(border);
    p->accent    = lv_color_hex(accent);
    p->accent2   = lv_color_hex(accent2);
    p->success   = lv_color_hex(success);
    p->warn      = lv_color_hex(warn);
    p->danger    = lv_color_hex(danger);
    p->grid      = lv_color_hex(grid);
}

void fm_theme_init(void)
{
    if (s_inited)
        return;

    set_palette(0, true,
                0x0A0F1E, 0x0F172E, 0x151D33, 0x1D2947,
                0xEAF1FF, 0x8FA3C8, 0x263352,
                0x38BDF8, 0x22D3EE, 0x34D399, 0xFBBF24, 0xF87171, 0x223052);

    set_palette(1, false,
                0xF2F5FB, 0xFFFFFF, 0xFFFFFF, 0xE8EEF8,
                0x16213A, 0x5C6B85, 0xD5DEEC,
                0x2563EB, 0x0EA5E9, 0x10B981, 0xD97706, 0xDC2626, 0xDCE5F2);

    set_palette(2, true,
                0x04121F, 0x061B2C, 0x0A2233, 0x0F2E44,
                0xE6FBFF, 0x86B7C9, 0x16405A,
                0x22D3EE, 0x34D399, 0x2DD4BF, 0xFBBF24, 0xFB7185, 0x12384E);

    set_palette(3, true,
                0x081711, 0x0A1F16, 0x0F2419, 0x163322,
                0xE9FFF3, 0x8BBFA5, 0x1E4A33,
                0x4ADE80, 0xA3E635, 0x34D399, 0xFACC15, 0xF87171, 0x1A3F2C);

    set_palette(4, true,
                0x1B0D09, 0x24120C, 0x2A1510, 0x3A1D14,
                0xFFF1E8, 0xC99A88, 0x4B2A1E,
                0xFB923C, 0xF43F5E, 0x34D399, 0xFDE047, 0xFB7185, 0x3F2418);

    set_palette(5, true,
                0x120B22, 0x180F2D, 0x1D1333, 0x2A1C47,
                0xF3EDFF, 0xAFA0CF, 0x37265A,
                0xA78BFA, 0xE879F9, 0x34D399, 0xFBBF24, 0xFB7185, 0x332456);

    s_inited = true;
}

void fm_theme_set(int index)
{
    if (index < 0 || index >= FM_THEME_COUNT)
        index = 0;
    s_index = index;
}

int fm_theme_index(void)
{
    return s_index;
}

const fm_palette_t *fm_theme(void)
{
    if (!s_inited)
        fm_theme_init();
    return &s_pal[s_index];
}

void fm_style_screen(lv_obj_t *obj)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_bg_color(obj, p->bg, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_text_color(obj, p->text, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
}

void fm_style_card(lv_obj_t *obj)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_bg_color(obj, p->surface, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 16, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, p->border, 0);
    lv_obj_set_style_shadow_width(obj, 18, 0);
    lv_obj_set_style_shadow_color(obj, lv_color_hex(0x000000), 0);
    lv_obj_set_style_shadow_opa(obj, p->dark ? LV_OPA_30 : LV_OPA_10, 0);
    lv_obj_set_style_shadow_offset_y(obj, 4, 0);
    lv_obj_set_style_pad_all(obj, 12, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void fm_style_card_alt(lv_obj_t *obj)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_bg_color(obj, p->surface2, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, 12, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 8, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void fm_style_chip(lv_obj_t *obj, lv_color_t color)
{
    lv_obj_set_style_bg_color(obj, color, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_20, 0);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, color, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_40, 0);
    lv_obj_set_style_pad_hor(obj, 8, 0);
    lv_obj_set_style_pad_ver(obj, 2, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void fm_style_button(lv_obj_t *obj, bool primary)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_radius(obj, 12, 0);
    lv_obj_set_style_bg_color(obj, primary ? p->accent : p->surface2, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(obj, primary ? (p->dark ? lv_color_hex(0x06121F) : lv_color_white())
                                            : p->text, 0);
    lv_obj_set_style_border_width(obj, primary ? 0 : 1, 0);
    lv_obj_set_style_border_color(obj, p->border, 0);
    lv_obj_set_style_shadow_width(obj, primary ? 12 : 0, 0);
    lv_obj_set_style_shadow_color(obj, p->accent, 0);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_20, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void fm_style_icon_button(lv_obj_t *obj)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(obj, p->surface2, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

void fm_style_title(lv_obj_t *obj)
{
    lv_obj_set_style_text_color(obj, fm_theme()->text, 0);
}

void fm_style_dim(lv_obj_t *obj)
{
    lv_obj_set_style_text_color(obj, fm_theme()->text_dim, 0);
}

void fm_style_accent(lv_obj_t *obj)
{
    lv_obj_set_style_text_color(obj, fm_theme()->accent, 0);
}
