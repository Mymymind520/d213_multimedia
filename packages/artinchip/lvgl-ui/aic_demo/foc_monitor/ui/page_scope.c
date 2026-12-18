/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Multi channel oscilloscope: 20 Hz live history plus a 2 kHz snapshot.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_graph.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_settings.h"
#include "fm_util.h"

#define SCOPE_CH        16
#define SCOPE_POINTS    600
#define SCOPE_MAX_LINES 6

enum {
    LIVE_TB_1S = 0,
    LIVE_TB_2S,
    LIVE_TB_5S,
    LIVE_TB_10S,
    LIVE_TB_30S,
    LIVE_TB_COUNT
};

static const int s_tb_points[LIVE_TB_COUNT] = { 20, 40, 100, 200, 600 };

static int16_t s_hist[SCOPE_CH][SCOPE_POINTS];
static int s_count;
static bool s_paused;
static int s_mode;          /* 0 live, 1 capture */
static int s_tb = 2;
static uint16_t s_mask;
static int s_capture_motor;
static int s_capture_points = 256;
static int s_capture_decim = 10;
static bool s_capture_pending;
static uint32_t s_capture_t0;

static lv_obj_t *s_root;
static lv_obj_t *s_graph;
static lv_obj_t *s_range_label;
static lv_obj_t *s_cursor_label;
static lv_obj_t *s_status_label;
static lv_obj_t *s_legend;
static lv_obj_t *s_mode_seg;
static lv_obj_t *s_tb_seg;
static lv_obj_t *s_capture_row;
static lv_obj_t *s_pause_btn;
static lv_obj_t *s_pause_icon;
static lv_obj_t *s_capture_btn;
static lv_obj_t *s_capture_progress;
static fm_graph_data_t s_gdata;
static char s_chname[SCOPE_CH][40];
static int s_cursor = -1;
static int s_view_offset;
static uint32_t s_last_draw_ms;
static uint32_t s_seen_serial;
static uint32_t s_last_tele_seq;

static const char *capture_names[4] = { "Iu", "Iv", "Iw", "Iq" };

static const char *channel_name(int ch)
{
    if (s_mode == 1 && ch >= 0 && ch < 4)
        return capture_names[ch];
    if (ch >= 0 && ch < SCOPE_CH)
        return s_chname[ch];
    return "";
}

static void build_channel_names(void)
{
    const char *m1 = fm_tr(FM_S_MOTOR1);
    const char *m2 = fm_tr(FM_S_MOTOR2);

    snprintf(s_chname[0], 40, "%s %s", m1, fm_tr(FM_S_SPEED));
    snprintf(s_chname[1], 40, "%s Iq", m1);
    snprintf(s_chname[2], 40, "%s Id", m1);
    snprintf(s_chname[3], 40, "%s Iu", m1);
    snprintf(s_chname[4], 40, "%s Iv", m1);
    snprintf(s_chname[5], 40, "%s Iw", m1);
    snprintf(s_chname[6], 40, "%s %s", m1, fm_tr(FM_S_POWER));
    snprintf(s_chname[7], 40, "%s %s", m2, fm_tr(FM_S_SPEED));
    snprintf(s_chname[8], 40, "%s Iq", m2);
    snprintf(s_chname[9], 40, "%s Id", m2);
    snprintf(s_chname[10], 40, "%s Iu", m2);
    snprintf(s_chname[11], 40, "%s Iv", m2);
    snprintf(s_chname[12], 40, "%s Iw", m2);
    snprintf(s_chname[13], 40, "%s %s", m2, fm_tr(FM_S_POWER));
    snprintf(s_chname[14], 40, "%s", fm_tr(FM_S_BUS_VOLT));
    snprintf(s_chname[15], 40, "%s", fm_tr(FM_S_TEMP));
}

static int mask_count(uint16_t mask)
{
    int i, n = 0;

    for (i = 0; i < SCOPE_CH; i++)
        if (mask & (1u << i))
            n++;
    return n;
}

static void sample_push(const fm_state_t *st)
{
    int idx;
    int ch;

    if (!st->tele_valid)
        return;

    if (s_count >= SCOPE_POINTS) {
        for (ch = 0; ch < SCOPE_CH; ch++)
            memmove(&s_hist[ch][0], &s_hist[ch][1], (SCOPE_POINTS - 1) * sizeof(int16_t));
        idx = SCOPE_POINTS - 1;
    } else {
        idx = s_count++;
    }

    s_hist[0][idx] = st->m[0].speed;
    s_hist[1][idx] = st->m[0].iq;
    s_hist[2][idx] = st->m[0].id;
    s_hist[3][idx] = st->m[0].i_u;
    s_hist[4][idx] = st->m[0].i_v;
    s_hist[5][idx] = st->m[0].i_w;
    s_hist[6][idx] = st->m[0].power_w10 / 10;
    s_hist[7][idx] = st->m[1].speed;
    s_hist[8][idx] = st->m[1].iq;
    s_hist[9][idx] = st->m[1].id;
    s_hist[10][idx] = st->m[1].i_u;
    s_hist[11][idx] = st->m[1].i_v;
    s_hist[12][idx] = st->m[1].i_w;
    s_hist[13][idx] = st->m[1].power_w10 / 10;
    s_hist[14][idx] = st->vbus_mv / 10;
    s_hist[15][idx] = st->temp_dc;
}

static int visible_count(void)
{
    if (s_mode == 1)
        return 4;
    return mask_count(s_mask);
}

static void compute_ranges(int points, int offset, int *visible)
{
    const lv_color_t *colors = fm_chart_colors();
    int n = 0;
    int ch;

    memset(&s_gdata, 0, sizeof(s_gdata));
    s_gdata.points = points;
    s_gdata.channels = SCOPE_CH;
    s_gdata.cursor = s_cursor;
    s_gdata.bg = fm_theme()->surface2;
    s_gdata.grid = fm_theme()->grid;

    for (ch = 0; ch < SCOPE_CH; ch++) {
        int32_t lo = 0, hi = 0;
        int i;
        bool vis;

        s_gdata.data[ch] = &s_hist[ch][offset];
        s_gdata.color[ch] = colors[ch % 8];

        if (s_mode == 1) {
            vis = (ch < 4);
        } else {
            if ((s_mask & (1u << ch)) == 0 || n >= SCOPE_MAX_LINES)
                vis = false;
            else
                vis = true;
        }
        s_gdata.visible[ch] = vis;
        if (vis && visible != NULL)
            visible[n++] = ch;

        if (!vis)
            continue;

        for (i = 0; i < points; i++) {
            int32_t v = s_hist[ch][offset + i];
            if (i == 0 || v < lo)
                lo = v;
            if (i == 0 || v > hi)
                hi = v;
        }
        if (hi == lo) {
            hi = lo + 1;
        }
        {
            int32_t pad = (hi - lo) / 10 + 1;
            s_gdata.min[ch] = lo - pad;
            s_gdata.max[ch] = hi + pad;
        }
    }
}

static void rebuild_legend(void)
{
    const fm_palette_t *p = fm_theme();
    const lv_color_t *colors = fm_chart_colors();
    int ch;
    int n = 0;

    if (s_legend == NULL)
        return;
    lv_obj_clean(s_legend);

    for (ch = 0; ch < SCOPE_CH; ch++) {
        bool vis;

        if (s_mode == 1)
            vis = (ch < 4);
        else
            vis = (s_mask & (1u << ch)) != 0;

        if (!vis)
            continue;
        if (n++ >= SCOPE_MAX_LINES + 2)
            break;

        {
            lv_obj_t *chip = lv_obj_create(s_legend);
            lv_obj_t *dot = lv_obj_create(chip);
            lv_obj_t *label;

            lv_obj_set_size(chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(chip, p->surface2, 0);
            lv_obj_set_style_bg_opa(chip, LV_OPA_60, 0);
            lv_obj_set_style_radius(chip, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(chip, 0, 0);
            lv_obj_set_style_pad_hor(chip, 7, 0);
            lv_obj_set_style_pad_ver(chip, 3, 0);
            lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(chip, 5, 0);
            lv_obj_remove_flag(chip, LV_OBJ_FLAG_SCROLLABLE);

            lv_obj_set_size(dot, 7, 7);
            lv_obj_set_style_bg_color(dot, colors[ch % 8], 0);
            lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(dot, 0, 0);
            lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);

            label = fm_label_create(chip, channel_name(ch), FM_FONT_TINY, p->text);
            lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
        }
    }
}

static void channels_changed(void);
static void scope_refresh_draw(void);

static void channel_toggle(lv_event_t *e)
{
    lv_obj_t *cb = lv_event_get_target(e);
    int ch = (int)(intptr_t)lv_obj_get_user_data(cb);

    if (lv_obj_has_state(cb, LV_STATE_CHECKED)) {
        if (mask_count(s_mask) >= SCOPE_MAX_LINES) {
            lv_obj_remove_state(cb, LV_STATE_CHECKED);
            fm_ui_toast_str(FM_S_CHANNELS);
            return;
        }
        s_mask |= (uint16_t)(1u << ch);
    } else {
        s_mask &= (uint16_t)~(1u << ch);
    }
    channels_changed();
}

static void channels_changed(void)
{
    fm_settings()->scope_mask = s_mask;
    fm_settings_mark_dirty();
    rebuild_legend();
    scope_refresh_draw();
}

static void channels_close_cb(void *user)
{
    lv_obj_t *overlay = (lv_obj_t *)user;

    if (overlay != NULL)
        lv_obj_delete(overlay);
}

static void channels_clicked(void *user)
{
    const fm_palette_t *p = fm_theme();
    int w = fm_ui_width();
    lv_obj_t *overlay = lv_obj_create(lv_layer_top());
    lv_obj_t *card;
    lv_obj_t *title;
    lv_obj_t *scroll;
    int i;

    (void)user;
    lv_obj_set_size(overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    card = lv_obj_create(overlay);
    fm_style_card(card);
    lv_obj_set_width(card, LV_MIN(w - 40, 460));
    lv_obj_set_height(card, LV_PCT(72));
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 8, 0);

    title = fm_label_create(card, fm_tr(FM_S_CHANNELS), FM_FONT_TITLE, p->text);
    lv_obj_set_width(title, LV_PCT(100));

    scroll = lv_obj_create(card);
    lv_obj_set_width(scroll, LV_PCT(100));
    lv_obj_set_flex_grow(scroll, 1);
    lv_obj_set_style_bg_opa(scroll, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(scroll, 0, 0);
    lv_obj_set_style_pad_all(scroll, 0, 0);
    lv_obj_set_flex_flow(scroll, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(scroll, 6, 0);
    lv_obj_set_scroll_dir(scroll, LV_DIR_VER);

    for (i = 0; i < SCOPE_CH; i++) {
        lv_obj_t *cb = lv_checkbox_create(scroll);
        lv_checkbox_set_text(cb, s_chname[i]);
        lv_obj_set_style_text_color(cb, p->text, 0);
        lv_obj_set_style_text_font(cb, fm_font(FM_FONT_SMALL), 0);
        lv_obj_set_style_bg_color(cb, p->surface2, 0);
        lv_obj_set_style_border_color(cb, p->accent, 0);
        lv_obj_set_user_data(cb, (void *)(intptr_t)i);
        if (s_mask & (1u << i))
            lv_obj_add_state(cb, LV_STATE_CHECKED);
        lv_obj_add_event_cb(cb, channel_toggle, LV_EVENT_VALUE_CHANGED, NULL);
    }

    fm_button_create(card, NULL, fm_tr(FM_S_CLOSE), true,
                     channels_close_cb, overlay);
}

/* ---------------------------------------------------------------- graph */
static void graph_touch(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *obj = lv_event_get_target(e);
    lv_area_t area;
    lv_point_t p;
    int idx;
    int points = s_gdata.points;

    if (points <= 1)
        return;

    lv_obj_get_coords(obj, &area);
    {
        lv_indev_t *indev = lv_indev_active();
        if (indev == NULL)
            return;
        lv_indev_get_point(indev, &p);
    }
    if (code == LV_EVENT_RELEASED && (p.x < area.x1 || p.x > area.x2)) {
        s_cursor = -1;
    } else {
        int left = area.x1 + 6;
        int right = area.x2 - 6;
        int x = p.x;

        if (x < left)
            x = left;
        if (x > right)
            x = right;
        idx = (x - left) * (points - 1) / (right - left);
        if (idx < 0)
            idx = 0;
        if (idx >= points)
            idx = points - 1;
        s_cursor = idx;
    }
    s_gdata.cursor = s_cursor;
    lv_obj_invalidate(obj);
}

static void scope_refresh_draw(void)
{
    int points;
    int visible[SCOPE_CH] = {0};
    int n, i;
    char buf[128];
    char one[48];

    if (s_graph == NULL)
        return;

    if (s_mode == 1) {
        points = s_count;
        s_view_offset = 0;
    } else {
        points = s_tb_points[s_tb];
        if (points > s_count)
            points = s_count;
        s_view_offset = s_count - points;
    }
    if (points < 2)
        points = 2;
    if (s_view_offset < 0)
        s_view_offset = 0;

    compute_ranges(points, s_view_offset, visible);
    n = visible_count();

    if (s_range_label != NULL) {
        buf[0] = '\0';
        for (i = 0; i < n && i < 3; i++) {
            int ch = visible[i];
            snprintf(one, sizeof(one), "%s%s %ld..%ld",
                     i ? "  " : "", channel_name(ch),
                     (long)s_gdata.min[ch], (long)s_gdata.max[ch]);
            strncat(buf, one, sizeof(buf) - strlen(buf) - 1);
        }
        fm_set_text(s_range_label, buf);
    }

    if (s_cursor >= 0 && s_cursor < points && s_cursor_label != NULL) {
        buf[0] = '\0';
        for (i = 0; i < n && i < 3; i++) {
            int ch = visible[i];
            snprintf(one, sizeof(one), "%s %d", channel_name(ch),
                     (int)s_hist[ch][s_view_offset + s_cursor]);
            strncat(buf, one, sizeof(buf) - strlen(buf) - 1);
            if (i + 1 < n && i < 2)
                strncat(buf, " | ", sizeof(buf) - strlen(buf) - 1);
        }
        fm_set_text(s_cursor_label, buf);
    } else if (s_cursor_label != NULL) {
        fm_set_text(s_cursor_label, "");
    }

    fm_graph_refresh(s_graph);
}

static void scope_mode_changed(int index, void *user)
{
    (void)user;
    s_mode = index;
    fm_settings()->scope_mode = (uint8_t)index;
    fm_settings_mark_dirty();

    if (s_capture_row != NULL) {
        if (s_mode == 1)
            lv_obj_remove_flag(s_capture_row, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_capture_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_tb_seg != NULL) {
        if (s_mode == 1)
            lv_obj_add_flag(s_tb_seg, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_remove_flag(s_tb_seg, LV_OBJ_FLAG_HIDDEN);
    }
    s_cursor = -1;
    s_count = 0;
    rebuild_legend();
    scope_refresh_draw();
}

static void timebase_changed(int index, void *user)
{
    (void)user;
    s_tb = index;
    scope_refresh_draw();
}

static void pause_clicked(void *user)
{
    (void)user;
    s_paused = !s_paused;
    if (s_pause_icon != NULL)
        fm_set_text(s_pause_icon, s_paused ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
}

static void clear_clicked(void *user)
{
    (void)user;
    s_count = 0;
    s_cursor = -1;
    s_gdata.cursor = -1;
    scope_refresh_draw();
}

static void capture_clicked(void *user)
{
    (void)user;
    s_capture_pending = true;
    s_capture_t0 = fm_now_ms();
    s_count = 0;
    s_cursor = -1;
    fm_client_capture(s_capture_motor, s_capture_points, s_capture_decim);
    if (s_capture_progress != NULL)
        fm_set_text(s_capture_progress, fm_tr(FM_S_CAPTURING));
}

static void capture_motor_changed(int index, void *user)
{
    (void)user;
    s_capture_motor = index;
}

static void capture_samples_changed(int index, void *user)
{
    static const int values[3] = { 64, 128, 256 };
    (void)user;
    s_capture_points = values[index];
}

static void capture_decim_changed(int index, void *user)
{
    static const int values[4] = { 1, 5, 10, 20 };
    (void)user;
    s_capture_decim = values[index];
}

static void load_capture(void)
{
    int total = fm_model_capture_total();
    int count = fm_model_capture_count();
    int i;
    int ch;

    if (total <= 0 || count <= 0)
        return;
    if (count > SCOPE_POINTS)
        count = SCOPE_POINTS;

    for (i = 0; i < count; i++) {
        fm_capture_sample_t smp;
        if (!fm_model_capture_sample(i, &smp))
            break;
        s_hist[0][i] = smp.ch[0];
        s_hist[1][i] = smp.ch[1];
        s_hist[2][i] = smp.ch[2];
        s_hist[3][i] = smp.ch[7];
        for (ch = 4; ch < SCOPE_CH; ch++)
            s_hist[ch][i] = 0;
    }
    s_count = count;
    s_capture_pending = false;
    if (s_capture_progress != NULL)
        fm_set_text(s_capture_progress, fm_tr(FM_S_DONE));
    scope_refresh_draw();
}

static lv_obj_t *scope_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *bar;
    lv_obj_t *row;
    lv_obj_t *seg;
    static const char *mode_labels[2];
    static const char *tb_labels[LIVE_TB_COUNT] = { "1 s", "2 s", "5 s", "10 s", "30 s" };
    static const char *motor_labels[2];
    static const char *sample_labels[3] = { "64", "128", "256" };
    static const char *decim_labels[4] = { "1", "5", "10", "20" };

    mode_labels[0] = fm_tr(FM_S_LIVE);
    mode_labels[1] = fm_tr(FM_S_CAPTURE);
    motor_labels[0] = fm_tr(FM_S_MOTOR1);
    motor_labels[1] = fm_tr(FM_S_MOTOR2);

    build_channel_names();
    s_mask = fm_settings()->scope_mask;
    if (s_mask == 0)
        s_mask = 0x0003;
    s_mode = fm_settings()->scope_mode;

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 6, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    bar = lv_obj_create(s_root);
    lv_obj_set_width(bar, LV_PCT(100));
    lv_obj_set_height(bar, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(bar, 5, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    row = lv_obj_create(bar);
    lv_obj_set_size(row, LV_PCT(100), 40);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    s_mode_seg = fm_seg_create(row, mode_labels, 2, s_mode, scope_mode_changed, NULL);
    lv_obj_set_flex_grow(s_mode_seg, 1);
    lv_obj_set_height(s_mode_seg, 40);

    s_pause_btn = fm_icon_button_create(row, LV_SYMBOL_PAUSE, 40, pause_clicked, NULL);
    s_pause_icon = lv_obj_get_child(s_pause_btn, 0);

    fm_icon_button_create(row, LV_SYMBOL_TRASH, 40, clear_clicked, NULL);
    fm_icon_button_create(row, LV_SYMBOL_SETTINGS, 40, channels_clicked, NULL);

    s_tb_seg = fm_seg_create(bar, tb_labels, LIVE_TB_COUNT, s_tb, timebase_changed, NULL);
    lv_obj_set_height(s_tb_seg, 34);

    s_capture_row = lv_obj_create(bar);
    lv_obj_set_size(s_capture_row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_capture_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_capture_row, 0, 0);
    lv_obj_set_style_pad_all(s_capture_row, 0, 0);
    lv_obj_set_flex_flow(s_capture_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(s_capture_row, 4, 0);
    lv_obj_remove_flag(s_capture_row, LV_OBJ_FLAG_SCROLLABLE);

    {
        lv_obj_t *mseg = fm_seg_create(s_capture_row, motor_labels, 2, 0,
                                       capture_motor_changed, NULL);
        lv_obj_set_width(mseg, 92);
        lv_obj_set_style_pad_all(mseg, 2, 0);

        seg = fm_seg_create(s_capture_row, sample_labels, 3, 2,
                            capture_samples_changed, NULL);
        lv_obj_set_width(seg, 92);
        lv_obj_set_style_pad_all(seg, 2, 0);

        seg = fm_seg_create(s_capture_row, decim_labels, 4, 2,
                            capture_decim_changed, NULL);
        lv_obj_set_flex_grow(seg, 1);
        lv_obj_set_style_pad_all(seg, 2, 0);

        s_capture_btn = fm_button_create(s_capture_row, LV_SYMBOL_DOWNLOAD,
                                         fm_tr(FM_S_CAPTURE_START), true,
                                         capture_clicked, NULL);
        lv_obj_set_height(s_capture_btn, 34);
        lv_obj_set_style_pad_hor(s_capture_btn, 8, 0);
    }

    if (s_mode == 0)
        lv_obj_add_flag(s_capture_row, LV_OBJ_FLAG_HIDDEN);

    s_graph = fm_graph_create(s_root, &s_gdata);
    lv_obj_set_width(s_graph, LV_PCT(100));
    lv_obj_set_flex_grow(s_graph, 1);
    lv_obj_add_flag(s_graph, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_graph, graph_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_graph, graph_touch, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s_graph, graph_touch, LV_EVENT_RELEASED, NULL);

    s_range_label = fm_label_create(s_root, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_range_label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(s_range_label, LV_PCT(100));

    s_cursor_label = fm_label_create(s_root, "", FM_FONT_TINY, p->accent);
    lv_obj_set_style_text_font(s_cursor_label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(s_cursor_label, LV_PCT(100));

    s_legend = lv_obj_create(s_root);
    lv_obj_set_width(s_legend, LV_PCT(100));
    lv_obj_set_height(s_legend, 62);
    lv_obj_set_style_bg_opa(s_legend, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_legend, 0, 0);
    lv_obj_set_style_pad_all(s_legend, 0, 0);
    lv_obj_set_flex_flow(s_legend, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(s_legend, 4, 0);
    lv_obj_set_style_pad_column(s_legend, 5, 0);
    lv_obj_remove_flag(s_legend, LV_OBJ_FLAG_SCROLLABLE);

    s_status_label = fm_label_create(s_root, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_status_label, fm_font(FM_FONT_TINY), 0);
    s_capture_progress = s_status_label;

    rebuild_legend();
    scope_mode_changed(s_mode, NULL);
    s_seen_serial = 0;
    return s_root;
}

static void scope_update(const fm_state_t *st)
{
    uint32_t now = fm_now_ms();
    uint32_t serial;

    if (s_root == NULL)
        return;

    if (s_mode == 0 && !s_paused && st->tele_seq != s_last_tele_seq) {
        s_last_tele_seq = st->tele_seq;
        sample_push(st);
    }

    if (s_capture_pending) {
        if (fm_model_capture_count() > 0 &&
            (fm_model_capture_ready() || (uint32_t)(now - s_capture_t0) > 1500u)) {
            load_capture();
        } else if ((uint32_t)(now - s_capture_t0) > 2500u) {
            s_capture_pending = false;
            if (s_capture_progress != NULL)
                fm_set_text(s_capture_progress, fm_tr(FM_S_FAILED));
            fm_ui_toast_str(FM_S_TOAST_CMD_FAILED);
        }
    }

    serial = fm_model_serial();
    if (serial != s_seen_serial || (s_mode == 0 && !s_paused)) {
        s_seen_serial = serial;
        if ((uint32_t)(now - s_last_draw_ms) > 90u) {
            s_last_draw_ms = now;
            scope_refresh_draw();
        }
    }

    if (s_status_label != NULL) {
        char buf[80];
        if (s_mode == 1 && s_capture_pending) {
            snprintf(buf, sizeof(buf), "%s %d / %d", fm_tr(FM_S_CAPTURING),
                     fm_model_capture_count(), fm_model_capture_total());
            fm_set_text(s_status_label, buf);
        }
    }
}

static void scope_enter(void)
{
    s_seen_serial = 0;
    s_last_draw_ms = 0;
}

static void scope_destroy(void)
{
    s_root = NULL;
    s_graph = NULL;
    s_range_label = NULL;
    s_cursor_label = NULL;
    s_status_label = NULL;
    s_capture_progress = NULL;
    s_legend = NULL;
    s_mode_seg = NULL;
    s_tb_seg = NULL;
    s_capture_row = NULL;
    s_pause_btn = NULL;
    s_pause_icon = NULL;
    s_capture_btn = NULL;
    s_cursor = -1;
}

const fm_page_desc_t fm_page_scope = {
    .icon = LV_SYMBOL_EDIT,
    .title = FM_S_TAB_SCOPE,
    .create = scope_create,
    .update = scope_update,
    .enter = scope_enter,
    .destroy = scope_destroy,
};
