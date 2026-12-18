/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Dashboard: both motors at a glance plus the board rail.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_gauge.h"
#include "fm_link.h"
#include "fm_model.h"
#include "fm_param_ids.h"
#include "fm_util.h"

typedef struct {
    int        motor;
    lv_obj_t  *card;
    lv_obj_t  *gauge;
    lv_obj_t  *state_chip;
    lv_obj_t  *state_label;
    lv_obj_t  *fault_label;
    lv_obj_t  *target_val;
    lv_obj_t  *iq_val;
    lv_obj_t  *power_val;
    lv_obj_t  *angle_val;
    lv_obj_t  *start_btn;
    lv_obj_t  *stop_btn;
} dash_motor_t;

#define DASH_MOTOR_COUNT 2

static lv_obj_t *s_root;
static dash_motor_t s_m[DASH_MOTOR_COUNT];
static lv_obj_t *s_vbus;
static lv_obj_t *s_psu;
static lv_obj_t *s_temp;
static lv_obj_t *s_uptime;
static lv_obj_t *s_bus_state;

static lv_color_t state_color(int state)
{
    const fm_palette_t *p = fm_theme();

    switch (state) {
    case FM_ST_RUN:   return p->success;
    case FM_ST_FAULT: return p->danger;
    case FM_ST_ALIGN:
    case FM_ST_OLTEST:
    case FM_ST_HOLD:  return p->warn;
    default:          return p->text_dim;
    }
}

static void start_cb(void *user)
{
    int motor = (int)(intptr_t)user;

    fm_client_set_speed(motor, 1000);
    fm_client_start(motor);
}

static void stop_cb(void *user)
{
    int motor = (int)(intptr_t)user;

    fm_client_stop(motor);
}

static lv_obj_t *metric_create(lv_obj_t *parent, const char *title,
                               lv_obj_t **value_out)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_t *v;

    lv_obj_set_size(box, LV_PCT(48), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 0, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    fm_label_create(box, title, FM_FONT_TINY, p->text_dim);
    v = fm_label_create(box, "-", FM_FONT_TITLE, p->text);
    lv_obj_set_style_text_font(v, fm_font(FM_FONT_BODY), 0);
    *value_out = v;
    return box;
}

static lv_obj_t *motor_card_create(lv_obj_t *parent, int motor, int gauge_size)
{
    const fm_palette_t *p = fm_theme();
    dash_motor_t *d = &s_m[motor];
    lv_obj_t *card = fm_card_create(parent);
    lv_obj_t *header;
    lv_obj_t *body;
    lv_obj_t *left;
    lv_obj_t *right;
    lv_obj_t *row;
    char name[24];

    d->motor = motor;
    d->card = card;

    if (fm_ui_is_portrait())
        lv_obj_set_width(card, LV_PCT(100));
    else
        lv_obj_set_height(card, LV_PCT(100));
    lv_obj_set_flex_grow(card, 1);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 10, 0);
    lv_obj_set_style_pad_row(card, 4, 0);

    header = lv_obj_create(card);
    lv_obj_set_size(header, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    snprintf(name, sizeof(name), "%s", fm_tr(motor == 0 ? FM_S_MOTOR1 : FM_S_MOTOR2));
    {
        lv_obj_t *title = fm_label_create(header, name, FM_FONT_TITLE, p->text);
        lv_obj_set_style_text_font(title, fm_font(FM_FONT_BODY), 0);
        lv_obj_set_flex_grow(title, 1);
    }

    d->state_chip = fm_chip_create(header, "-", p->text_dim);
    d->state_label = lv_obj_get_child(d->state_chip, 0);
    lv_obj_set_style_text_font(d->state_label, fm_font(FM_FONT_TINY), 0);

    d->fault_label = fm_label_create(header, "", FM_FONT_TINY, p->danger);
    lv_obj_set_style_text_font(d->fault_label, fm_font(FM_FONT_TINY), 0);

    body = lv_obj_create(card);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(body, 6, 0);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    left = lv_obj_create(body);
    lv_obj_set_size(left, gauge_size, gauge_size);
    lv_obj_set_style_bg_opa(left, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(left, 0, 0);
    lv_obj_set_style_pad_all(left, 0, 0);
    lv_obj_remove_flag(left, LV_OBJ_FLAG_SCROLLABLE);
    d->gauge = fm_gauge_create(left, gauge_size);
    lv_obj_center(d->gauge);

    right = lv_obj_create(body);
    lv_obj_set_flex_grow(right, 1);
    lv_obj_set_height(right, LV_PCT(100));
    lv_obj_set_style_bg_opa(right, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right, 0, 0);
    lv_obj_set_style_pad_all(right, 0, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(right, 2, 0);
    lv_obj_remove_flag(right, LV_OBJ_FLAG_SCROLLABLE);

    metric_create(right, fm_tr(FM_S_SPEED_REF), &d->target_val);
    metric_create(right, "Iq", &d->iq_val);
    metric_create(right, fm_tr(FM_S_POWER), &d->power_val);
    metric_create(right, fm_tr(FM_S_ANGLE), &d->angle_val);

    row = lv_obj_create(card);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    d->start_btn = fm_button_create(row, LV_SYMBOL_PLAY, fm_tr(FM_S_START), true,
                                    start_cb, (void *)(intptr_t)motor);
    lv_obj_set_style_pad_hor(d->start_btn, 10, 0);
    lv_obj_set_height(d->start_btn, 32);

    d->stop_btn = fm_button_create(row, LV_SYMBOL_STOP, fm_tr(FM_S_STOP), false,
                                   stop_cb, (void *)(intptr_t)motor);
    lv_obj_set_style_pad_hor(d->stop_btn, 10, 0);
    lv_obj_set_height(d->stop_btn, 32);

    return card;
}

static lv_obj_t *system_tile_create(lv_obj_t *parent, const char *title,
                                    lv_obj_t **value)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *tile = lv_obj_create(parent);
    lv_obj_t *v;

    lv_obj_set_width(tile, LV_PCT(48));
    lv_obj_set_height(tile, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(tile, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tile, 0, 0);
    lv_obj_set_style_pad_all(tile, 2, 0);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

    fm_label_create(tile, title, FM_FONT_TINY, p->text_dim);
    v = fm_label_create(tile, "-", FM_FONT_BODY, p->text);
    lv_obj_set_style_text_font(v, fm_font(FM_FONT_BODY), 0);
    *value = v;
    return tile;
}

static lv_obj_t *dashboard_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    int portrait = fm_ui_is_portrait();
    int w = fm_ui_width();
    int gauge_size;
    lv_obj_t *cards;
    lv_obj_t *sys;
    lv_obj_t *sys_row;
    lv_obj_t *label;

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 8, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    cards = lv_obj_create(s_root);
    lv_obj_set_width(cards, LV_PCT(100));
    lv_obj_set_flex_grow(cards, 1);
    lv_obj_set_style_bg_opa(cards, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cards, 0, 0);
    lv_obj_set_style_pad_all(cards, 0, 0);
    lv_obj_set_flex_flow(cards, portrait ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(cards, 8, 0);
    lv_obj_set_style_pad_row(cards, 8, 0);
    lv_obj_remove_flag(cards, LV_OBJ_FLAG_SCROLLABLE);

    gauge_size = portrait ? (w * 34 / 100) : (w * 20 / 100);
    if (gauge_size < 120)
        gauge_size = 120;
    if (gauge_size > 200)
        gauge_size = 200;

    motor_card_create(cards, 0, gauge_size);
    motor_card_create(cards, 1, gauge_size);

    sys = lv_obj_create(s_root);
    lv_obj_set_width(sys, LV_PCT(100));
    lv_obj_set_height(sys, portrait ? 124 : 108);
    fm_style_card(sys);
    lv_obj_set_flex_flow(sys, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(sys, 8, 0);
    lv_obj_set_style_pad_row(sys, 2, 0);

    {
        lv_obj_t *head = lv_obj_create(sys);
        lv_obj_set_size(head, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(head, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(head, 0, 0);
        lv_obj_set_style_pad_all(head, 0, 0);
        lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN,
                              LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(head, LV_OBJ_FLAG_SCROLLABLE);

        label = fm_label_create(head, fm_tr(FM_S_SYSTEM), FM_FONT_SMALL, p->text_dim);
        lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
        s_bus_state = fm_label_create(head, "", FM_FONT_TINY, p->text_dim);
        lv_obj_set_style_text_font(s_bus_state, fm_font(FM_FONT_TINY), 0);
    }

    sys_row = lv_obj_create(sys);
    lv_obj_set_width(sys_row, LV_PCT(100));
    lv_obj_set_flex_grow(sys_row, 1);
    lv_obj_set_style_bg_opa(sys_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sys_row, 0, 0);
    lv_obj_set_style_pad_all(sys_row, 0, 0);
    lv_obj_set_flex_flow(sys_row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(sys_row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_remove_flag(sys_row, LV_OBJ_FLAG_SCROLLABLE);

    system_tile_create(sys_row, fm_tr(FM_S_BUS_VOLT), &s_vbus);
    system_tile_create(sys_row, fm_tr(FM_S_SUPPLY), &s_psu);
    system_tile_create(sys_row, fm_tr(FM_S_TEMP), &s_temp);
    system_tile_create(sys_row, fm_tr(FM_S_UPTIME), &s_uptime);

    return s_root;
}

static void set_chip(lv_obj_t *chip, lv_obj_t *label, const char *text, lv_color_t color)
{
    fm_set_text(label, text);
    lv_obj_set_style_bg_color(chip, color, 0);
    lv_obj_set_style_border_color(chip, color, 0);
}

static void dashboard_update(const fm_state_t *st)
{
    const fm_palette_t *p = fm_theme();
    int i;

    if (s_root == NULL)
        return;

    for (i = 0; i < DASH_MOTOR_COUNT; i++) {
        dash_motor_t *d = &s_m[i];
        const fm_motor_tele_t *m = &st->m[i];
        fm_param_t prm;
        int32_t max_rpm = 3000;
        char buf[40];
        char fault[48];

        if (fm_model_param_get_id(FM_PID_M(i, FM_MOTOR_PID_OFF_SPD_MAX), &prm))
            max_rpm = prm.value;
        if (max_rpm < 100)
            max_rpm = 3000;

        fm_gauge_set(d->gauge, m->speed, max_rpm, m->speed_ref, m->speed < 0);
        fm_gauge_tick(d->gauge);

        set_chip(d->state_chip, d->state_label, fm_state_name(m->state),
                 state_color(m->state));

        if (m->fault != 0) {
            fm_fault_name(m->fault, fault, sizeof(fault));
            fm_set_text(d->fault_label, fault);
        } else {
            fm_set_text(d->fault_label, "");
        }

        snprintf(buf, sizeof(buf), "%ld", (long)m->speed_ref);
        fm_set_text(d->target_val, buf);

        snprintf(buf, sizeof(buf), "%ld mA", (long)m->iq);
        fm_set_text(d->iq_val, buf);

        snprintf(buf, sizeof(buf), "%ld.%ld W", (long)(m->power_w10 / 10),
                 (long)(m->power_w10 < 0 ? -(m->power_w10 % 10) : (m->power_w10 % 10)));
        fm_set_text(d->power_val, buf);

        snprintf(buf, sizeof(buf), "%ld\xC2\xB0", (long)((uint32_t)m->angle * 360u / 65536u));
        fm_set_text(d->angle_val, buf);

        (void)p;
    }

    if (st->tele_valid) {
        char buf[32];

        snprintf(buf, sizeof(buf), "%ld.%02ld V", (long)(st->vbus_mv / 1000),
                 (long)((st->vbus_mv % 1000) / 10));
        fm_set_text(s_vbus, buf);

        snprintf(buf, sizeof(buf), "%ld.%02ld V", (long)(st->vpsu_mv / 1000),
                 (long)((st->vpsu_mv % 1000) / 10));
        fm_set_text(s_psu, buf);

        snprintf(buf, sizeof(buf), "%ld.%ld\xC2\xB0" "C", (long)(st->temp_dc / 10),
                 (long)(st->temp_dc < 0 ? -(st->temp_dc % 10) : (st->temp_dc % 10)));
        fm_set_text(s_temp, buf);

        snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu",
                 (unsigned long)(st->uptime_s / 3600),
                 (unsigned long)((st->uptime_s / 60) % 60),
                 (unsigned long)(st->uptime_s % 60));
        fm_set_text(s_uptime, buf);

        if (st->board_fault != 0) {
            fm_set_text(s_bus_state, fm_tr(FM_S_BOARD_FAULT));
            lv_obj_set_style_text_color(s_bus_state, p->danger, 0);
        } else if (st->sense.valid && !st->sense.present) {
            fm_set_text(s_bus_state, fm_tr(FM_S_ABSENT));
            lv_obj_set_style_text_color(s_bus_state, p->warn, 0);
        } else {
            fm_set_text(s_bus_state, fm_tr(FM_S_READY));
            lv_obj_set_style_text_color(s_bus_state, p->success, 0);
        }
    } else {
        fm_set_text(s_vbus, "--");
        fm_set_text(s_psu, "--");
        fm_set_text(s_temp, "--");
        fm_set_text(s_uptime, "--");
        fm_set_text(s_bus_state, fm_tr(FM_S_NO_DATA));
        lv_obj_set_style_text_color(s_bus_state, p->text_dim, 0);
    }
}

static void dashboard_destroy(void)
{
    s_root = NULL;
    memset(s_m, 0, sizeof(s_m));
    s_vbus = s_psu = s_temp = s_uptime = s_bus_state = NULL;
}

const fm_page_desc_t fm_page_dashboard = {
    .icon = LV_SYMBOL_HOME,
    .title = FM_S_TAB_DASH,
    .create = dashboard_create,
    .update = dashboard_update,
    .destroy = dashboard_destroy,
};
