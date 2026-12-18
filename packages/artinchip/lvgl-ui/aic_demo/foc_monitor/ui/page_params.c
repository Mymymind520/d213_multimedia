/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Parameter browser / editor.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_util.h"

#define PARAM_ROW_MAX 96

typedef struct {
    lv_obj_t *row;
    lv_obj_t *value;
    int       index;
    int32_t   shown;
    uint8_t   dec;
} param_row_t;

static lv_obj_t *s_root;
static lv_obj_t *s_list;
static lv_obj_t *s_count;
static lv_obj_t *s_dirty;
static lv_obj_t *s_empty;
static lv_obj_t *s_seg;
static param_row_t s_rows[PARAM_ROW_MAX];
static int s_row_count;
static int s_group;
static bool s_built;
static uint32_t s_seen_serial;

static bool group_match(const fm_param_t *p, int group)
{
    if (group == 0)
        return true;
    if (group == 1)
        return strcmp(p->group, "Board") == 0;
    if (group == 2)
        return strcmp(p->group, "Motor1") == 0;
    if (group == 3)
        return strcmp(p->group, "Motor2") == 0;
    if (group == 4)
        return strcmp(p->group, "System") == 0;
    return true;
}

static void enum_display(const fm_param_t *p, char *buf, size_t len)
{
    char options[512];
    int32_t values[8];
    int n;
    int current = 0;
    const char *line;
    int i;

    n = 0;
    if (fm_param_is_enum(p->id))
        n = fm_param_enum_build(p->id, options, sizeof(options), values, 8, &current);
    if (n <= 0) {
        snprintf(buf, len, "%ld", (long)p->value);
        return;
    }

    line = options;
    for (i = 0; i < current; i++) {
        line = strchr(line, '\n');
        if (line == NULL) {
            buf[0] = '\0';
            return;
        }
        line++;
    }
    {
        size_t l = strlen(line);
        const char *nl = strchr(line, '\n');
        if (nl != NULL)
            l = (size_t)(nl - line);
        if (l >= len)
            l = len - 1;
        memcpy(buf, line, l);
        buf[l] = '\0';
    }
}

static void format_value(const fm_param_t *p, char *buf, size_t len)
{
    char num[40];

    if (fm_param_is_enum(p->id)) {
        enum_display(p, buf, len);
        return;
    }

    fm_fmt_int(num, sizeof(num), p->value, p->dec);
    if (p->unit[0] != '\0')
        snprintf(buf, len, "%s %s", num, p->unit);
    else
        snprintf(buf, len, "%s", num);
}

static void row_clicked(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    fm_param_t p;

    if (!fm_model_param_get(index, &p))
        return;
    if (!(p.flags & FM_PF_RW) || (p.flags & FM_PF_RO)) {
        fm_ui_toast_str(FM_S_READ_ONLY);
        return;
    }
    fm_param_editor_open(index);
}

static void rebuild_list(void);

static void group_changed(int index, void *user)
{
    (void)user;
    s_group = index;
    s_built = false;
    rebuild_list();
}

static void row_create(lv_obj_t *parent, int index, const fm_param_t *p)
{
    const fm_palette_t *pal = fm_theme();
    param_row_t *r = &s_rows[s_row_count++];
    lv_obj_t *left;
    lv_obj_t *right;
    lv_obj_t *title;
    lv_obj_t *raw;
    lv_obj_t *chev;
    char text[64];
    bool writable = (p->flags & FM_PF_RW) && !(p->flags & FM_PF_RO);

    r->index = index;
    r->shown = p->value;
    r->dec = p->dec;

    r->row = lv_obj_create(parent);
    lv_obj_set_size(r->row, LV_PCT(100), 54);
    lv_obj_set_style_bg_color(r->row, pal->surface2, 0);
    lv_obj_set_style_bg_opa(r->row, LV_OPA_60, 0);
    lv_obj_set_style_radius(r->row, 10, 0);
    lv_obj_set_style_border_width(r->row, 0, 0);
    lv_obj_set_style_pad_all(r->row, 8, 0);
    lv_obj_set_style_pad_hor(r->row, 12, 0);
    lv_obj_set_flex_flow(r->row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r->row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(r->row, LV_OBJ_FLAG_SCROLLABLE);

    left = lv_obj_create(r->row);
    lv_obj_set_flex_grow(left, 1);
    lv_obj_set_height(left, LV_PCT(100));
    lv_obj_set_style_bg_opa(left, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(left, 0, 0);
    lv_obj_set_style_pad_all(left, 0, 0);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(left, LV_OBJ_FLAG_SCROLLABLE);

    fm_param_title(p, text, sizeof(text));
    title = fm_label_create(left, text, FM_FONT_BODY, writable ? pal->text : pal->text_dim);
    lv_obj_set_style_text_font(title, fm_font(FM_FONT_SMALL), 0);

    raw = fm_label_create(left, p->label, FM_FONT_TINY, pal->text_dim);
    lv_obj_set_style_text_font(raw, fm_font(FM_FONT_TINY), 0);

    right = lv_obj_create(r->row);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_style_bg_opa(right, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right, 0, 0);
    lv_obj_set_style_pad_all(right, 0, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 6, 0);
    lv_obj_remove_flag(right, LV_OBJ_FLAG_SCROLLABLE);

    format_value(p, text, sizeof(text));
    r->value = fm_label_create(right, text, FM_FONT_BODY,
                               writable ? pal->accent : pal->text_dim);
    lv_obj_set_style_text_font(r->value, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_style_text_align(r->value, LV_TEXT_ALIGN_RIGHT, 0);

    chev = fm_label_create(right, writable ? LV_SYMBOL_RIGHT : LV_SYMBOL_EYE_CLOSE,
                           FM_FONT_TINY, pal->text_dim);
    lv_obj_set_style_text_font(chev, fm_icon_font(14), 0);

    lv_obj_set_user_data(r->row, (void *)(intptr_t)index);
    lv_obj_add_flag(r->row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r->row, row_clicked, LV_EVENT_CLICKED, NULL);
    if (writable)
        fm_press_anim(r->row);
}

static void rebuild_list(void)
{
    const fm_palette_t *p = fm_theme();
    int count;
    int i;
    int shown = 0;

    if (s_list == NULL)
        return;

    lv_obj_clean(s_list);
    s_row_count = 0;
    s_empty = NULL;
    s_built = false;

    if (!fm_model_params_ready()) {
        s_empty = fm_label_create(s_list, fm_tr(FM_S_LOADING), FM_FONT_BODY, p->text_dim);
        lv_obj_set_width(s_empty, LV_PCT(100));
        lv_obj_set_style_text_align(s_empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_top(s_empty, 60, 0);
        return;
    }

    count = fm_model_param_count();
    for (i = 0; i < count && s_row_count < PARAM_ROW_MAX; i++) {
        fm_param_t prm;

        if (!fm_model_param_get(i, &prm))
            continue;
        if (!group_match(&prm, s_group))
            continue;
        row_create(s_list, i, &prm);
        shown++;
    }

    if (shown == 0) {
        s_empty = fm_label_create(s_list, fm_tr(FM_S_NO_PARAMS), FM_FONT_BODY, p->text_dim);
        lv_obj_set_width(s_empty, LV_PCT(100));
        lv_obj_set_style_text_align(s_empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_top(s_empty, 60, 0);
    }

    if (s_count != NULL) {
        char buf[48];
        snprintf(buf, sizeof(buf), fm_tr(FM_S_PARAM_ITEMS), shown);
        fm_set_text(s_count, buf);
    }

    s_built = true;
}

static void do_save(void *user)
{
    (void)user;
    fm_client_save();
}

static void do_defaults(void *user)
{
    (void)user;
    fm_client_defaults();
}

static void do_reload(void *user)
{
    (void)user;
    fm_client_reload();
}

static void save_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_WRITE_FLASH, FM_S_CONFIRM_WRITE, do_save, NULL);
}

static void defaults_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_FACTORY_DEFAULT, FM_S_CONFIRM_DEFAULTS, do_defaults, NULL);
}

static void reload_clicked(void *user)
{
    (void)user;
    fm_dialog_confirm(FM_S_RELOAD_FLASH, FM_S_CONFIRM_RELOAD, do_reload, NULL);
}

static lv_obj_t *params_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *info;
    lv_obj_t *bottom;
    static const char *seg_labels[5];

    seg_labels[0] = fm_tr(FM_S_PARAM_ALL);
    seg_labels[1] = fm_tr(FM_S_PARAM_BOARD);
    seg_labels[2] = fm_tr(FM_S_PARAM_M1);
    seg_labels[3] = fm_tr(FM_S_PARAM_M2);
    seg_labels[4] = fm_tr(FM_S_PARAM_SYS);

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 6, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    s_seg = fm_seg_create(s_root, seg_labels, 5, s_group, group_changed, NULL);

    info = lv_obj_create(s_root);
    lv_obj_set_size(info, LV_PCT(100), 22);
    lv_obj_set_style_bg_opa(info, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(info, 0, 0);
    lv_obj_set_style_pad_all(info, 0, 0);
    lv_obj_set_style_pad_hor(info, 4, 0);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(info, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(info, LV_OBJ_FLAG_SCROLLABLE);

    s_count = fm_label_create(info, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_count, fm_font(FM_FONT_TINY), 0);
    s_dirty = fm_label_create(info, "", FM_FONT_TINY, p->warn);
    lv_obj_set_style_text_font(s_dirty, fm_font(FM_FONT_TINY), 0);

    s_list = lv_obj_create(s_root);
    lv_obj_set_width(s_list, LV_PCT(100));
    lv_obj_set_flex_grow(s_list, 1);
    lv_obj_set_style_bg_opa(s_list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_list, 0, 0);
    lv_obj_set_style_pad_all(s_list, 0, 0);
    lv_obj_set_style_pad_row(s_list, 6, 0);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_AUTO);

    bottom = lv_obj_create(s_root);
    lv_obj_set_size(bottom, LV_PCT(100), 44);
    lv_obj_set_style_bg_opa(bottom, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bottom, 0, 0);
    lv_obj_set_style_pad_all(bottom, 0, 0);
    lv_obj_set_flex_flow(bottom, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bottom, 6, 0);
    lv_obj_remove_flag(bottom, LV_OBJ_FLAG_SCROLLABLE);

    {
        lv_obj_t *btn;

        btn = fm_button_create(bottom, LV_SYMBOL_SAVE, fm_tr(FM_S_WRITE_FLASH), true,
                               save_clicked, NULL);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 40);

        btn = fm_button_create(bottom, LV_SYMBOL_REFRESH, fm_tr(FM_S_RELOAD_FLASH), false,
                               reload_clicked, NULL);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 40);
        lv_obj_set_style_pad_hor(btn, 6, 0);

        btn = fm_button_create(bottom, LV_SYMBOL_TRASH, fm_tr(FM_S_FACTORY_DEFAULT), false,
                               defaults_clicked, NULL);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, 40);
        lv_obj_set_style_pad_hor(btn, 6, 0);
    }

    s_built = false;
    rebuild_list();
    return s_root;
}

static void params_update(const fm_state_t *st)
{
    uint32_t serial;
    int i;

    (void)st;

    if (s_list == NULL)
        return;

    if (!fm_model_params_ready()) {
        if (!s_built && s_empty == NULL)
            rebuild_list();
        if (s_dirty != NULL)
            fm_set_text(s_dirty, "");
        return;
    }

    if (!s_built) {
        rebuild_list();
        return;
    }

    if (s_seg != NULL && fm_model_param_dirty()) {
        fm_set_text(s_dirty, fm_tr(FM_S_UNSAVED_CHANGES));
    } else {
        fm_set_text(s_dirty, "");
    }

    serial = fm_model_serial();
    if (serial == s_seen_serial)
        return;
    s_seen_serial = serial;

    for (i = 0; i < s_row_count; i++) {
        param_row_t *r = &s_rows[i];
        fm_param_t p;
        char text[64];

        if (!fm_model_param_get(r->index, &p))
            continue;
        if (p.value == r->shown && p.dec == r->dec)
            continue;
        r->shown = p.value;
        r->dec = p.dec;
        format_value(&p, text, sizeof(text));
        fm_set_text(r->value, text);
    }
}

static void params_enter(void)
{
    s_seen_serial = 0;
    s_built = false;
    if (s_list != NULL)
        rebuild_list();
}

static void params_destroy(void)
{
    s_root = NULL;
    s_list = NULL;
    s_count = NULL;
    s_dirty = NULL;
    s_empty = NULL;
    s_seg = NULL;
    s_built = false;
    s_row_count = 0;
}

const fm_page_desc_t fm_page_params = {
    .icon = LV_SYMBOL_LIST,
    .title = FM_S_TAB_PARAMS,
    .create = params_create,
    .update = params_update,
    .enter = params_enter,
    .destroy = params_destroy,
};
