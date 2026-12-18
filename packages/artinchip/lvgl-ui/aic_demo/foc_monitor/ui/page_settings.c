/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Display, language, theme and device settings.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_font.h"
#include "fm_settings.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_param_ids.h"
#include "fm_util.h"

static lv_obj_t *s_root;
static lv_obj_t *s_bri_label;
static lv_obj_t *s_sleep_dd;
static lv_obj_t *s_lang_dd;
static lv_obj_t *s_baud_dd;
static lv_obj_t *s_theme_row;
static lv_obj_t *s_proto_val;
static lv_obj_t *s_count_val;
static lv_obj_t *s_flash_val;
static lv_obj_t *s_fw_val;
static lv_obj_t *s_ver_label;

static void style_dropdown(lv_obj_t *dd)
{
    const fm_palette_t *p = fm_theme();

    lv_obj_set_style_bg_color(dd, p->surface2, 0);
    lv_obj_set_style_text_color(dd, p->text, 0);
    lv_obj_set_style_text_font(dd, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_style_border_color(dd, p->border, 0);
    lv_obj_set_style_border_width(dd, 1, 0);
    lv_obj_set_style_radius(dd, 9, 0);
    lv_obj_set_height(dd, 36);
}

static lv_obj_t *section_create(lv_obj_t *parent, const char *title)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_t *label;

    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    fm_style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 10, 0);
    lv_obj_set_style_pad_row(card, 8, 0);

    label = fm_label_create(card, title, FM_FONT_SMALL, p->accent);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    return card;
}

static lv_obj_t *row_create(lv_obj_t *parent, const char *title)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_t *label;

    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    label = fm_label_create(row, title, FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    return row;
}

static void bri_changed(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int v = lv_slider_get_value(slider);
    char buf[16];

    fm_settings()->brightness = (uint8_t)v;
    fm_backlight_set(v);
    fm_settings_mark_dirty();
    snprintf(buf, sizeof(buf), "%d %%", v);
    fm_set_text(s_bri_label, buf);
}

static void sleep_changed(lv_event_t *e)
{
    static const int values[6] = { 0, 15, 30, 60, 120, 300 };
    uint32_t sel = lv_dropdown_get_selected(lv_event_get_target(e));

    if (sel < 6) {
        fm_settings()->sleep_s = (uint16_t)values[sel];
        fm_settings_mark_dirty();
    }
}

static void lang_changed(lv_event_t *e)
{
    uint32_t sel = lv_dropdown_get_selected(lv_event_get_target(e));

    if (sel < FM_LANG_COUNT) {
        fm_settings()->lang = (uint8_t)sel;
        fm_i18n_set_lang((fm_lang_t)sel);
        fm_settings_mark_dirty();
        fm_ui_apply_visual_change();
    }
}

static void baud_changed(lv_event_t *e)
{
    uint32_t sel = lv_dropdown_get_selected(lv_event_get_target(e));

    if (sel < 8) {
        fm_settings_set_baud_code((int)sel);
        fm_link_set_baud(fm_settings_baud());
    }
}

static void orient_changed(int index, void *user)
{
    (void)user;
    fm_settings()->orient = (uint8_t)index;
    fm_settings_apply_display();
    fm_settings_mark_dirty();
    fm_ui_schedule_rebuild();
}

static void font_changed(int index, void *user)
{
    (void)user;
    fm_settings()->font_size = (uint8_t)index;
    fm_settings_mark_dirty();
    fm_ui_apply_visual_change();
}

static void theme_changed(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));

    fm_settings()->theme = (uint8_t)idx;
    fm_theme_set(idx);
    fm_settings_mark_dirty();
    fm_ui_apply_visual_change();
}

static void save_now_cb(void *user)
{
    (void)user;
    fm_client_save();
}

static void reload_now_cb(void *user)
{
    (void)user;
    fm_client_reload();
}

static void defaults_now_cb(void *user)
{
    (void)user;
    fm_client_defaults();
}

static void reset_now_cb(void *user)
{
    (void)user;
    fm_client_reset_device();
}

static void save_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_WRITE_FLASH, FM_S_CONFIRM_WRITE, save_now_cb, NULL);
}

static void reload_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_RELOAD_FLASH, FM_S_CONFIRM_RELOAD, reload_now_cb, NULL);
}

static void defaults_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_FACTORY_DEFAULT, FM_S_CONFIRM_DEFAULTS, defaults_now_cb, NULL);
}

static void reset_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_RESET_DEVICE, FM_S_CONFIRM_RESET, reset_now_cb, NULL);
}

static void about_clicked(void *user)
{
    (void)user;
    fm_ui_go_page(FM_PAGE_ABOUT);
}

static void build_theme_swatches(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    int i;

    s_theme_row = lv_obj_create(parent);
    lv_obj_set_width(s_theme_row, LV_PCT(100));
    lv_obj_set_height(s_theme_row, 46);
    lv_obj_set_style_bg_opa(s_theme_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_theme_row, 0, 0);
    lv_obj_set_style_pad_all(s_theme_row, 0, 0);
    lv_obj_set_flex_flow(s_theme_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_theme_row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(s_theme_row, LV_OBJ_FLAG_SCROLLABLE);

    for (i = 0; i < FM_THEME_COUNT; i++) {
        lv_obj_t *sw = lv_button_create(s_theme_row);
        lv_obj_t *inner;
        lv_color_t accent;

        switch (i) {
        case 0: accent = lv_color_hex(0x38BDF8); break;
        case 1: accent = lv_color_hex(0x2563EB); break;
        case 2: accent = lv_color_hex(0x22D3EE); break;
        case 3: accent = lv_color_hex(0x4ADE80); break;
        case 4: accent = lv_color_hex(0xFB923C); break;
        default: accent = lv_color_hex(0xA78BFA); break;
        }

        lv_obj_set_size(sw, 40, 40);
        lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(sw, accent, 0);
        lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(sw, (i == fm_theme_index()) ? 3 : 0, 0);
        lv_obj_set_style_border_color(sw, p->text, 0);
        lv_obj_set_style_shadow_width(sw, 0, 0);
        lv_obj_set_style_pad_all(sw, 0, 0);
        lv_obj_remove_flag(sw, LV_OBJ_FLAG_SCROLLABLE);

        inner = lv_obj_create(sw);
        lv_obj_set_size(inner, 14, 14);
        lv_obj_set_style_bg_color(inner, lv_color_hex(i == 1 ? 0xFFFFFF : 0x0A0F1E), 0);
        lv_obj_set_style_bg_opa(inner, LV_OPA_40, 0);
        lv_obj_set_style_radius(inner, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(inner, 0, 0);
        lv_obj_center(inner);

        lv_obj_set_user_data(sw, (void *)(intptr_t)i);
        lv_obj_add_event_cb(sw, theme_changed, LV_EVENT_CLICKED, NULL);
        fm_press_anim(sw);
    }
}

static lv_obj_t *info_row(lv_obj_t *parent, const char *title, lv_obj_t **value)
{
    lv_obj_t *row = row_create(parent, title);
    const fm_palette_t *p = fm_theme();
    lv_obj_t *v = fm_label_create(row, "--", FM_FONT_SMALL, p->text_dim);

    lv_obj_set_style_text_font(v, fm_font(FM_FONT_SMALL), 0);
    *value = v;
    return row;
}

static lv_obj_t *settings_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    fm_settings_t *set = fm_settings();
    lv_obj_t *section;
    lv_obj_t *row;
    lv_obj_t *label;
    char options[256];
    int i;
    int pos;

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 8, 0);
    lv_obj_set_scroll_dir(s_root, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_root, LV_SCROLLBAR_MODE_AUTO);

    /* Display */
    section = section_create(s_root, fm_tr(FM_S_DISPLAY));

    row = row_create(section, fm_tr(FM_S_BRIGHTNESS));
    s_bri_label = fm_label_create(row, "80 %", FM_FONT_SMALL, p->accent);
    lv_obj_set_style_text_font(s_bri_label, fm_font(FM_FONT_SMALL), 0);

    {
        lv_obj_t *slider = lv_slider_create(section);
        lv_obj_set_width(slider, LV_PCT(100));
        lv_obj_set_height(slider, 8);
        lv_slider_set_range(slider, 10, 100);
        lv_slider_set_value(slider, set->brightness, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(slider, p->surface2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(slider, p->accent, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(slider, p->accent, LV_PART_KNOB);
        lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
        lv_obj_add_event_cb(slider, bri_changed, LV_EVENT_VALUE_CHANGED, NULL);
    }

    row = row_create(section, fm_tr(FM_S_SLEEP_TIME));
    s_sleep_dd = lv_dropdown_create(row);
    lv_dropdown_set_options(s_sleep_dd,
                            "Off\n15 s\n30 s\n1 min\n2 min\n5 min");
    {
        static const int values[6] = { 0, 15, 30, 60, 120, 300 };
        int sel = 0;
        for (i = 0; i < 6; i++)
            if (values[i] == set->sleep_s)
                sel = i;
        lv_dropdown_set_selected(s_sleep_dd, (uint32_t)sel);
    }
    lv_obj_set_width(s_sleep_dd, 150);
    style_dropdown(s_sleep_dd);
    lv_obj_add_event_cb(s_sleep_dd, sleep_changed, LV_EVENT_VALUE_CHANGED, NULL);

    row = row_create(section, fm_tr(FM_S_ORIENTATION));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    {
        static const char *orients[4] = { "0\xC2\xB0", "90\xC2\xB0", "180\xC2\xB0", "270\xC2\xB0" };
        lv_obj_t *seg;

        row = lv_obj_create(section);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 38);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        seg = fm_seg_create(row, orients, 4, set->orient, orient_changed, NULL);
        lv_obj_set_size(seg, LV_PCT(100), 38);
    }

    row = row_create(section, fm_tr(FM_S_FONT_SIZE));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    {
        static const char *fonts[3];
        lv_obj_t *seg;

        fonts[0] = fm_tr(FM_S_FONT_SMALL);
        fonts[1] = fm_tr(FM_S_FONT_NORMAL);
        fonts[2] = fm_tr(FM_S_FONT_LARGE);
        row = lv_obj_create(section);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 38);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        seg = fm_seg_create(row, fonts, 3, set->font_size, font_changed, NULL);
        lv_obj_set_size(seg, LV_PCT(100), 38);
    }

    label = fm_label_create(section, fm_tr(FM_S_THEME), FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    {
        static const fm_str_t theme_ids[6] = {
            FM_S_THEME_DARK, FM_S_THEME_LIGHT, FM_S_THEME_OCEAN,
            FM_S_THEME_FOREST, FM_S_THEME_SUNSET, FM_S_THEME_VIOLET
        };
        lv_obj_t *tname = fm_label_create(section, fm_tr(theme_ids[fm_theme_index()]),
                                          FM_FONT_TINY, p->text_dim);
        lv_obj_set_style_text_font(tname, fm_font(FM_FONT_TINY), 0);
    }
    build_theme_swatches(section);

    /* Language */
    section = section_create(s_root, fm_tr(FM_S_LANGUAGE));
    row = row_create(section, fm_tr(FM_S_LANGUAGE));
    s_lang_dd = lv_dropdown_create(row);
    options[0] = '\0';
    pos = 0;
    for (i = 0; i < FM_LANG_COUNT; i++) {
        int n = snprintf(&options[pos], sizeof(options) - pos, "%s%s",
                         i ? "\n" : "", fm_lang_name((fm_lang_t)i));
        if (n < 0)
            break;
        pos += n;
        if (pos >= (int)sizeof(options))
            break;
    }
    lv_dropdown_set_options(s_lang_dd, options);
    lv_dropdown_set_selected(s_lang_dd, set->lang);
    lv_obj_set_width(s_lang_dd, 180);
    style_dropdown(s_lang_dd);
    lv_obj_add_event_cb(s_lang_dd, lang_changed, LV_EVENT_VALUE_CHANGED, NULL);

    /* Device */
    section = section_create(s_root, fm_tr(FM_S_DEVICE));

    row = row_create(section, fm_tr(FM_S_BAUD_RATE));
    s_baud_dd = lv_dropdown_create(row);
    lv_dropdown_set_options(s_baud_dd,
                            "9600\n19200\n38400\n57600\n115200\n230400\n460800\n921600");
    lv_dropdown_set_selected(s_baud_dd, set->baud_code);
    lv_obj_set_width(s_baud_dd, 150);
    style_dropdown(s_baud_dd);
    lv_obj_add_event_cb(s_baud_dd, baud_changed, LV_EVENT_VALUE_CHANGED, NULL);

    info_row(section, fm_tr(FM_S_PROTO_VER), &s_proto_val);
    info_row(section, fm_tr(FM_S_PARAM_COUNT), &s_count_val);
    info_row(section, fm_tr(FM_S_FLASH_SEQ), &s_flash_val);
    info_row(section, fm_tr(FM_S_FIRMWARE_VERSION), &s_fw_val);

    row = lv_obj_create(section);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(row, 6, 0);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    {
        lv_obj_t *b;
        b = fm_button_create(row, LV_SYMBOL_SAVE, fm_tr(FM_S_WRITE_FLASH), true,
                             save_clicked, NULL);
        lv_obj_set_width(b, LV_PCT(48));
        b = fm_button_create(row, LV_SYMBOL_REFRESH, fm_tr(FM_S_RELOAD_FLASH), false,
                             reload_clicked, NULL);
        lv_obj_set_width(b, LV_PCT(48));
        b = fm_button_create(row, LV_SYMBOL_TRASH, fm_tr(FM_S_FACTORY_DEFAULT), false,
                             defaults_clicked, NULL);
        lv_obj_set_width(b, LV_PCT(48));
        b = fm_button_create(row, LV_SYMBOL_POWER, fm_tr(FM_S_RESET_DEVICE), false,
                             reset_clicked, NULL);
        lv_obj_set_width(b, LV_PCT(48));
    }

    /* About */
    section = section_create(s_root, fm_tr(FM_S_ABOUT));
    s_ver_label = fm_label_create(section, "FOC Monitor 1.0.0", FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(s_ver_label, fm_font(FM_FONT_SMALL), 0);
    label = fm_label_create(section, fm_tr(FM_S_SAVED_AUTO), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);

    {
        lv_obj_t *b = fm_button_create(section, LV_SYMBOL_LIST, fm_tr(FM_S_ABOUT),
                                       false, about_clicked, NULL);
        lv_obj_set_width(b, LV_PCT(100));
    }

    return s_root;
}

static void settings_update(const fm_state_t *st)
{
    char buf[48];

    if (s_root == NULL)
        return;

    if (s_bri_label != NULL) {
        snprintf(buf, sizeof(buf), "%u %%", fm_settings()->brightness);
        fm_set_text(s_bri_label, buf);
    }
    if (s_proto_val != NULL) {
        snprintf(buf, sizeof(buf), "v%u", st->proto_ver);
        fm_set_text(s_proto_val, buf);
        snprintf(buf, sizeof(buf), "%u", st->param_count);
        fm_set_text(s_count_val, buf);
        snprintf(buf, sizeof(buf), "%ld", (long)st->flash_seq);
        fm_set_text(s_flash_val, buf);
        {
            int32_t fw = fm_param_value(FM_PID_S_FW_VERSION, -1);
            if (fw >= 0)
                snprintf(buf, sizeof(buf), "%ld", (long)fw);
            else
                snprintf(buf, sizeof(buf), "--");
            fm_set_text(s_fw_val, buf);
        }
    }
}

static void settings_destroy(void)
{
    s_root = NULL;
    s_bri_label = NULL;
    s_sleep_dd = NULL;
    s_lang_dd = NULL;
    s_baud_dd = NULL;
    s_theme_row = NULL;
    s_proto_val = NULL;
    s_count_val = NULL;
    s_flash_val = NULL;
    s_fw_val = NULL;
    s_ver_label = NULL;
}

const fm_page_desc_t fm_page_settings = {
    .icon = LV_SYMBOL_SETTINGS,
    .title = FM_S_TAB_SETTINGS,
    .create = settings_create,
    .update = settings_update,
    .destroy = settings_destroy,
};
