/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Motor control: mode, targets, run/stop and position handling.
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
#include "fm_param_ids.h"
#include "fm_util.h"
#include "fm_settings.h"

static lv_obj_t *s_root;
static lv_obj_t *s_motor_seg;
static lv_obj_t *s_state_chip;
static lv_obj_t *s_state_label;
static lv_obj_t *s_fault_label;
static lv_obj_t *s_speed_val;
static lv_obj_t *s_iq_val;
static lv_obj_t *s_pos_val;
static lv_obj_t *s_power_val;
static lv_obj_t *s_mode_dd;
static lv_obj_t *s_mode_desc;
static lv_obj_t *s_speed_row;
static lv_obj_t *s_torque_row;
static lv_obj_t *s_pos_row;
static lv_obj_t *s_src_row;
static lv_obj_t *s_speed_slider;
static lv_obj_t *s_torque_slider;
static lv_obj_t *s_speed_slabel;
static lv_obj_t *s_torque_slabel;
static lv_obj_t *s_pos_target_label;
static lv_obj_t *s_dir_seg;
static lv_obj_t *s_src_seg;
static lv_obj_t *s_start_btn;
static lv_obj_t *s_stop_btn;
static lv_obj_t *s_clear_btn;
static lv_obj_t *s_param_btn;

static int s_motor;
static int s_mode = FM_MODE_SPEED;
static int s_src = FM_POS_HALL;
static int s_dir = 1;
static int32_t s_pos_target;
static int32_t s_last_spd_max = -1;
static int32_t s_last_i_limit = -1;
static bool s_dragging;
static bool s_updating;

static void control_sync(const fm_state_t *st);
static void update_mode_desc(void);

static void control_read_params(void)
{
    s_mode = (int)fm_param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_CTRL_MODE), FM_MODE_SPEED);
    if (s_mode < 0 || s_mode >= FM_MODE_COUNT)
        s_mode = FM_MODE_SPEED;
    s_src = (int)fm_param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_POS_SRC), FM_POS_HALL);
    s_dir = (int)fm_param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_DIR), 1);
    if (s_mode_dd != NULL) {
        s_updating = true;
        lv_dropdown_set_selected(s_mode_dd, (uint32_t)s_mode);
        s_updating = false;
    }
    update_mode_desc();
}

static int32_t param_value(uint16_t id, int32_t fallback)
{
    return fm_param_value(id, fallback);
}

static void update_mode_desc(void)
{
    static const fm_str_t desc[FM_MODE_COUNT] = {
        FM_S_MODE_DESC_IF, FM_S_MODE_DESC_VF, FM_S_MODE_DESC_COAST,
        FM_S_MODE_DESC_DQ, FM_S_MODE_DESC_CURRENT, FM_S_MODE_DESC_SPEED,
        FM_S_MODE_DESC_POSITION
    };

    if (s_mode_desc == NULL)
        return;
    if (s_mode >= 0 && s_mode < FM_MODE_COUNT)
        fm_set_text(s_mode_desc, fm_tr(desc[s_mode]));
}

static void set_param_checked(uint16_t id, int32_t value)
{
    int idx = fm_param_index_of_id(id);

    if (idx >= 0)
        fm_param_apply(idx, id, value);
    else
        fm_client_set_param(id, value);
}

static void motor_changed(int index, void *user)
{
    (void)user;
    s_motor = index;
    control_read_params();
    if (s_src_seg != NULL)
        fm_seg_set_active(s_src_seg, s_src);
    if (s_dir_seg != NULL)
        fm_seg_set_active(s_dir_seg, s_dir < 0 ? 1 : 0);
    s_pos_target = 0;
    control_sync(NULL);
}

static void src_changed(int index, void *user)
{
    (void)user;
    s_src = index;
    set_param_checked(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_POS_SRC), index);
}

static void mode_changed(lv_event_t *e)
{
    uint32_t sel;

    if (s_updating)
        return;
    sel = lv_dropdown_get_selected(s_mode_dd);
    s_mode = (int)sel;
    set_param_checked(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_CTRL_MODE), s_mode);
    update_mode_desc();
    control_sync(NULL);
}

static void dir_changed(int index, void *user)
{
    (void)user;
    s_dir = (index == 0) ? 1 : -1;
    set_param_checked(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_DIR), s_dir);
}

static void speed_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int32_t v = lv_slider_get_value(s_speed_slider);
    char buf[32];

    snprintf(buf, sizeof(buf), "%ld rpm", (long)v);
    fm_set_text(s_speed_slabel, buf);

    if (code == LV_EVENT_RELEASED) {
        s_dragging = false;
        fm_client_set_speed(s_motor, v);
    } else if (code == LV_EVENT_PRESSED) {
        s_dragging = true;
    }
}

static void torque_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int32_t v = lv_slider_get_value(s_torque_slider);
    char buf[32];

    snprintf(buf, sizeof(buf), "%ld mA", (long)v);
    fm_set_text(s_torque_slabel, buf);

    if (code == LV_EVENT_RELEASED) {
        s_dragging = false;
        fm_client_set_torque(s_motor, v);
    } else if (code == LV_EVENT_PRESSED) {
        s_dragging = true;
    }
}

static void start_cb(void *user)
{
    (void)user;
    fm_client_start(s_motor);
}

static void stop_cb(void *user)
{
    (void)user;
    fm_client_stop(s_motor);
}

static void clear_cb(void *user)
{
    (void)user;
    fm_client_clear_fault(s_motor);
}

static void hold_cb(void *user)
{
    (void)user;
    fm_client_set_position(s_motor, s_pos_target);
}

static void pos_step(int delta)
{
    s_pos_target += delta;
    if (s_pos_target < 0)
        s_pos_target = 0;
    if (s_pos_target > 2000000)
        s_pos_target = 2000000;
    if (s_pos_target_label != NULL) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%ld", (long)s_pos_target);
        fm_set_text(s_pos_target_label, buf);
    }
}

static void pos_minus_cb(void *user)
{
    (void)user;
    pos_step(-100);
}

static void pos_plus_cb(void *user)
{
    (void)user;
    pos_step(100);
}

static void hold_here_cb(void *user)
{
    fm_state_t st;

    (void)user;
    fm_model_snapshot(&st);
    s_pos_target = st.fb[s_motor].enc_total;
    if (s_pos_target_label != NULL) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%ld", (long)s_pos_target);
        fm_set_text(s_pos_target_label, buf);
    }
    fm_client_set_position(s_motor, s_pos_target);
}

static void params_jump_cb(void *user)
{
    (void)user;
    fm_ui_go_page(FM_PAGE_PARAMS);
}

static void sync_visibility(void)
{
    bool speed = (s_mode == FM_MODE_SPEED);
    bool torque = (s_mode == FM_MODE_CURRENT);
    bool pos = (s_mode == FM_MODE_POSITION);
    bool src = (s_mode >= FM_MODE_CURRENT);
    bool open = (s_mode <= FM_MODE_DQ);

    if (s_speed_row != NULL) {
        if (speed)
            lv_obj_remove_flag(s_speed_row, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_speed_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_torque_row != NULL) {
        if (torque)
            lv_obj_remove_flag(s_torque_row, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_torque_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_pos_row != NULL) {
        if (pos)
            lv_obj_remove_flag(s_pos_row, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_pos_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_src_row != NULL) {
        if (src)
            lv_obj_remove_flag(s_src_row, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_src_row, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_param_btn != NULL) {
        if (open)
            lv_obj_remove_flag(s_param_btn, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_param_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

static void sync_ranges(void)
{
    int32_t spd_max = param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_SPD_MAX), 3000);
    int32_t i_limit = param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_I_LIMIT), 8000);

    if (spd_max < 100)
        spd_max = 3000;
    if (i_limit < 100)
        i_limit = 8000;

    if (s_speed_slider != NULL && !s_dragging && s_last_spd_max != spd_max) {
        lv_slider_set_range(s_speed_slider, 0, spd_max);
        s_last_spd_max = spd_max;
    }
    if (s_torque_slider != NULL && !s_dragging && s_last_i_limit != i_limit) {
        lv_slider_set_range(s_torque_slider, -i_limit, i_limit);
        s_last_i_limit = i_limit;
    }
}

static void control_sync(const fm_state_t *st)
{
    char buf[48];
    fm_state_t local;

    if (s_root == NULL)
        return;
    if (st == NULL) {
        fm_model_snapshot(&local);
        st = &local;
    }

    s_updating = true;

    update_mode_desc();
    sync_visibility();
    sync_ranges();

    if (s_state_label != NULL) {
        const fm_motor_tele_t *m = &st->m[s_motor];
        const fm_palette_t *pal = fm_theme();
        lv_color_t color = pal->text_dim;

        if (m->state == FM_ST_RUN)
            color = pal->success;
        else if (m->state == FM_ST_FAULT)
            color = pal->danger;
        else if (m->state != FM_ST_IDLE)
            color = pal->warn;

        fm_set_text(s_state_label, fm_state_name(m->state));
        lv_obj_set_style_bg_color(s_state_chip, color, 0);
        lv_obj_set_style_border_color(s_state_chip, color, 0);

        if (m->fault != 0) {
            fm_fault_name(m->fault, buf, sizeof(buf));
            fm_set_text(s_fault_label, buf);
        } else {
            fm_set_text(s_fault_label, "");
        }

        snprintf(buf, sizeof(buf), "%ld", (long)m->speed);
        fm_set_text(s_speed_val, buf);

        snprintf(buf, sizeof(buf), "%ld", (long)m->iq);
        fm_set_text(s_iq_val, buf);

        snprintf(buf, sizeof(buf), "%ld.%ld", (long)(m->power_w10 / 10),
                 (long)(m->power_w10 < 0 ? -(m->power_w10 % 10) : (m->power_w10 % 10)));
        fm_set_text(s_power_val, buf);

        snprintf(buf, sizeof(buf), "%ld", (long)st->fb[s_motor].enc_total);
        fm_set_text(s_pos_val, buf);

        if (!s_dragging && s_speed_slider != NULL && s_mode == FM_MODE_SPEED) {
            int32_t v = m->speed_ref;
            int32_t maxv = lv_slider_get_max_value(s_speed_slider);
            if (v < 0)
                v = -v;
            if (v > maxv)
                v = maxv;
            if (lv_slider_get_value(s_speed_slider) != v) {
                lv_slider_set_value(s_speed_slider, v, LV_ANIM_OFF);
                snprintf(buf, sizeof(buf), "%ld rpm", (long)v);
                fm_set_text(s_speed_slabel, buf);
            }
        }
        if (!s_dragging && s_torque_slider != NULL && s_mode == FM_MODE_CURRENT) {
            int32_t v = m->iq_ref;
            int32_t minv = lv_slider_get_min_value(s_torque_slider);
            int32_t maxv = lv_slider_get_max_value(s_torque_slider);
            if (v < minv)
                v = minv;
            if (v > maxv)
                v = maxv;
            if (lv_slider_get_value(s_torque_slider) != v) {
                lv_slider_set_value(s_torque_slider, v, LV_ANIM_OFF);
                snprintf(buf, sizeof(buf), "%ld mA", (long)v);
                fm_set_text(s_torque_slabel, buf);
            }
        }
    }

    if (s_pos_target == 0)
        s_pos_target = st->fb[s_motor].enc_total;
    if (s_pos_target_label != NULL && s_pos_target != 0) {
        snprintf(buf, sizeof(buf), "%ld", (long)s_pos_target);
        fm_set_text(s_pos_target_label, buf);
    }

    if (s_dir_seg != NULL)
        fm_seg_set_active(s_dir_seg, s_dir < 0 ? 1 : 0);
    if (s_src_seg != NULL && s_src >= 0 && s_src < 3)
        fm_seg_set_active(s_src_seg, s_src);

    s_updating = false;
}

static lv_obj_t *status_metric(lv_obj_t *parent, const char *title,
                               lv_obj_t **value, const char *unit)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_t *t;
    lv_obj_t *v;
    lv_obj_t *u;

    lv_obj_set_size(box, LV_PCT(48), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    t = fm_label_create(box, title, FM_FONT_TINY, p->text_dim);
    v = fm_label_create(box, "-", FM_FONT_TITLE, p->text);
    lv_obj_set_style_text_font(v, fm_font(FM_FONT_TITLE), 0);
    u = fm_label_create(box, unit, FM_FONT_TINY, p->text_dim);
    (void)t;
    (void)u;
    *value = v;
    return box;
}

static lv_obj_t *slider_row(lv_obj_t *parent, const char *title,
                            lv_obj_t **slider, lv_obj_t **value_label)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_t *row;
    lv_obj_t *t;
    lv_obj_t *v;

    lv_obj_set_width(box, LV_PCT(100));
    lv_obj_set_height(box, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    row = lv_obj_create(box);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    t = fm_label_create(row, title, FM_FONT_SMALL, p->text_dim);
    v = fm_label_create(row, "-", FM_FONT_SMALL, p->accent);
    (void)t;
    *value_label = v;

    *slider = lv_slider_create(box);
    lv_obj_set_width(*slider, LV_PCT(100));
    lv_obj_set_height(*slider, 10);
    lv_obj_set_style_bg_color(*slider, p->accent, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(*slider, p->surface2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(*slider, p->accent, LV_PART_KNOB);
    lv_obj_set_style_pad_all(*slider, 0, LV_PART_KNOB);
    lv_obj_set_style_radius(*slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);

    return box;
}

static lv_obj_t *control_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    static const char *motor_labels[2];
    static const char *dir_labels[2];
    lv_obj_t *top;
    lv_obj_t *status;
    lv_obj_t *mode_row;
    lv_obj_t *target;
    lv_obj_t *actions;
    lv_obj_t *row;
    char options[512];
    int32_t values[8];
    int current = 0;
    int n;

    motor_labels[0] = fm_tr(FM_S_MOTOR1);
    motor_labels[1] = fm_tr(FM_S_MOTOR2);
    dir_labels[0] = fm_tr(FM_S_CW);
    dir_labels[1] = fm_tr(FM_S_CCW);

    s_last_spd_max = -1;
    s_last_i_limit = -1;

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_root, 8, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    top = lv_obj_create(s_root);
    lv_obj_set_size(top, LV_PCT(100), 40);
    lv_obj_set_style_bg_opa(top, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top, 0, 0);
    lv_obj_set_style_pad_all(top, 0, 0);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(top, 8, 0);
    lv_obj_remove_flag(top, LV_OBJ_FLAG_SCROLLABLE);

    s_motor_seg = fm_seg_create(top, motor_labels, 2, s_motor, motor_changed, NULL);
    lv_obj_set_flex_grow(s_motor_seg, 1);
    lv_obj_set_height(s_motor_seg, 40);

    s_state_chip = fm_chip_create(top, "-", p->text_dim);
    s_state_label = lv_obj_get_child(s_state_chip, 0);
    lv_obj_set_style_text_font(s_state_label, fm_font(FM_FONT_TINY), 0);

    status = lv_obj_create(s_root);
    lv_obj_set_size(status, LV_PCT(100), 132);
    fm_style_card(status);
    lv_obj_set_flex_flow(status, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(status, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(status, 8, 0);

    status_metric(status, fm_tr(FM_S_SPEED), &s_speed_val, "rpm");
    status_metric(status, "Iq", &s_iq_val, "mA");
    status_metric(status, fm_tr(FM_S_POWER), &s_power_val, "W");
    status_metric(status, fm_tr(FM_S_ENCODER), &s_pos_val, "cnt");

    s_fault_label = fm_label_create(status, "", FM_FONT_TINY, p->danger);
    lv_obj_set_width(s_fault_label, LV_PCT(100));

    mode_row = lv_obj_create(s_root);
    lv_obj_set_size(mode_row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(mode_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(mode_row, 0, 0);
    lv_obj_set_style_pad_all(mode_row, 0, 0);
    lv_obj_set_flex_flow(mode_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(mode_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(mode_row, 8, 0);
    lv_obj_remove_flag(mode_row, LV_OBJ_FLAG_SCROLLABLE);

    {
        lv_obj_t *label = fm_label_create(mode_row, fm_tr(FM_S_MODE), FM_FONT_SMALL,
                                          p->text_dim);
        lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    }

    s_mode_dd = lv_dropdown_create(mode_row);
    n = fm_param_enum_build(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_CTRL_MODE),
                            options, sizeof(options), values, 8, &current);
    (void)n;
    lv_dropdown_set_options(s_mode_dd, options);
    lv_dropdown_set_selected(s_mode_dd, (uint32_t)current);
    lv_obj_set_flex_grow(s_mode_dd, 1);
    lv_obj_set_height(s_mode_dd, 38);
    lv_obj_set_style_bg_color(s_mode_dd, p->surface2, 0);
    lv_obj_set_style_text_color(s_mode_dd, p->text, 0);
    lv_obj_set_style_text_font(s_mode_dd, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_style_border_color(s_mode_dd, p->border, 0);
    lv_obj_set_style_radius(s_mode_dd, 10, 0);
    lv_obj_add_event_cb(s_mode_dd, mode_changed, LV_EVENT_VALUE_CHANGED, NULL);

    target = lv_obj_create(s_root);
    lv_obj_set_width(target, LV_PCT(100));
    lv_obj_set_flex_grow(target, 1);
    fm_style_card(target);
    lv_obj_set_flex_flow(target, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(target, 10, 0);
    lv_obj_set_style_pad_row(target, 6, 0);

    s_mode_desc = fm_label_create(target, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_width(s_mode_desc, LV_PCT(100));
    lv_label_set_long_mode(s_mode_desc, LV_LABEL_LONG_WRAP);

    s_speed_row = slider_row(target, fm_tr(FM_S_SET_SPEED), &s_speed_slider,
                             &s_speed_slabel);
    lv_obj_add_event_cb(s_speed_slider, speed_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_speed_slider, speed_event, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(s_speed_slider, speed_event, LV_EVENT_VALUE_CHANGED, NULL);

    s_torque_row = slider_row(target, fm_tr(FM_S_SET_TORQUE), &s_torque_slider,
                              &s_torque_slabel);
    lv_obj_add_event_cb(s_torque_slider, torque_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_torque_slider, torque_event, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(s_torque_slider, torque_event, LV_EVENT_VALUE_CHANGED, NULL);

    s_src_row = lv_obj_create(target);
    lv_obj_set_width(s_src_row, LV_PCT(100));
    lv_obj_set_height(s_src_row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_src_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_src_row, 0, 0);
    lv_obj_set_style_pad_all(s_src_row, 0, 0);
    lv_obj_set_flex_flow(s_src_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_src_row, 4, 0);
    lv_obj_remove_flag(s_src_row, LV_OBJ_FLAG_SCROLLABLE);
    {
        static const char *src_labels[3];
        src_labels[0] = fm_tr(FM_S_POS_OPEN);
        src_labels[1] = fm_tr(FM_S_POS_HALL);
        src_labels[2] = fm_tr(FM_S_POS_ENCODER);
        {
            lv_obj_t *label = fm_label_create(s_src_row, fm_tr(FM_S_POS_SRC),
                                              FM_FONT_TINY, p->text_dim);
            lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
        }
        {
            lv_obj_t *seg = fm_seg_create(s_src_row, src_labels, 3,
                                          param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_POS_SRC), 1),
                                          src_changed, NULL);
            lv_obj_set_height(seg, 34);
            s_src_seg = seg;
        }
    }

    s_pos_row = lv_obj_create(target);
    lv_obj_set_width(s_pos_row, LV_PCT(100));
    lv_obj_set_height(s_pos_row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(s_pos_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_pos_row, 0, 0);
    lv_obj_set_style_pad_all(s_pos_row, 0, 0);
    lv_obj_set_flex_flow(s_pos_row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s_pos_row, 4, 0);
    lv_obj_remove_flag(s_pos_row, LV_OBJ_FLAG_SCROLLABLE);

    row = lv_obj_create(s_pos_row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    fm_label_create(row, fm_tr(FM_S_POS_TARGET), FM_FONT_SMALL, p->text_dim);
    s_pos_target_label = fm_label_create(row, "0", FM_FONT_SMALL, p->accent);

    row = lv_obj_create(s_pos_row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    fm_button_create(row, LV_SYMBOL_MINUS, "", false, pos_minus_cb, NULL);
    fm_button_create(row, LV_SYMBOL_PLUS, "", false, pos_plus_cb, NULL);
    fm_button_create(row, NULL, fm_tr(FM_S_HOLD_HERE), false, hold_here_cb, NULL);
    fm_button_create(row, NULL, fm_tr(FM_S_APPLY), true, hold_cb, NULL);

    s_param_btn = fm_button_create(target, LV_SYMBOL_SETTINGS, fm_tr(FM_S_PARAMS),
                                   false, params_jump_cb, NULL);
    lv_obj_set_width(s_param_btn, LV_PCT(100));

    actions = lv_obj_create(s_root);
    lv_obj_set_size(actions, LV_PCT(100), 46);
    lv_obj_set_style_bg_opa(actions, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actions, 0, 0);
    lv_obj_set_style_pad_all(actions, 0, 0);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(actions, 6, 0);
    lv_obj_remove_flag(actions, LV_OBJ_FLAG_SCROLLABLE);

    s_start_btn = fm_button_create(actions, LV_SYMBOL_PLAY, fm_tr(FM_S_START), true,
                                   start_cb, NULL);
    lv_obj_set_flex_grow(s_start_btn, 1);
    lv_obj_set_height(s_start_btn, 44);

    s_stop_btn = fm_button_create(actions, LV_SYMBOL_STOP, fm_tr(FM_S_STOP), false,
                                  stop_cb, NULL);
    lv_obj_set_flex_grow(s_stop_btn, 1);
    lv_obj_set_height(s_stop_btn, 44);

    fm_button_create(actions, LV_SYMBOL_WARNING, fm_tr(FM_S_CLEAR_FAULT), false,
                     clear_cb, NULL);
    s_clear_btn = lv_obj_get_child(actions, 2);
    lv_obj_set_height(s_clear_btn, 44);

    s_dir_seg = fm_seg_create(s_root, dir_labels, 2, 0, dir_changed, NULL);
    lv_obj_set_height(s_dir_seg, 34);

    s_mode = (int)param_value(FM_PID_M(s_motor, FM_MOTOR_PID_OFF_CTRL_MODE),
                              FM_MODE_SPEED);
    if (s_mode < 0 || s_mode >= FM_MODE_COUNT)
        s_mode = FM_MODE_SPEED;
    control_read_params();
    control_sync(NULL);

    return s_root;
}

static void control_update(const fm_state_t *st)
{
    control_sync(st);
}

static void control_enter(void)
{
    control_read_params();
    if (s_src_seg != NULL)
        fm_seg_set_active(s_src_seg, s_src);
    if (s_dir_seg != NULL)
        fm_seg_set_active(s_dir_seg, s_dir < 0 ? 1 : 0);
    control_sync(NULL);
}

static void control_destroy(void)
{
    s_root = NULL;
    s_motor_seg = NULL;
    s_state_chip = NULL;
    s_state_label = NULL;
    s_fault_label = NULL;
    s_speed_val = NULL;
    s_iq_val = NULL;
    s_pos_val = NULL;
    s_power_val = NULL;
    s_mode_dd = NULL;
    s_mode_desc = NULL;
    s_speed_row = NULL;
    s_torque_row = NULL;
    s_pos_row = NULL;
    s_src_row = NULL;
    s_speed_slider = NULL;
    s_torque_slider = NULL;
    s_speed_slabel = NULL;
    s_torque_slabel = NULL;
    s_pos_target_label = NULL;
    s_dir_seg = NULL;
    s_src_seg = NULL;
    s_start_btn = NULL;
    s_stop_btn = NULL;
    s_clear_btn = NULL;
    s_param_btn = NULL;
}

const fm_page_desc_t fm_page_control = {
    .icon = LV_SYMBOL_PLAY,
    .title = FM_S_TAB_CONTROL,
    .create = control_create,
    .update = control_update,
    .enter = control_enter,
    .destroy = control_destroy,
};
