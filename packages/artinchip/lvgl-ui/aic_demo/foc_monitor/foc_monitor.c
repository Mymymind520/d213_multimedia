/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * FOC dual motor monitor - UI shell, boot logo and page navigation.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_ui.h"
#include "fm_pages.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_font.h"
#include "fm_settings.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_proto.h"
#include "fm_logo.h"
#include "fm_util.h"

extern int lv_port_disp_set_rotation(int rotation);

#define FM_NAV_COUNT   6
#define FM_TICK_MS     33
#define FM_SPLASH_MS   2300

static lv_obj_t *s_scr;
static lv_obj_t *s_top;
static lv_obj_t *s_content;
static lv_obj_t *s_nav;
static lv_obj_t *s_nav_pill;
static lv_obj_t *s_nav_items[FM_NAV_COUNT];
static lv_obj_t *s_nav_icons[FM_NAV_COUNT];
static lv_obj_t *s_nav_labels[FM_NAV_COUNT];
static lv_obj_t *s_status_dot;
static lv_obj_t *s_status_label;
static lv_obj_t *s_temp_label;
static lv_obj_t *s_top_logo;
static lv_obj_t *s_pages[FM_PAGE_COUNT];

static lv_timer_t *s_tick;
static lv_obj_t *s_toast;
static lv_timer_t *s_toast_timer;

static int  s_active = -1;
static int  s_w = 480;
static int  s_h = 800;
static int  s_nav_w;
static int  s_nav_h;
static int  s_top_h;
static bool s_portrait = true;
static bool s_splash = true;
static uint32_t s_splash_t0;
static uint32_t s_nav_lock;
static bool s_rebuild_pending;
static bool s_visual_pending;
static bool s_screen_off;
static int  s_boot_bri;
static int  s_logo_tick_div;

/* splash widgets */
static lv_obj_t *s_splash_logo;
static lv_obj_t *s_splash_bar;
static lv_obj_t *s_splash_hint;
static lv_obj_t *s_splash_pct;

/* ------------------------------------------------------------- animation */
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)(v * 255 / 100), 0);
}

static void anim_in_cb(void *var, int32_t v)
{
    lv_obj_t *obj = (lv_obj_t *)var;

    lv_obj_set_style_opa(obj, (lv_opa_t)(v * 255 / 100), 0);
    lv_obj_set_style_translate_y(obj, (100 - v) * 18 / 100, 0);
}

static void anim_in_done(lv_anim_t *a)
{
    lv_obj_t *obj = (lv_obj_t *)a->var;

    lv_obj_set_style_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_translate_y(obj, 0, 0);
}

static void anim_out_done(lv_anim_t *a)
{
    lv_obj_t *obj = (lv_obj_t *)a->var;

    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_translate_x(obj, 0, 0);
}

static void anim_translate_y_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_y((lv_obj_t *)var, v, 0);
}

static void fade_in(lv_obj_t *obj, uint32_t delay, uint32_t duration)
{
    lv_anim_t a;

    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, anim_opa_cb);
    lv_anim_start(&a);
}

/* ---------------------------------------------------------------- toast */
static void toast_delete(void)
{
    if (s_toast_timer != NULL) {
        lv_timer_delete(s_toast_timer);
        s_toast_timer = NULL;
    }
    if (s_toast != NULL) {
        lv_obj_delete(s_toast);
        s_toast = NULL;
    }
}

static void toast_timer_cb(lv_timer_t *t)
{
    (void)t;
    s_toast_timer = NULL;
    if (s_toast != NULL) {
        lv_obj_delete(s_toast);
        s_toast = NULL;
    }
    lv_timer_delete(t);
}

void fm_ui_toast(const char *text, lv_color_t color)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *box;
    lv_obj_t *label;
    int maxw = s_w * 82 / 100;

    if (text == NULL || text[0] == '\0')
        return;

    toast_delete();

    box = lv_obj_create(lv_layer_top());
    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(box, p->surface, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, 12, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, color, 0);
    lv_obj_set_style_pad_hor(box, 14, 0);
    lv_obj_set_style_pad_ver(box, 8, 0);
    lv_obj_set_style_shadow_width(box, 18, 0);
    lv_obj_set_style_shadow_color(box, lv_color_black(), 0);
    lv_obj_set_style_shadow_opa(box, LV_OPA_30, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    label = fm_label_create(box, text, FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_style_max_width(label, maxw, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_align(box, LV_ALIGN_BOTTOM_MID, 0, s_portrait ? -(s_nav_h + 14) : -22);
    lv_obj_set_style_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_translate_y(box, 26, 0);

    {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, box);
        lv_anim_set_values(&a, 0, 100);
        lv_anim_set_duration(&a, 220);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&a, anim_opa_cb);
        lv_anim_start(&a);

        lv_anim_init(&a);
        lv_anim_set_var(&a, box);
        lv_anim_set_values(&a, 26, 0);
        lv_anim_set_duration(&a, 260);
        lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
        lv_anim_set_exec_cb(&a, anim_translate_y_cb);
        lv_anim_start(&a);
    }

    s_toast = box;
    s_toast_timer = lv_timer_create(toast_timer_cb, 2400, NULL);
}

void fm_ui_toast_str(fm_str_t id)
{
    fm_ui_toast(fm_tr(id), fm_theme()->accent);
}

/* ------------------------------------------------------------------ nav */
static void nav_pill_place(int index, bool animate)
{
    int x, y, w, h;
    int pad = 4;

    if (s_nav_pill == NULL || s_nav == NULL)
        return;
    if (index < 0 || index >= FM_NAV_COUNT) {
        lv_obj_add_flag(s_nav_pill, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(s_nav_pill, LV_OBJ_FLAG_HIDDEN);

    if (s_portrait) {
        int item_w = s_w / FM_NAV_COUNT;
        x = index * item_w + pad;
        y = pad;
        w = item_w - pad * 2;
        h = s_nav_h - pad * 2;
    } else {
        int item_h = s_h / FM_NAV_COUNT;
        x = pad;
        y = index * item_h + pad;
        w = s_nav_w - pad * 2;
        h = item_h - pad * 2;
    }

    if (!animate) {
        lv_obj_set_pos(s_nav_pill, x, y);
        lv_obj_set_size(s_nav_pill, w, h);
        return;
    }

    {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, s_nav_pill);
        lv_anim_set_duration(&a, 230);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        if (s_portrait) {
            lv_anim_set_values(&a, lv_obj_get_x(s_nav_pill), x);
            lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_x);
            lv_anim_start(&a);
            lv_anim_init(&a);
            lv_anim_set_var(&a, s_nav_pill);
            lv_anim_set_duration(&a, 230);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_set_values(&a, lv_obj_get_width(s_nav_pill), w);
            lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_width);
            lv_anim_start(&a);
        } else {
            lv_anim_set_values(&a, lv_obj_get_y(s_nav_pill), y);
            lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
            lv_anim_start(&a);
            lv_anim_init(&a);
            lv_anim_set_var(&a, s_nav_pill);
            lv_anim_set_duration(&a, 230);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_set_values(&a, lv_obj_get_height(s_nav_pill), h);
            lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_height);
            lv_anim_start(&a);
        }
    }
}

static void nav_colors(int index)
{
    const fm_palette_t *p = fm_theme();
    int i;

    for (i = 0; i < FM_NAV_COUNT; i++) {
        lv_color_t c = (i == index) ? p->accent : p->text_dim;
        if (s_nav_icons[i] != NULL)
            lv_obj_set_style_text_color(s_nav_icons[i], c, 0);
        if (s_nav_labels[i] != NULL)
            lv_obj_set_style_text_color(s_nav_labels[i], c, 0);
    }
}

static void nav_clicked(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));

    if (s_nav_lock != 0 && (int32_t)(fm_now_ms() - s_nav_lock) < 0)
        return;
    fm_ui_go_page(idx);
}

static void build_nav(void)
{
    const fm_palette_t *p = fm_theme();
    int i;

    if (s_portrait) {
        lv_obj_set_pos(s_nav, 0, s_h - s_nav_h);
        lv_obj_set_size(s_nav, s_w, s_nav_h);
    } else {
        lv_obj_set_pos(s_nav, 0, 0);
        lv_obj_set_size(s_nav, s_nav_w, s_h);
    }
    lv_obj_set_style_bg_color(s_nav, p->surface, 0);
    lv_obj_set_style_bg_opa(s_nav, LV_OPA_COVER, 0);
    if (s_portrait) {
        lv_obj_set_style_border_side(s_nav, LV_BORDER_SIDE_TOP, 0);
    } else {
        lv_obj_set_style_border_side(s_nav, LV_BORDER_SIDE_RIGHT, 0);
    }
    lv_obj_set_style_border_width(s_nav, 1, 0);
    lv_obj_set_style_border_color(s_nav, p->border, 0);
    lv_obj_set_style_radius(s_nav, 0, 0);
    lv_obj_set_style_pad_all(s_nav, 0, 0);
    lv_obj_remove_flag(s_nav, LV_OBJ_FLAG_SCROLLABLE);

    s_nav_pill = lv_obj_create(s_nav);
    lv_obj_set_style_bg_color(s_nav_pill, p->accent, 0);
    lv_obj_set_style_bg_opa(s_nav_pill, LV_OPA_20, 0);
    lv_obj_set_style_radius(s_nav_pill, 13, 0);
    lv_obj_set_style_border_width(s_nav_pill, 1, 0);
    lv_obj_set_style_border_color(s_nav_pill, p->accent, 0);
    lv_obj_set_style_border_opa(s_nav_pill, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(s_nav_pill, 0, 0);
    lv_obj_remove_flag(s_nav_pill, LV_OBJ_FLAG_SCROLLABLE);

    for (i = 0; i < FM_NAV_COUNT; i++) {
        const fm_page_desc_t *desc = fm_page_get(i);
        lv_obj_t *item = lv_button_create(s_nav);
        lv_obj_t *icon;
        lv_obj_t *label;
        int iw, ih, ix, iy;

        if (s_portrait) {
            iw = s_w / FM_NAV_COUNT;
            ih = s_nav_h;
            ix = i * iw;
            iy = 0;
        } else {
            iw = s_nav_w;
            ih = s_h / FM_NAV_COUNT;
            ix = 0;
            iy = i * ih;
        }
        lv_obj_set_pos(item, ix, iy);
        lv_obj_set_size(item, iw, ih);
        lv_obj_set_style_bg_opa(item, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(item, 0, 0);
        lv_obj_set_style_radius(item, 0, 0);
        lv_obj_set_style_shadow_width(item, 0, 0);
        lv_obj_set_style_pad_all(item, 0, 0);
        lv_obj_set_flex_flow(item, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(item, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(item, 2, 0);
        lv_obj_remove_flag(item, LV_OBJ_FLAG_SCROLLABLE);

        icon = fm_label_create(item, desc->icon, FM_FONT_SMALL, p->text_dim);
        lv_obj_set_style_text_font(icon, fm_icon_font(s_portrait ? 20 : 22), 0);
        label = fm_label_create(item, fm_tr(desc->title), FM_FONT_TINY, p->text_dim);
        lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);

        lv_obj_set_user_data(item, (void *)(intptr_t)i);
        lv_obj_add_event_cb(item, nav_clicked, LV_EVENT_CLICKED, NULL);
        fm_press_anim(item);

        s_nav_items[i] = item;
        s_nav_icons[i] = icon;
        s_nav_labels[i] = label;
    }
}

/* ---------------------------------------------------------------- pages */
static void page_reset_children(lv_obj_t *page)
{
    uint32_t i;
    uint32_t n = lv_obj_get_child_count(page);

    for (i = 0; i < n && i < 14; i++) {
        lv_obj_t *child = lv_obj_get_child(page, i);
        lv_obj_set_style_opa(child, LV_OPA_COVER, 0);
        lv_obj_set_style_translate_y(child, 0, 0);
    }
}

static void show_page(int index, bool animate)
{
    const fm_page_desc_t *desc;
    lv_obj_t *page;
    int old = s_active;
    uint32_t i;

    if (index < 0 || index >= FM_PAGE_COUNT)
        return;

    desc = fm_page_get(index);
    if (desc == NULL)
        return;

    if (s_pages[index] == NULL) {
        s_pages[index] = desc->create(s_content);
        if (s_pages[index] != NULL)
            lv_obj_set_size(s_pages[index], LV_PCT(100), LV_PCT(100));
    }
    page = s_pages[index];
    if (page == NULL)
        return;

    if (old >= 0 && old != index && s_pages[old] != NULL) {
        const fm_page_desc_t *od = fm_page_get(old);
        if (od != NULL && od->leave != NULL)
            od->leave();
    }

    s_active = index;
    lv_obj_move_to_index(page, -1);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(page, animate ? LV_OPA_TRANSP : LV_OPA_COVER, 0);

    if (old >= 0 && old != index && s_pages[old] != NULL) {
        lv_obj_t *op = s_pages[old];

        if (animate) {
            lv_anim_t a;

            lv_anim_init(&a);
            lv_anim_set_var(&a, op);
            lv_anim_set_values(&a, 100, 0);
            lv_anim_set_duration(&a, 170);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
            lv_anim_set_exec_cb(&a, anim_opa_cb);
            lv_anim_set_completed_cb(&a, anim_out_done);
            lv_anim_start(&a);
        } else {
            lv_obj_add_flag(op, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (desc->enter != NULL)
        desc->enter();

    if (animate) {
        fade_in(page, 0, 170);
        for (i = 0; i < lv_obj_get_child_count(page) && i < 14; i++) {
            lv_obj_t *child = lv_obj_get_child(page, i);
            lv_anim_t a;

            lv_obj_set_style_opa(child, LV_OPA_TRANSP, 0);
            lv_obj_set_style_translate_y(child, 18, 0);

            lv_anim_init(&a);
            lv_anim_set_var(&a, child);
            lv_anim_set_values(&a, 0, 100);
            lv_anim_set_duration(&a, 280);
            lv_anim_set_delay(&a, 50 + i * 22);
            lv_anim_set_path_cb(&a, lv_anim_path_custom_bezier3);
            lv_anim_set_bezier3_param(&a,
                                      LV_BEZIER_VAL_FLOAT(0.16),
                                      LV_BEZIER_VAL_FLOAT(1.0),
                                      LV_BEZIER_VAL_FLOAT(0.30),
                                      LV_BEZIER_VAL_FLOAT(1.0));
            lv_anim_set_exec_cb(&a, anim_in_cb);
            lv_anim_set_completed_cb(&a, anim_in_done);
            lv_anim_start(&a);
        }
    } else {
        page_reset_children(page);
    }

    if (index < FM_NAV_COUNT) {
        nav_pill_place(index, animate);
        nav_colors(index);
        fm_settings()->last_page = (uint8_t)index;
        fm_settings_mark_dirty();
    } else {
        nav_pill_place(-1, false);
        nav_colors(-1);
    }

    s_nav_lock = fm_now_ms() + 260;
}

void fm_ui_go_page(int page)
{
    if (page < 0 || page >= FM_PAGE_COUNT || page == s_active)
        return;
    show_page(page, true);
}

int fm_ui_page_index(void)
{
    return s_active;
}

/* --------------------------------------------------------------- top bar */
static void build_top(void)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *logo_holder;
    lv_obj_t *title;
    lv_obj_t *status;
    lv_obj_t *dot;
    lv_obj_t *label;

    lv_obj_set_pos(s_top, s_portrait ? 0 : s_nav_w, 0);
    lv_obj_set_size(s_top, s_portrait ? s_w : s_w - s_nav_w, s_top_h);
    lv_obj_set_style_bg_color(s_top, p->bg, 0);
    lv_obj_set_style_bg_opa(s_top, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_top, 0, 0);
    lv_obj_set_style_pad_hor(s_top, 10, 0);
    lv_obj_set_style_pad_ver(s_top, 0, 0);
    lv_obj_set_flex_flow(s_top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_top, 8, 0);
    lv_obj_remove_flag(s_top, LV_OBJ_FLAG_SCROLLABLE);

    logo_holder = lv_obj_create(s_top);
    lv_obj_set_size(logo_holder, 30, 30);
    lv_obj_set_style_bg_opa(logo_holder, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(logo_holder, 0, 0);
    lv_obj_set_style_pad_all(logo_holder, 0, 0);
    lv_obj_remove_flag(logo_holder, LV_OBJ_FLAG_SCROLLABLE);
    s_top_logo = fm_logo_create(logo_holder, 30);
    lv_obj_center(s_top_logo);

    title = fm_label_create(s_top, fm_tr(FM_S_APP_NAME), FM_FONT_BODY, p->text);
    lv_obj_set_style_text_font(title, fm_font(FM_FONT_BODY), 0);
    lv_obj_set_flex_grow(title, 1);

    status = lv_obj_create(s_top);
    lv_obj_set_size(status, LV_SIZE_CONTENT, 26);
    lv_obj_set_style_bg_color(status, p->surface2, 0);
    lv_obj_set_style_bg_opa(status, LV_OPA_60, 0);
    lv_obj_set_style_radius(status, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(status, 0, 0);
    lv_obj_set_style_pad_hor(status, 8, 0);
    lv_obj_set_style_pad_ver(status, 2, 0);
    lv_obj_set_flex_flow(status, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(status, 5, 0);
    lv_obj_remove_flag(status, LV_OBJ_FLAG_SCROLLABLE);

    dot = lv_obj_create(status);
    lv_obj_set_size(dot, 8, 8);
    lv_obj_set_style_bg_color(dot, p->danger, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
    s_status_dot = dot;

    label = fm_label_create(status, fm_tr(FM_S_OFFLINE), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    s_status_label = label;

    s_temp_label = fm_label_create(s_top, "--", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_temp_label, fm_font(FM_FONT_TINY), 0);
}

/* --------------------------------------------------------------- layout */
static void build_main(int initial_page)
{
    const fm_palette_t *p = fm_theme();

    s_w = (int)lv_display_get_horizontal_resolution(NULL);
    s_h = (int)lv_display_get_vertical_resolution(NULL);
    if (s_w <= 0)
        s_w = 480;
    if (s_h <= 0)
        s_h = 800;
    s_portrait = (s_w < s_h);
    s_nav_w = s_portrait ? 0 : 88;
    s_top_h = (int)(s_h * 75 / 1000);
    if (s_top_h < 46)
        s_top_h = 46;
    if (s_top_h > 66)
        s_top_h = 66;
    s_nav_h = (int)(s_h * 95 / 1000);
    if (s_nav_h < 58)
        s_nav_h = 58;
    if (s_nav_h > 78)
        s_nav_h = 78;

    lv_obj_clean(s_scr);
    fm_style_screen(s_scr);

    s_top = lv_obj_create(s_scr);
    s_content = lv_obj_create(s_scr);
    s_nav = lv_obj_create(s_scr);

    rt_kprintf("foc_monitor: main layout %dx%d (%s)\n", s_w, s_h,
               s_portrait ? "portrait" : "landscape");

    build_top();

    if (s_portrait) {
        lv_obj_set_pos(s_content, 0, s_top_h);
        lv_obj_set_size(s_content, s_w, s_h - s_top_h - s_nav_h);
    } else {
        lv_obj_set_pos(s_content, s_nav_w, s_top_h);
        lv_obj_set_size(s_content, s_w - s_nav_w, s_h - s_top_h);
    }
    lv_obj_set_style_bg_opa(s_content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_content, 0, 0);
    lv_obj_set_style_pad_all(s_content, 8, 0);
    lv_obj_remove_flag(s_content, LV_OBJ_FLAG_SCROLLABLE);

    build_nav();

    if (initial_page < 0 || initial_page >= FM_PAGE_COUNT)
        initial_page = FM_PAGE_DASHBOARD;

    s_active = -1;
    show_page(initial_page, false);

    s_nav_lock = 0;
    (void)p;
}

/* --------------------------------------------------------------- splash */
static void finish_splash(void)
{
    int page;

    if (!s_splash)
        return;
    s_splash = false;
    if (s_splash_logo != NULL) {
        s_splash_logo = NULL;
    }
    s_splash_bar = NULL;
    s_splash_hint = NULL;
    s_splash_pct = NULL;

    page = fm_settings()->last_page;
    if (page < 0 || page >= FM_NAV_COUNT)
        page = FM_PAGE_DASHBOARD;
    build_main(page);
}

static void splash_clicked(lv_event_t *e)
{
    (void)e;
    finish_splash();
}

static void build_splash(void)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *label;
    lv_obj_t *bar;

    s_w = (int)lv_display_get_horizontal_resolution(NULL);
    s_h = (int)lv_display_get_vertical_resolution(NULL);
    if (s_w <= 0)
        s_w = 480;
    if (s_h <= 0)
        s_h = 800;
    s_portrait = (s_w < s_h);
    s_nav_h = 0;

    s_scr = lv_screen_active();
    lv_obj_clean(s_scr);
    fm_style_screen(s_scr);
    lv_obj_set_style_bg_color(s_scr, p->bg, 0);
    lv_obj_set_style_bg_grad_color(s_scr, p->bg2, 0);
    lv_obj_set_style_bg_grad_dir(s_scr, LV_GRAD_DIR_VER, 0);
    lv_obj_add_flag(s_scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_scr, splash_clicked, LV_EVENT_CLICKED, NULL);

    s_splash_logo = fm_logo_create(s_scr, s_portrait ? 170 : 150);
    lv_obj_align(s_splash_logo, LV_ALIGN_CENTER, 0, -s_h / 8);
    lv_obj_set_style_opa(s_splash_logo, LV_OPA_TRANSP, 0);
    fade_in(s_splash_logo, 80, 600);

    label = fm_label_create(s_scr, fm_tr(FM_S_APP_NAME), FM_FONT_HUGE, p->text);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_HUGE), 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, s_h / 16);
    lv_obj_set_style_text_letter_space(label, 2, 0);

    label = fm_label_create(s_scr, fm_tr(FM_S_APP_SUB), FM_FONT_SMALL, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, s_h / 16 + 38);

    bar = lv_bar_create(s_scr);
    lv_obj_set_size(bar, s_w * 44 / 100, 5);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -s_h / 10);
    lv_obj_set_style_bg_color(bar, p->surface2, 0);
    lv_obj_set_style_bg_color(bar, p->accent, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    s_splash_bar = bar;

    s_splash_pct = fm_label_create(s_scr, "0 %", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_splash_pct, fm_font(FM_FONT_TINY), 0);
    lv_obj_align(s_splash_pct, LV_ALIGN_BOTTOM_MID, 0, -s_h / 10 - 20);

    s_splash_hint = fm_label_create(s_scr, fm_tr(FM_S_CONNECTING), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_splash_hint, fm_font(FM_FONT_TINY), 0);
    lv_obj_align(s_splash_hint, LV_ALIGN_BOTTOM_MID, 0, -s_h / 10 - 44);

    label = fm_label_create(s_scr, "v1.0.0", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -18);

    s_splash_t0 = fm_now_ms();
    s_boot_bri = 0;
    fm_backlight_set(0);
    rt_kprintf("foc_monitor: splash %dx%d\n", s_w, s_h);
}

static void splash_tick(void)
{
    uint32_t el = fm_now_ms() - s_splash_t0;
    int pct;
    int target = fm_settings()->brightness;

    if (s_splash_logo != NULL)
        fm_logo_tick(s_splash_logo);

    pct = (int)(el * 100 / FM_SPLASH_MS);
    if (pct > 100)
        pct = 100;
    if (s_splash_bar != NULL)
        lv_bar_set_value(s_splash_bar, pct, LV_ANIM_OFF);
    if (s_splash_pct != NULL && (pct % 5 == 0)) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d %%", pct);
        fm_set_text(s_splash_pct, buf);
    }
    if (s_splash_hint != NULL && el > 900 && el < 1000)
        fm_set_text(s_splash_hint, fm_tr(FM_S_READY));

    if (s_boot_bri < target) {
        s_boot_bri += (target - s_boot_bri + 5) / 6;
        if (s_boot_bri >= target)
            s_boot_bri = target;
        fm_backlight_set(s_boot_bri);
    }

    if (el >= FM_SPLASH_MS)
        finish_splash();
}

/* --------------------------------------------------------------- events */
static void handle_events(void)
{
    fm_event_t ev;

    while (fm_model_take_event(&ev)) {
        switch (ev.kind) {
        case FM_EV_CONNECTED:
            fm_ui_toast_str(FM_S_TOAST_CONNECTED);
            break;
        case FM_EV_LOST:
            fm_ui_toast_str(FM_S_TOAST_LOST);
            break;
        case FM_EV_CAPTURE_DONE:
            if (ev.status == 0)
                fm_ui_toast_str(FM_S_TOAST_CAPTURE_DONE);
            break;
        case FM_EV_ACK:
            switch (ev.cmd) {
            case FM_CMD_SAVE:
                fm_ui_toast_str(ev.status == 0 ? FM_S_TOAST_SAVED : FM_S_TOAST_SAVE_FAIL);
                break;
            case FM_CMD_DEFAULTS:
                if (ev.status == 0)
                    fm_ui_toast_str(FM_S_TOAST_DEFAULTS);
                break;
            case FM_CMD_RELOAD:
                if (ev.status == 0)
                    fm_ui_toast_str(FM_S_TOAST_RELOADED);
                break;
            case FM_CMD_SET_PARAM:
                if (ev.status < 0)
                    fm_ui_toast_str(FM_S_TOAST_SET_FAILED);
                break;
            case FM_CMD_START:
            case FM_CMD_STOP:
            case FM_CMD_SET_SPEED:
            case FM_CMD_SET_TORQUE:
            case FM_CMD_SET_POS:
            case FM_CMD_CLEAR_FAULT:
            case FM_CMD_HOLD:
            case FM_CMD_OL_TEST:
                if (ev.status < 0)
                    fm_ui_toast_str(FM_S_TOAST_CMD_FAILED);
                break;
            default:
                break;
            }
            break;
        default:
            break;
        }
    }
}

static void update_status(const fm_state_t *st)
{
    const fm_palette_t *p = fm_theme();
    char buf[32];

    if (s_status_dot != NULL) {
        lv_obj_set_style_bg_color(s_status_dot, st->connected ? p->success : p->danger, 0);
        lv_obj_set_style_bg_opa(s_status_dot, LV_OPA_COVER, 0);
    }
    if (s_status_label != NULL) {
        fm_set_text(s_status_label, fm_tr(st->connected ? FM_S_ONLINE : FM_S_OFFLINE));
        lv_obj_set_style_text_color(s_status_label, st->connected ? p->text : p->text_dim, 0);
    }
    if (s_temp_label != NULL) {
        if (st->tele_valid) {
            int16_t t = st->temp_dc;
            snprintf(buf, sizeof(buf), "%d.%d\xC2\xB0" "C", t / 10,
                     t < 0 ? -(t % 10) : (t % 10));
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        fm_set_text(s_temp_label, buf);
    }
}

/* ---------------------------------------------------------------- tick */
static void main_tick(void)
{
    fm_state_t st;
    uint32_t now = fm_now_ms();

    if (s_rebuild_pending) {
        s_rebuild_pending = false;
        fm_ui_rebuild_now();
        return;
    }

    handle_events();
    fm_model_snapshot(&st);
    update_status(&st);

    if (s_active >= 0 && s_active < FM_PAGE_COUNT && s_pages[s_active] != NULL) {
        const fm_page_desc_t *desc = fm_page_get(s_active);
        if (desc != NULL && desc->update != NULL)
            desc->update(&st);
    }

    s_logo_tick_div++;
    if (s_top_logo != NULL && (s_logo_tick_div % 3) == 0)
        fm_logo_tick(s_top_logo);

    fm_settings_flush(now);

    /* idle backlight control */
    if (!s_screen_off) {
        uint32_t idle = lv_display_get_inactive_time(NULL);
        uint32_t limit = (uint32_t)fm_settings()->sleep_s * 1000u;
        if (limit > 0 && idle > limit) {
            fm_backlight_set(0);
            s_screen_off = true;
        }
    } else {
        uint32_t idle = lv_display_get_inactive_time(NULL);
        if (idle < 400) {
            fm_backlight_set(fm_settings()->brightness);
            s_screen_off = false;
        }
    }
}

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    if (s_splash) {
        splash_tick();
        return;
    }
    main_tick();
}

/* ------------------------------------------------------------- rebuild */
void fm_ui_rebuild_now(void)
{
    int page = s_active;
    int i;

    if (s_splash) {
        s_rebuild_pending = false;
        return;
    }

    fm_dialog_close();
    fm_param_editor_close();
    toast_delete();

    if (s_active >= 0 && s_active < FM_PAGE_COUNT) {
        const fm_page_desc_t *ad = fm_page_get(s_active);
        if (ad != NULL && ad->leave != NULL)
            ad->leave();
    }

    for (i = 0; i < FM_PAGE_COUNT; i++) {
        const fm_page_desc_t *desc = fm_page_get(i);
        if (s_pages[i] != NULL && desc != NULL && desc->destroy != NULL)
            desc->destroy();
        s_pages[i] = NULL;
    }

    lv_obj_clean(s_scr);
    s_top = NULL;
    s_content = NULL;
    s_nav = NULL;
    s_nav_pill = NULL;
    s_top_logo = NULL;
    s_status_dot = NULL;
    s_status_label = NULL;
    s_temp_label = NULL;
    memset(s_nav_items, 0, sizeof(s_nav_items));
    memset(s_nav_icons, 0, sizeof(s_nav_icons));
    memset(s_nav_labels, 0, sizeof(s_nav_labels));

    if (s_visual_pending) {
        fm_i18n_set_lang((fm_lang_t)fm_settings()->lang);
        fm_theme_set(fm_settings()->theme);
        fm_font_set_scale(fm_settings()->font_size);
        s_visual_pending = false;
    }

    if (page < 0 || page >= FM_PAGE_COUNT)
        page = FM_PAGE_DASHBOARD;
    build_main(page);
}

void fm_ui_schedule_rebuild(void)
{
    s_rebuild_pending = true;
}

void fm_ui_apply_visual_change(void)
{
    s_visual_pending = true;
    s_rebuild_pending = true;
}

/* ------------------------------------------------------------- public */
int fm_ui_width(void)
{
    return s_w;
}

int fm_ui_height(void)
{
    return s_h;
}

int fm_ui_is_portrait(void)
{
    return s_portrait;
}

int fm_ui_nav_width(void)
{
    return s_nav_w;
}

lv_obj_t *fm_ui_content(void)
{
    return s_content;
}

/* ------------------------------------------------------------- init */
void ui_init(void)
{
    fm_settings_t *set;

    rt_kprintf("foc_monitor: ui_init!\n");

    fm_settings_init();
    fm_settings_load();
    set = fm_settings();

    fm_theme_init();
    fm_theme_set(set->theme);

    fm_font_init();
    fm_font_set_scale(set->font_size);

    fm_model_init();

    fm_settings_apply_display();
    fm_backlight_set(0);
    s_boot_bri = 0;

    fm_link_init();
    fm_link_set_baud(fm_settings_baud());

    rt_kprintf("foc_monitor: display %u x %u, lang %u, theme %u, font %u\n",
               (unsigned)lv_display_get_horizontal_resolution(NULL),
               (unsigned)lv_display_get_vertical_resolution(NULL),
               set->lang, set->theme, set->font_size);

    s_scr = lv_screen_active();
    if (set->logo) {
        s_splash = true;
        build_splash();
    } else {
        s_splash = false;
        s_boot_bri = set->brightness;
        fm_backlight_set(set->brightness);
        build_main(set->last_page);
    }

    if (s_tick == NULL)
        s_tick = lv_timer_create(tick_cb, FM_TICK_MS, NULL);
}
