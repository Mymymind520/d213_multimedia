/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Guided self test with a live motor cross section.
 */

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_motor_view.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_param_ids.h"
#include "fm_util.h"

enum {
    T_LINK = 0,
    T_BOARD,
    T_SENSE,
    T_ZERO,
    T_HOLD_P,
    T_HOLD_N,
    T_HOLD_Q,
    T_SPIN,
    T_FEEDBACK,
    T_SUMMARY,
    T_COUNT
};

enum {
    TS_PENDING = 0,
    TS_RUNNING,
    TS_PASS,
    TS_FAIL,
    TS_SKIP
};

typedef struct {
    int      status;
    uint32_t t0;
    char     detail[80];
} test_step_t;

static lv_obj_t *s_root;
static lv_obj_t *s_motor_seg;
static lv_obj_t *s_start_btn;
static lv_obj_t *s_abort_btn;
static lv_obj_t *s_view;
static lv_obj_t *s_progress;
static lv_obj_t *s_progress_label;
static lv_obj_t *s_result;
static lv_obj_t *s_log;
static lv_obj_t *s_speed_lbl;
static lv_obj_t *s_iq_lbl;
static lv_obj_t *s_hall_lbl;
static lv_obj_t *s_enc_lbl;
static lv_obj_t *s_angle_lbl;
static lv_obj_t *s_rows[T_COUNT];
static lv_obj_t *s_icons[T_COUNT];
static lv_obj_t *s_details[T_COUNT];
static test_step_t s_steps[T_COUNT];
static int s_state;             /* 0 idle, 1 running, 2 done, 3 aborted */
static int s_active = -1;
static int s_next_step;
static int s_motor;
static uint32_t s_advance_at;
static uint32_t s_peak_speed;
static int32_t s_peak_iq;
static int32_t s_base_enc;
static uint16_t s_base_hall;
static char s_log_buf[384];

static const fm_str_t s_step_names[T_COUNT] = {
    FM_S_TEST_LINK, FM_S_TEST_BOARD, FM_S_TEST_SENSE, FM_S_TEST_ZERO,
    FM_S_TEST_HOLD_P, FM_S_TEST_HOLD_N, FM_S_TEST_HOLD_Q, FM_S_TEST_SPIN,
    FM_S_TEST_FEEDBACK, FM_S_TEST_SUMMARY
};

static const char *step_icon(int status)
{
    switch (status) {
    case TS_RUNNING: return LV_SYMBOL_REFRESH;
    case TS_PASS:    return LV_SYMBOL_OK;
    case TS_FAIL:    return LV_SYMBOL_CLOSE;
    case TS_SKIP:    return LV_SYMBOL_RIGHT;
    default:         return LV_SYMBOL_MINUS;
    }
}

static lv_color_t step_color(int status)
{
    const fm_palette_t *p = fm_theme();

    switch (status) {
    case TS_RUNNING: return p->accent;
    case TS_PASS:    return p->success;
    case TS_FAIL:    return p->danger;
    case TS_SKIP:    return p->text_dim;
    default:         return p->text_dim;
    }
}

static void log_add(const char *fmt, ...)
{
    char line[128];
    char tmp[640];
    va_list ap;

    if (s_log == NULL)
        return;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    snprintf(tmp, sizeof(tmp), "%s\n%s", line, s_log_buf);
    strncpy(s_log_buf, tmp, sizeof(s_log_buf) - 1);
    s_log_buf[sizeof(s_log_buf) - 1] = '\0';

    /* keep the two most recent lines to stay compact */
    {
        int nl = 0;
        char *p = s_log_buf;
        while (*p && nl < 2) {
            if (*p == '\n')
                nl++;
            p++;
        }
        if (nl >= 2)
            *p = '\0';
    }
    fm_set_text(s_log, s_log_buf);
}

static void refresh_rows(void)
{
    int i;

    for (i = 0; i < T_COUNT; i++) {
        if (s_icons[i] != NULL) {
            fm_set_text(s_icons[i], step_icon(s_steps[i].status));
            lv_obj_set_style_text_color(s_icons[i], step_color(s_steps[i].status), 0);
        }
        if (s_details[i] != NULL)
            fm_set_text(s_details[i], s_steps[i].detail);
    }
}

static void set_progress(void)
{
    int done = 0;
    int i;
    int total = T_COUNT - 1;
    char buf[48];

    for (i = 0; i < T_COUNT - 1; i++)
        if (s_steps[i].status == TS_PASS || s_steps[i].status == TS_FAIL ||
            s_steps[i].status == TS_SKIP)
            done++;

    if (s_progress != NULL)
        lv_bar_set_value(s_progress, done * 100 / total, LV_ANIM_ON);
    if (s_progress_label != NULL) {
        snprintf(buf, sizeof(buf), "%d / %d", done, total);
        fm_set_text(s_progress_label, buf);
    }
}

static void enter_step(int index);

static void finish_test(void)
{
    int i;
    int pass = 0;
    bool ok;

    for (i = 0; i < T_COUNT - 1; i++)
        if (s_steps[i].status == TS_PASS)
            pass++;

    ok = (pass == T_COUNT - 1);
    s_state = ok ? 2 : 3;
    s_steps[T_SUMMARY].status = ok ? TS_PASS : TS_FAIL;
    snprintf(s_steps[T_SUMMARY].detail, sizeof(s_steps[T_SUMMARY].detail),
             "%d / %d", pass, T_COUNT - 1);

    if (s_result != NULL) {
        fm_set_text(s_result, fm_tr(ok ? FM_S_TEST_PASSED : FM_S_TEST_FAILED));
        lv_obj_set_style_text_color(s_result, ok ? fm_theme()->success : fm_theme()->danger, 0);
    }
    if (s_start_btn != NULL)
        lv_obj_remove_flag(s_start_btn, LV_OBJ_FLAG_HIDDEN);
    if (s_abort_btn != NULL)
        lv_obj_add_flag(s_abort_btn, LV_OBJ_FLAG_HIDDEN);

    refresh_rows();
    set_progress();
    log_add("%s", fm_tr(ok ? FM_S_TEST_PASSED : FM_S_TEST_FAILED));
    fm_ui_toast_str(FM_S_TOAST_TEST_DONE);
}

static void complete_step(int index, bool pass, const char *detail)
{
    s_steps[index].status = pass ? TS_PASS : TS_FAIL;
    if (detail != NULL)
        snprintf(s_steps[index].detail, sizeof(s_steps[index].detail), "%s", detail);
    log_add("%s: %s", fm_tr(s_step_names[index]), fm_tr(pass ? FM_S_PASS : FM_S_FAIL));
    s_active = -1;
    s_next_step = index + 1;
    s_advance_at = fm_now_ms() + 700;
    refresh_rows();
    set_progress();
}

static void enter_step(int index)
{
    fm_state_t st;

    if (index >= T_COUNT - 1) {
        finish_test();
        return;
    }

    s_active = index;
    s_steps[index].status = TS_RUNNING;
    s_steps[index].t0 = fm_now_ms();
    s_steps[index].detail[0] = '\0';
    log_add("> %s", fm_tr(s_step_names[index]));
    refresh_rows();

    fm_model_snapshot(&st);
    switch (index) {
    case T_HOLD_P:
        fm_client_hold(s_motor, 1000, 0, 0, 1500);
        break;
    case T_HOLD_N:
        fm_client_hold(s_motor, -1000, 0, 0, 1500);
        break;
    case T_HOLD_Q:
        fm_client_hold(s_motor, 0, 1000, 900, 1500);
        break;
    case T_SPIN:
        s_peak_speed = 0;
        s_peak_iq = 0;
        s_base_enc = st.fb[s_motor].enc_total;
        s_base_hall = st.fb[s_motor].hall_steps;
        {
            int32_t cur = fm_param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_OL_CUR), 1000);
            if (cur < 200)
                cur = 1000;
            fm_client_ol_test(s_motor, cur, 2000);
        }
        break;
    default:
        break;
    }
}

static int32_t abs32(int32_t v)
{
    return v < 0 ? -v : v;
}

static void selftest_tick(const fm_state_t *st)
{
    uint32_t now = fm_now_ms();
    uint32_t el;
    char buf[64];

    if (s_state != 1)
        return;

    if (s_advance_at != 0 && (int32_t)(now - s_advance_at) >= 0) {
        s_advance_at = 0;
        enter_step(s_next_step);
        if (s_active < 0)
            return;
    }

    if (s_active < 0)
        return;

    el = now - s_steps[s_active].t0;

    switch (s_active) {
    case T_LINK:
        if (el > 300) {
            if (st->connected)
                complete_step(T_LINK, true, fm_tr(FM_S_OK));
            else if (el > 1500)
                complete_step(T_LINK, false, fm_tr(FM_S_DISCONNECTED));
        }
        break;

    case T_BOARD:
        if (el > 300) {
            if (st->board_fault != 0) {
                fm_fault_name(st->board_fault, buf, sizeof(buf));
                complete_step(T_BOARD, false, buf);
            } else if (st->tele_valid) {
                snprintf(buf, sizeof(buf), "%ld.%ld V", (long)(st->vbus_mv / 1000),
                         (long)((st->vbus_mv % 1000) / 10));
                complete_step(T_BOARD, true, buf);
            } else if (el > 1500) {
                complete_step(T_BOARD, false, fm_tr(FM_S_NO_DATA));
            }
        }
        break;

    case T_SENSE:
        if (el > 300) {
            if (st->sense.valid && st->sense.present) {
                snprintf(buf, sizeof(buf), "AIN %ld/%ld/%ld/%ld mV",
                         (long)st->sense.pin_mv[0], (long)st->sense.pin_mv[1],
                         (long)st->sense.pin_mv[2], (long)st->sense.pin_mv[3]);
                complete_step(T_SENSE, true, buf);
            } else if (el > 1500) {
                complete_step(T_SENSE, false, fm_tr(FM_S_ABSENT));
            }
        }
        break;

    case T_ZERO:
        if (el > 500) {
            const fm_motor_tele_t *m = &st->m[s_motor];
            int32_t maxi = abs32(m->i_u);
            int32_t a;

            a = abs32(m->i_v);
            if (a > maxi)
                maxi = a;
            a = abs32(m->i_w);
            if (a > maxi)
                maxi = a;
            snprintf(buf, sizeof(buf), "|I| %ld mA", (long)maxi);
            if (maxi < 350)
                complete_step(T_ZERO, true, buf);
            else if (el > 1500)
                complete_step(T_ZERO, false, buf);
        }
        break;

    case T_HOLD_P:
    case T_HOLD_N:
    case T_HOLD_Q:
        if (el > 900) {
            const fm_motor_tele_t *m = &st->m[s_motor];
            int32_t target = (s_active == T_HOLD_Q) ? m->iq : m->id;
            int32_t expected = (s_active == T_HOLD_N) ? -1000 : 1000;
            int32_t err = target - expected;
            bool pass = (err < 450 && err > -450);

            snprintf(buf, sizeof(buf), "%s %ld mA (ref %ld)",
                     s_active == T_HOLD_Q ? "Iq" : "Id",
                     (long)target, (long)expected);
            complete_step(s_active, pass, buf);
        }
        break;

    case T_SPIN:
        if (st->m[s_motor].speed < 0) {
            uint32_t s = (uint32_t)(-st->m[s_motor].speed);
            if (s > s_peak_speed)
                s_peak_speed = s;
        } else if ((uint32_t)st->m[s_motor].speed > s_peak_speed) {
            s_peak_speed = (uint32_t)st->m[s_motor].speed;
        }
        if (st->m[s_motor].iq < 0) {
            if (-st->m[s_motor].iq > s_peak_iq)
                s_peak_iq = -st->m[s_motor].iq;
        } else if (st->m[s_motor].iq > s_peak_iq) {
            s_peak_iq = st->m[s_motor].iq;
        }
        if (el > 2600) {
            snprintf(buf, sizeof(buf), "%lu rpm, peak %ld mA",
                     (unsigned long)s_peak_speed, (long)s_peak_iq);
            complete_step(T_SPIN, s_peak_speed > 30, buf);
        }
        break;

    case T_FEEDBACK:
        if (el > 200) {
            int32_t denc = st->fb[s_motor].enc_total - s_base_enc;
            uint16_t dhall = (uint16_t)(st->fb[s_motor].hall_steps - s_base_hall);
            bool pass = (denc > 5 || denc < -5 || dhall > 0);
            snprintf(buf, sizeof(buf), "enc %ld, hall %u",
                     (long)denc, (unsigned)dhall);
            complete_step(T_FEEDBACK, pass, buf);
        }
        break;

    default:
        break;
    }
}

static void start_test(void)
{
    fm_state_t st;
    int i;

    fm_model_snapshot(&st);
    if (!st.connected) {
        fm_ui_toast_str(FM_S_TOAST_LOST);
        return;
    }
    if (st.m[s_motor].state != FM_ST_IDLE) {
        fm_ui_toast_str(FM_S_STOP_MOTORS_FIRST);
        return;
    }

    for (i = 0; i < T_COUNT; i++) {
        memset(&s_steps[i], 0, sizeof(s_steps[i]));
        s_steps[i].status = TS_PENDING;
    }
    s_log_buf[0] = '\0';
    fm_set_text(s_log, "");
    s_state = 1;
    s_active = -1;
    s_advance_at = 0;
    if (s_start_btn != NULL)
        lv_obj_add_flag(s_start_btn, LV_OBJ_FLAG_HIDDEN);
    if (s_abort_btn != NULL)
        lv_obj_remove_flag(s_abort_btn, LV_OBJ_FLAG_HIDDEN);
    if (s_result != NULL)
        fm_set_text(s_result, "");

    log_add("%s", fm_tr(FM_S_TEST_START));
    enter_step(0);
    refresh_rows();
    set_progress();
}

static void abort_test(void)
{
    if (s_state != 1)
        return;
    fm_client_stop(s_motor);
    if (s_active >= 0 && s_active < T_COUNT)
        s_steps[s_active].status = TS_SKIP;
    s_state = 3;
    s_active = -1;
    if (s_result != NULL) {
        fm_set_text(s_result, fm_tr(FM_S_TEST_ABORTED));
        lv_obj_set_style_text_color(s_result, fm_theme()->warn, 0);
    }
    if (s_start_btn != NULL)
        lv_obj_remove_flag(s_start_btn, LV_OBJ_FLAG_HIDDEN);
    if (s_abort_btn != NULL)
        lv_obj_add_flag(s_abort_btn, LV_OBJ_FLAG_HIDDEN);
    log_add("%s", fm_tr(FM_S_TEST_ABORTED));
    refresh_rows();
    set_progress();
}

static void start_clicked(void *user)
{
    (void)user;
    start_test();
}

static void abort_clicked(void *user)
{
    (void)user;
    abort_test();
}

static void motor_changed(int index, void *user)
{
    (void)user;
    if (s_state == 1)
        abort_test();
    s_motor = index;
}

static lv_obj_t *step_row_create(lv_obj_t *parent, int index)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_t *icon;
    lv_obj_t *box;
    lv_obj_t *name;
    lv_obj_t *detail;

    lv_obj_set_size(row, LV_PCT(100), 40);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    icon = fm_label_create(row, LV_SYMBOL_MINUS, FM_FONT_SMALL, p->text_dim);
    lv_obj_set_style_text_font(icon, fm_icon_font(17), 0);
    lv_obj_set_width(icon, 22);
    lv_obj_set_style_text_align(icon, LV_TEXT_ALIGN_CENTER, 0);

    box = lv_obj_create(row);
    lv_obj_set_flex_grow(box, 1);
    lv_obj_set_height(box, LV_PCT(100));
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    name = fm_label_create(box, fm_tr(s_step_names[index]), FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(name, fm_font(FM_FONT_SMALL), 0);
    detail = fm_label_create(box, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(detail, fm_font(FM_FONT_TINY), 0);

    s_rows[index] = row;
    s_icons[index] = icon;
    s_details[index] = detail;
    return row;
}

static lv_obj_t *selftest_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    int portrait = fm_ui_is_portrait();
    int w = fm_ui_width();
    int view_size;
    lv_obj_t *header;
    lv_obj_t *body;
    lv_obj_t *view_card;
    lv_obj_t *steps_card;
    lv_obj_t *row;
    lv_obj_t *list;
    static const char *motor_labels[2];
    int i;

    motor_labels[0] = fm_tr(FM_S_MOTOR1);
    motor_labels[1] = fm_tr(FM_S_MOTOR2);

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 6, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    header = lv_obj_create(s_root);
    lv_obj_set_size(header, LV_PCT(100), 44);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(header, 6, 0);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    s_motor_seg = fm_seg_create(header, motor_labels, 2, s_motor, motor_changed, NULL);
    lv_obj_set_width(s_motor_seg, 180);
    lv_obj_set_height(s_motor_seg, 40);

    s_start_btn = fm_button_create(header, LV_SYMBOL_PLAY, fm_tr(FM_S_TEST_START),
                                   true, start_clicked, NULL);
    lv_obj_set_height(s_start_btn, 40);
    s_abort_btn = fm_button_create(header, LV_SYMBOL_CLOSE, fm_tr(FM_S_TEST_ABORT),
                                   false, abort_clicked, NULL);
    lv_obj_set_height(s_abort_btn, 40);
    lv_obj_add_flag(s_abort_btn, LV_OBJ_FLAG_HIDDEN);

    s_result = fm_label_create(header, "", FM_FONT_SMALL, p->success);
    lv_obj_set_style_text_font(s_result, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_flex_grow(s_result, 1);
    lv_obj_set_style_text_align(s_result, LV_TEXT_ALIGN_RIGHT, 0);

    body = lv_obj_create(s_root);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_set_flex_flow(body, portrait ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(body, 6, 0);
    lv_obj_set_style_pad_row(body, 6, 0);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    view_size = portrait ? (w * 56 / 100) : (w * 30 / 100);
    if (view_size < 190)
        view_size = 190;
    if (view_size > 300)
        view_size = 300;

    view_card = lv_obj_create(body);
    if (portrait) {
        lv_obj_set_size(view_card, LV_PCT(100), view_size + 54);
    } else {
        lv_obj_set_width(view_card, LV_PCT(46));
        lv_obj_set_height(view_card, LV_PCT(100));
    }
    fm_style_card(view_card);
    lv_obj_set_flex_flow(view_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(view_card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(view_card, 4, 0);
    lv_obj_set_style_pad_row(view_card, 0, 0);

    s_view = fm_motor_view_create(view_card, view_size);

    {
        lv_obj_t *info = lv_obj_create(view_card);
        lv_obj_set_width(info, LV_PCT(100));
        lv_obj_set_flex_grow(info, 1);
        lv_obj_set_style_bg_opa(info, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(info, 0, 0);
        lv_obj_set_style_pad_all(info, 0, 0);
        lv_obj_set_flex_flow(info, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_flex_align(info, LV_FLEX_ALIGN_SPACE_EVENLY,
                              LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(info, LV_OBJ_FLAG_SCROLLABLE);

        s_speed_lbl = fm_label_create(info, "", FM_FONT_TINY, p->text);
        s_iq_lbl = fm_label_create(info, "", FM_FONT_TINY, p->text);
        s_hall_lbl = fm_label_create(info, "", FM_FONT_TINY, p->text);
        s_enc_lbl = fm_label_create(info, "", FM_FONT_TINY, p->text);
        s_angle_lbl = fm_label_create(info, "", FM_FONT_TINY, p->text);
        lv_obj_set_style_text_font(s_speed_lbl, fm_font(FM_FONT_TINY), 0);
        lv_obj_set_style_text_font(s_iq_lbl, fm_font(FM_FONT_TINY), 0);
        lv_obj_set_style_text_font(s_hall_lbl, fm_font(FM_FONT_TINY), 0);
        lv_obj_set_style_text_font(s_enc_lbl, fm_font(FM_FONT_TINY), 0);
        lv_obj_set_style_text_font(s_angle_lbl, fm_font(FM_FONT_TINY), 0);
    }

    steps_card = lv_obj_create(body);
    if (portrait) {
        lv_obj_set_width(steps_card, LV_PCT(100));
        lv_obj_set_flex_grow(steps_card, 1);
    } else {
        lv_obj_set_flex_grow(steps_card, 1);
        lv_obj_set_height(steps_card, LV_PCT(100));
    }
    fm_style_card(steps_card);
    lv_obj_set_flex_flow(steps_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(steps_card, 8, 0);
    lv_obj_set_style_pad_row(steps_card, 2, 0);

    row = lv_obj_create(steps_card);
    lv_obj_set_size(row, LV_PCT(100), 22);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    s_progress = lv_bar_create(row);
    lv_obj_set_size(s_progress, LV_PCT(76), 8);
    lv_obj_align(s_progress, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(s_progress, p->surface2, 0);
    lv_obj_set_style_bg_color(s_progress, p->accent, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_progress, LV_RADIUS_CIRCLE, 0);
    lv_bar_set_range(s_progress, 0, 100);
    lv_bar_set_value(s_progress, 0, LV_ANIM_OFF);

    s_progress_label = fm_label_create(row, "0 / 9", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_progress_label, fm_font(FM_FONT_TINY), 0);
    lv_obj_align(s_progress_label, LV_ALIGN_RIGHT_MID, 0, 0);

    list = lv_obj_create(steps_card);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);

    for (i = 0; i < T_COUNT; i++)
        step_row_create(list, i);

    s_log = fm_label_create(steps_card, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(s_log, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(s_log, LV_PCT(100));
    lv_label_set_long_mode(s_log, LV_LABEL_LONG_WRAP);

    refresh_rows();
    set_progress();
    return s_root;
}

static void selftest_update(const fm_state_t *st)
{
    char buf[80];

    if (s_root == NULL)
        return;

    if (st->tele_valid) {
        const fm_motor_tele_t *m = &st->m[s_motor];

        fm_motor_view_set(s_view, m, &st->fb[s_motor]);
        fm_motor_view_tick(s_view);

        snprintf(buf, sizeof(buf), "%s %ld", fm_tr(FM_S_SPEED), (long)m->speed);
        fm_set_text(s_speed_lbl, buf);
        snprintf(buf, sizeof(buf), "Iq %ld mA", (long)m->iq);
        fm_set_text(s_iq_lbl, buf);
        snprintf(buf, sizeof(buf), "%s %u", fm_tr(FM_S_HALL_SECTOR),
                 (unsigned)st->fb[s_motor].hall_sector);
        fm_set_text(s_hall_lbl, buf);
        snprintf(buf, sizeof(buf), "%s %ld", fm_tr(FM_S_ENCODER),
                 (long)st->fb[s_motor].enc_total);
        fm_set_text(s_enc_lbl, buf);
        snprintf(buf, sizeof(buf), "%s %ld", fm_tr(FM_S_ANGLE),
                 (long)((uint32_t)m->angle * 360u / 65536u));
        fm_set_text(s_angle_lbl, buf);
    }

    selftest_tick(st);
}

static void selftest_enter(void)
{
    if (s_state != 1 && s_root != NULL) {
        if (s_start_btn != NULL)
            lv_obj_remove_flag(s_start_btn, LV_OBJ_FLAG_HIDDEN);
        if (s_abort_btn != NULL)
            lv_obj_add_flag(s_abort_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

static void selftest_leave(void)
{
    if (s_state == 1)
        abort_test();
}

static void selftest_destroy(void)
{
    s_root = NULL;
    s_motor_seg = NULL;
    s_start_btn = NULL;
    s_abort_btn = NULL;
    s_view = NULL;
    s_progress = NULL;
    s_progress_label = NULL;
    s_result = NULL;
    s_log = NULL;
    s_speed_lbl = NULL;
    s_iq_lbl = NULL;
    s_hall_lbl = NULL;
    s_enc_lbl = NULL;
    s_angle_lbl = NULL;
    s_state = 0;
    s_active = -1;
    memset(s_steps, 0, sizeof(s_steps));
    s_log_buf[0] = '\0';
}

const fm_page_desc_t fm_page_selftest = {
    .icon = LV_SYMBOL_OK,
    .title = FM_S_TAB_TEST,
    .create = selftest_create,
    .update = selftest_update,
    .enter = selftest_enter,
    .leave = selftest_leave,
    .destroy = selftest_destroy,
};
