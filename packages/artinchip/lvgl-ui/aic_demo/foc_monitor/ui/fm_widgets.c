/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

#include "lvgl.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_util.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_param_ids.h"
#include "fm_settings.h"
#include "fm_ui.h"

/* ---------------------------------------------------------------- basics */
lv_obj_t *fm_card_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);

    fm_style_card(obj);
    lv_obj_set_size(obj, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_pad_all(obj, 12, 0);
    return obj;
}

lv_obj_t *fm_label_create(lv_obj_t *parent, const char *text,
                          fm_font_id_t font, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_label_set_text(label, text != NULL ? text : "");
    lv_obj_set_style_text_font(label, fm_font(font), 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_SCROLLABLE);
    return label;
}

void fm_set_text(lv_obj_t *label, const char *text)
{
    const char *old;

    if (label == NULL)
        return;
    old = lv_label_get_text(label);
    if (text == NULL)
        text = "";
    if (old == NULL || strcmp(old, text) != 0)
        lv_label_set_text(label, text);
}

void fm_set_text_fmt(lv_obj_t *label, const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    if (label == NULL)
        return;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    fm_set_text(label, buf);
}

/* ------------------------------------------------------------- buttons */
typedef struct {
    fm_action_cb_t cb;
    void          *user;
} action_ctx_t;

static void action_ctx_delete(lv_event_t *e)
{
    void *p = lv_obj_get_user_data(lv_event_get_target(e));

    if (p != NULL) {
        lv_free(p);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

static void action_clicked(lv_event_t *e)
{
    action_ctx_t *ctx = (action_ctx_t *)lv_obj_get_user_data(lv_event_get_target(e));

    if (ctx != NULL && ctx->cb != NULL)
        ctx->cb(ctx->user);
}

static void press_event(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED)
        lv_obj_set_style_transform_scale(obj, 244, 0);
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
        lv_obj_set_style_transform_scale(obj, 256, 0);
}

void fm_press_anim(lv_obj_t *obj)
{
    if (obj == NULL)
        return;
    lv_obj_add_event_cb(obj, press_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(obj, press_event, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(obj, press_event, LV_EVENT_PRESS_LOST, NULL);
}

static void action_attach(lv_obj_t *obj, fm_action_cb_t cb, void *user)
{
    action_ctx_t *ctx = (action_ctx_t *)lv_malloc(sizeof(action_ctx_t));

    if (ctx == NULL)
        return;
    ctx->cb = cb;
    ctx->user = user;
    lv_obj_set_user_data(obj, ctx);
    lv_obj_add_event_cb(obj, action_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(obj, action_ctx_delete, LV_EVENT_DELETE, NULL);
    fm_press_anim(obj);
}

lv_obj_t *fm_button_create(lv_obj_t *parent, const char *icon, const char *text,
                           bool primary, fm_action_cb_t cb, void *user)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *row;
    lv_obj_t *label;

    fm_style_button(btn, primary);
    lv_obj_set_width(btn, LV_SIZE_CONTENT);
    lv_obj_set_height(btn, 38);
    lv_obj_set_style_pad_hor(btn, 14, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    row = lv_obj_create(btn);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_center(row);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    if (icon != NULL && icon[0] != '\0') {
        lv_obj_t *ic = fm_label_create(row, icon, FM_FONT_BODY,
                                       primary ? (p->dark ? p->bg : lv_color_white()) : p->accent);
        lv_obj_set_style_text_font(ic, fm_icon_font(18), 0);
    }
    if (text != NULL && text[0] != '\0') {
        label = fm_label_create(row, text, FM_FONT_SMALL,
                                primary ? (p->dark ? p->bg : lv_color_white()) : p->text);
        lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    }

    if (cb != NULL)
        action_attach(btn, cb, user);
    return btn;
}

lv_obj_t *fm_icon_button_create(lv_obj_t *parent, const char *icon, int size,
                                fm_action_cb_t cb, void *user)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *label;

    fm_style_icon_button(btn);
    lv_obj_set_size(btn, size, size);
    label = fm_label_create(btn, icon, FM_FONT_BODY, p->text);
    lv_obj_set_style_text_font(label, fm_icon_font(size - 14), 0);
    lv_obj_center(label);

    if (cb != NULL)
        action_attach(btn, cb, user);
    return btn;
}

lv_obj_t *fm_chip_create(lv_obj_t *parent, const char *text, lv_color_t color)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *chip = lv_obj_create(parent);
    lv_obj_t *label;

    fm_style_chip(chip, color);
    lv_obj_set_size(chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    label = fm_label_create(chip, text, FM_FONT_SMALL, p->text);
    lv_obj_center(label);
    return chip;
}

/* ---------------------------------------------------------- segmented */
typedef struct {
    lv_obj_t *root;
    int       count;
    int       active;
    fm_seg_cb_t cb;
    void     *user;
} seg_ctx_t;

static void seg_set_style(lv_obj_t *btn, bool active)
{
    const fm_palette_t *p = fm_theme();

    if (active) {
        lv_obj_set_style_bg_color(btn, p->accent, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(btn, p->dark ? lv_color_hex(0x06121F) : lv_color_white(), 0);
        lv_obj_set_style_border_width(btn, 0, 0);
    } else {
        lv_obj_set_style_bg_color(btn, p->surface2, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(btn, p->text_dim, 0);
        lv_obj_set_style_border_width(btn, 0, 0);
    }
}

void fm_seg_set_active(lv_obj_t *seg, int index)
{
    seg_ctx_t *ctx = (seg_ctx_t *)lv_obj_get_user_data(seg);
    uint32_t i;

    if (ctx == NULL)
        return;
    if (index < 0 || index >= ctx->count)
        return;
    if (ctx->active == index)
        return;
    ctx->active = index;

    for (i = 0; i < lv_obj_get_child_count(seg); i++) {
        lv_obj_t *btn = lv_obj_get_child(seg, i);
        bool active = ((int)i == index);
        lv_obj_t *label = lv_obj_get_child(btn, 0);

        seg_set_style(btn, active);
        if (label != NULL)
            lv_obj_set_style_text_color(label, lv_obj_get_style_text_color(btn, 0), 0);
    }
}

int fm_seg_get_active(lv_obj_t *seg)
{
    seg_ctx_t *ctx = (seg_ctx_t *)lv_obj_get_user_data(seg);

    return ctx != NULL ? ctx->active : -1;
}

static void seg_clicked(lv_event_t *e)
{
    seg_ctx_t *ctx = (seg_ctx_t *)lv_event_get_user_data(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)) - 1;

    if (ctx == NULL || idx < 0 || idx >= ctx->count)
        return;
    fm_seg_set_active(ctx->root, idx);
    if (ctx->cb != NULL)
        ctx->cb(idx, ctx->user);
}

static void seg_delete(lv_event_t *e)
{
    seg_ctx_t *ctx = (seg_ctx_t *)lv_obj_get_user_data(lv_event_get_target(e));

    if (ctx != NULL) {
        lv_free(ctx);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

lv_obj_t *fm_seg_create(lv_obj_t *parent, const char *const *labels, int count,
                        int active, fm_seg_cb_t cb, void *user)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *seg = lv_obj_create(parent);
    seg_ctx_t *ctx;
    int i;

    lv_obj_set_size(seg, LV_PCT(100), 38);
    lv_obj_set_style_bg_color(seg, p->surface2, 0);
    lv_obj_set_style_bg_opa(seg, LV_OPA_60, 0);
    lv_obj_set_style_radius(seg, 12, 0);
    lv_obj_set_style_border_width(seg, 0, 0);
    lv_obj_set_style_pad_all(seg, 4, 0);
    lv_obj_set_flex_flow(seg, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(seg, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(seg, 4, 0);
    lv_obj_remove_flag(seg, LV_OBJ_FLAG_SCROLLABLE);

    ctx = (seg_ctx_t *)lv_malloc(sizeof(seg_ctx_t));
    if (ctx == NULL)
        return seg;
    memset(ctx, 0, sizeof(*ctx));
    ctx->root = seg;
    ctx->count = count;
    ctx->active = active;
    ctx->cb = cb;
    ctx->user = user;
    lv_obj_set_user_data(seg, ctx);
    lv_obj_add_event_cb(seg, seg_delete, LV_EVENT_DELETE, NULL);

    for (i = 0; i < count && i < 8; i++) {
        lv_obj_t *btn = lv_button_create(seg);
        lv_obj_t *label;

        lv_obj_set_height(btn, 30);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_style_radius(btn, 9, 0);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
        seg_set_style(btn, i == active);

        label = fm_label_create(btn, labels[i], FM_FONT_SMALL,
                                lv_obj_get_style_text_color(btn, 0));
        lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
        lv_obj_center(label);

        lv_obj_set_user_data(btn, (void *)(intptr_t)(i + 1));
        lv_obj_add_event_cb(btn, seg_clicked, LV_EVENT_CLICKED, ctx);
        fm_press_anim(btn);
    }

    return seg;
}

/* ----------------------------------------------------------------- dialog */
static lv_obj_t *s_dialog;

static void dialog_cancel_cb(void *unused);

typedef struct {
    fm_action_cb_t cb;
    void          *user;
} dialog_ctx_t;

static void dialog_ok_clicked(lv_event_t *e)
{
    dialog_ctx_t *ctx = (dialog_ctx_t *)lv_obj_get_user_data(lv_event_get_target(e));

    if (ctx != NULL && ctx->cb != NULL)
        ctx->cb(ctx->user);
    fm_dialog_close();
}

static void dialog_ctx_delete(lv_event_t *e)
{
    dialog_ctx_t *ctx = (dialog_ctx_t *)lv_obj_get_user_data(lv_event_get_target(e));

    if (ctx != NULL)
        lv_free(ctx);
}

bool fm_dialog_is_open(void)
{
    return s_dialog != NULL;
}

void fm_dialog_close(void)
{
    if (s_dialog != NULL) {
        lv_obj_delete(s_dialog);
        s_dialog = NULL;
    }
}

void fm_dialog_confirm(fm_str_t title, fm_str_t msg,
                       fm_action_cb_t ok_cb, void *user)
{
    const fm_palette_t *p = fm_theme();
    int w = fm_ui_width();
    lv_obj_t *overlay;
    lv_obj_t *card;
    lv_obj_t *label;
    lv_obj_t *row;
    lv_obj_t *ok;
    dialog_ctx_t *ctx;

    fm_dialog_close();
    if (w <= 0)
        w = 480;

    overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);

    card = lv_obj_create(overlay);
    fm_style_card(card);
    lv_obj_set_width(card, LV_MIN(w - 48, 460));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 12, 0);

    label = fm_label_create(card, fm_tr(title), FM_FONT_TITLE, p->text);
    lv_obj_set_width(label, LV_PCT(100));

    label = fm_label_create(card, fm_tr(msg), FM_FONT_BODY, p->text_dim);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);

    row = lv_obj_create(card);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    fm_button_create(row, NULL, fm_tr(FM_S_CANCEL), false,
                     dialog_cancel_cb, NULL);

    ok = fm_button_create(row, NULL, fm_tr(FM_S_OK), true, NULL, NULL);
    ctx = (dialog_ctx_t *)lv_malloc(sizeof(dialog_ctx_t));
    if (ctx != NULL) {
        ctx->cb = ok_cb;
        ctx->user = user;
        lv_obj_set_user_data(ok, ctx);
        lv_obj_add_event_cb(ok, dialog_ok_clicked, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(ok, dialog_ctx_delete, LV_EVENT_DELETE, NULL);
    }

    s_dialog = overlay;
}

/* --------------------------------------------------------------- params */
typedef struct {
    bool     is_enum;
    int      index;
    uint16_t id;
    int32_t  values[8];
    int      value_count;
} editor_ctx_t;

static lv_obj_t *s_editor;
static lv_obj_t *s_editor_field;
static editor_ctx_t s_editor_ctx;
static fm_param_t s_edit_param;

int fm_param_index_of_id(uint16_t id)
{
    return fm_model_param_index_of_id(id);
}

int32_t fm_param_value(uint16_t id, int32_t fallback)
{
    fm_param_t p;

    if (fm_model_param_get_id(id, &p))
        return p.value;
    return fallback;
}

int32_t fm_param_value_index(int index, int32_t fallback)
{
    fm_param_t p;

    if (fm_model_param_get(index, &p))
        return p.value;
    return fallback;
}

static int motor_offset(uint16_t id)
{
    if ((id & 0xFF00) == 0x0100 || (id & 0xFF00) == 0x0200)
        return id & 0xFF;
    return -1;
}

bool fm_param_is_enum(uint16_t id)
{
    int off = motor_offset(id);

    if (id == FM_PID_S_BAUD_CODE || id == FM_PID_B_LED_ENABLE)
        return true;
    if (off < 0)
        return false;

    switch (off) {
    case FM_MOTOR_PID_OFF_ENABLE:
    case FM_MOTOR_PID_OFF_DIR:
    case FM_MOTOR_PID_OFF_POS_SRC:
    case FM_MOTOR_PID_OFF_ENC_DIR:
    case FM_MOTOR_PID_OFF_CUR_SIGN:
    case FM_MOTOR_PID_OFF_PHASE_MAP:
    case FM_MOTOR_PID_OFF_HALL_DIR:
    case FM_MOTOR_PID_OFF_CTRL_MODE:
        return true;
    default:
        return false;
    }
}

static void append_option(char *buf, size_t len, int *pos, const char *text)
{
    int n = (int)strlen(text);

    if (*pos > 0 && *pos + 1 < (int)len)
        buf[(*pos)++] = '\n';
    if (*pos + n >= (int)len)
        n = (int)len - *pos - 1;
    if (n > 0) {
        memcpy(&buf[*pos], text, n);
        *pos += n;
    }
    buf[*pos] = '\0';
}

int fm_param_enum_build(uint16_t id, char *options, size_t optlen,
                        int32_t *values, int max_values, int *current)
{
    static const char *const phase[] = {
        "U V W", "U W V", "V U W", "V W U", "W U V", "W V U"
    };
    static const char *const baud[] = {
        "9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"
    };
    int off = motor_offset(id);
    int pos = 0;
    int n = 0;
    int32_t cur = fm_param_value(id, 0);
    int i;

    if (options == NULL || values == NULL || optlen == 0)
        return 0;
    options[0] = '\0';

#define PUSH_STR(s) do { \
        if (n < max_values) { values[n] = n; append_option(options, optlen, &pos, (s)); n++; } \
    } while (0)
#define PUSH_VAL(s, v) do { \
        if (n < max_values) { values[n] = (v); append_option(options, optlen, &pos, (s)); n++; } \
    } while (0)

    if (id == FM_PID_S_BAUD_CODE) {
        for (i = 0; i < 8; i++)
            PUSH_VAL(baud[i], i);
    } else if (id == FM_PID_B_LED_ENABLE || off == FM_MOTOR_PID_OFF_ENABLE) {
        PUSH_VAL(fm_tr(FM_S_ON), 1);
        PUSH_VAL(fm_tr(FM_S_OFF), 0);
    } else if (off == FM_MOTOR_PID_OFF_CTRL_MODE) {
        static const fm_str_t modes[FM_MODE_COUNT] = {
            FM_S_MODE_IF, FM_S_MODE_VF, FM_S_MODE_COAST, FM_S_MODE_DQ,
            FM_S_MODE_CURRENT, FM_S_MODE_SPEED, FM_S_MODE_POSITION
        };
        for (i = 0; i < FM_MODE_COUNT; i++)
            PUSH_STR(fm_tr(modes[i]));
    } else if (off == FM_MOTOR_PID_OFF_POS_SRC) {
        PUSH_VAL(fm_tr(FM_S_POS_OPEN), 0);
        PUSH_VAL(fm_tr(FM_S_POS_HALL), 1);
        PUSH_VAL(fm_tr(FM_S_POS_ENCODER), 2);
    } else if (off == FM_MOTOR_PID_OFF_DIR || off == FM_MOTOR_PID_OFF_HALL_DIR) {
        PUSH_VAL(fm_tr(FM_S_CW), 1);
        PUSH_VAL(fm_tr(FM_S_CCW), -1);
    } else if (off == FM_MOTOR_PID_OFF_ENC_DIR ||
               off == FM_MOTOR_PID_OFF_CUR_SIGN) {
        PUSH_VAL("+1", 1);
        PUSH_VAL("-1", -1);
    } else if (off == FM_MOTOR_PID_OFF_PHASE_MAP) {
        for (i = 0; i < 6; i++)
            PUSH_VAL(phase[i], i);
    }

#undef PUSH_STR
#undef PUSH_VAL

    if (current != NULL) {
        *current = 0;
        for (i = 0; i < n; i++) {
            if (values[i] == cur) {
                *current = i;
                break;
            }
        }
    }
    return n;
}

void fm_param_title(const fm_param_t *p, char *buf, size_t len)
{
    const char *s;
    const char *prefix = "";
    size_t pos = 0;

    if (p == NULL || buf == NULL || len == 0)
        return;

    s = p->label;
    if (strncmp(s, "m1_", 3) == 0) {
        prefix = "M1 ";
        s += 3;
    } else if (strncmp(s, "m2_", 3) == 0) {
        prefix = "M2 ";
        s += 3;
    } else if (strncmp(s, "b_", 2) == 0) {
        s += 2;
    }

    pos = (size_t)snprintf(buf, len, "%s", prefix);
    while (*s != '\0' && pos + 1 < len) {
        buf[pos++] = (*s == '_') ? ' ' : *s;
        s++;
    }
    buf[pos] = '\0';
}

void fm_param_apply(int index, uint16_t id, int32_t raw)
{
    if (index >= 0)
        fm_client_set_param_index(index, id, raw);
    else
        fm_client_set_param(id, raw);
}

/* ------------------------------------------------------------ editor UI */
static int pow10_int(int dec)
{
    int v = 1;

    while (dec-- > 0)
        v *= 10;
    return v;
}

static void editor_close(void)
{
    if (s_editor != NULL) {
        lv_obj_delete(s_editor);
        s_editor = NULL;
        s_editor_field = NULL;
    }
}

void fm_param_editor_close(void)
{
    editor_close();
}

static void editor_apply(void *unused)
{
    int32_t raw = 0;
    fm_param_t *p = &s_edit_param;

    (void)unused;

    if (s_editor == NULL || s_editor_field == NULL) {
        editor_close();
        return;
    }

    if (s_editor_ctx.is_enum) {
        uint32_t sel = lv_dropdown_get_selected(s_editor_field);
        if ((int)sel >= s_editor_ctx.value_count)
            sel = 0;
        raw = s_editor_ctx.values[sel];
    } else {
        const char *text = lv_textarea_get_text(s_editor_field);        double v = strtod(text, NULL);
        double scaled = v * (double)pow10_int(p->dec);
        bool clamped = false;

        if (scaled > (double)p->max) {
            scaled = p->max;
            clamped = true;
        }
        if (scaled < (double)p->min) {
            scaled = p->min;
            clamped = true;
        }
        raw = (int32_t)(scaled >= 0 ? scaled + 0.5 : scaled - 0.5);
        if (clamped)
            fm_ui_toast_str(FM_S_OUT_OF_RANGE);
    }

    fm_param_apply(s_editor_ctx.index, s_editor_ctx.id, raw);
    editor_close();
}

static void editor_cancel_cb(void *unused)
{
    (void)unused;
    editor_close();
}

static void dialog_cancel_cb(void *unused)
{
    (void)unused;
    fm_dialog_close();
}

static void editor_kb_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_READY)
        editor_apply(0);
    else if (code == LV_EVENT_CANCEL)
        editor_close();
}

void fm_param_editor_open(int index)
{
    const fm_palette_t *p = fm_theme();
    fm_param_t param;
    char title[64];
    char title2[96];
    char range[96];
    char options[512];
    char value[32];
    int w, h;
    lv_obj_t *overlay;
    lv_obj_t *card;
    lv_obj_t *label;
    lv_obj_t *field;
    int current = 0;

    if (!fm_model_param_get(index, &param))
        return;

    editor_close();
    s_edit_param = param;
    s_editor_ctx.index = index;
    s_editor_ctx.id = param.id;
    s_editor_ctx.is_enum = fm_param_is_enum(param.id);
    s_editor_ctx.value_count = 0;

    w = fm_ui_width();
    h = fm_ui_height();
    if (w <= 0)
        w = 480;
    if (h <= 0)
        h = 800;

    overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_remove_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    card = lv_obj_create(overlay);
    fm_style_card(card);
    lv_obj_set_width(card, LV_MIN(w - 32, 520));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 18);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 10, 0);

    fm_param_title(&param, title, sizeof(title));
    snprintf(title2, sizeof(title2), "%s  %s", title, param.unit);
    label = fm_label_create(card, title2, FM_FONT_TITLE, p->text);
    lv_obj_set_width(label, LV_PCT(100));

    snprintf(range, sizeof(range), "%s: ", fm_tr(FM_S_RANGE));
    {
        char lo[24], hi[24];
        fm_fmt_int(lo, sizeof(lo), param.min, param.dec);
        fm_fmt_int(hi, sizeof(hi), param.max, param.dec);
        strncat(range, lo, sizeof(range) - strlen(range) - 1);
        strncat(range, " .. ", sizeof(range) - strlen(range) - 1);
        strncat(range, hi, sizeof(range) - strlen(range) - 1);
    }
    label = fm_label_create(card, range, FM_FONT_SMALL, p->text_dim);
    lv_obj_set_width(label, LV_PCT(100));

    if (s_editor_ctx.is_enum) {
        int n = fm_param_enum_build(param.id, options, sizeof(options),
                                    s_editor_ctx.values, 8, &current);

        s_editor_ctx.value_count = n;
        field = lv_dropdown_create(card);
        s_editor_field = field;
        lv_dropdown_set_options(field, options);
        lv_dropdown_set_selected(field, (uint32_t)current);
        lv_obj_set_width(field, LV_PCT(100));
        lv_obj_set_style_bg_color(field, p->surface2, 0);
        lv_obj_set_style_text_color(field, p->text, 0);
        lv_obj_set_style_text_font(field, fm_font(FM_FONT_BODY), 0);
        lv_obj_set_style_border_color(field, p->accent, 0);
        lv_obj_set_style_border_width(field, 1, 0);
        lv_obj_set_style_radius(field, 10, 0);

        {
            lv_obj_t *row = lv_obj_create(card);
            lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
            lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(row, 0, 0);
            lv_obj_set_style_pad_all(row, 0, 0);
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_column(row, 8, 0);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            fm_button_create(row, NULL, fm_tr(FM_S_CANCEL), false,
                             editor_cancel_cb, NULL);
            fm_button_create(row, NULL, fm_tr(FM_S_APPLY), true,
                             (fm_action_cb_t)editor_apply, NULL);
        }
    } else {
        fm_fmt_int(value, sizeof(value), param.value, param.dec);
        field = lv_textarea_create(card);
        s_editor_field = field;
        lv_textarea_set_one_line(field, true);
        lv_textarea_set_accepted_chars(field, "0123456789.-");
        lv_textarea_set_text(field, value);
        lv_obj_set_width(field, LV_PCT(100));
        lv_obj_set_height(field, 54);
        lv_obj_set_style_bg_color(field, p->surface2, 0);
        lv_obj_set_style_text_color(field, p->text, 0);
        lv_obj_set_style_text_font(field, fm_font(FM_FONT_LARGE), 0);
        lv_obj_set_style_border_color(field, p->accent, 0);
        lv_obj_set_style_border_width(field, 1, 0);
        lv_obj_set_style_radius(field, 10, 0);

        label = fm_label_create(card, fm_tr(FM_S_ENTER_VALUE), FM_FONT_SMALL,
                                p->text_dim);
        lv_obj_set_width(label, LV_PCT(100));

        {
            lv_obj_t *kb = lv_keyboard_create(overlay);
            lv_obj_set_size(kb, LV_PCT(100), h * 42 / 100);
            lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
            lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
            lv_keyboard_set_textarea(kb, field);
            lv_obj_set_style_bg_color(kb, p->bg2, 0);
            lv_obj_set_style_bg_color(kb, p->surface2, LV_PART_ITEMS);
            lv_obj_set_style_text_color(kb, p->text, LV_PART_ITEMS);
            lv_obj_set_style_border_color(kb, p->border, LV_PART_ITEMS);
            lv_obj_add_event_cb(kb, editor_kb_event, LV_EVENT_READY, NULL);
            lv_obj_add_event_cb(kb, editor_kb_event, LV_EVENT_CANCEL, NULL);
        }
    }

    s_editor = overlay;
}

const lv_color_t *fm_chart_colors(void)
{
    static lv_color_t colors[8];
    static bool init;

    if (!init) {
        colors[0] = lv_color_hex(0x38BDF8);
        colors[1] = lv_color_hex(0xFB923C);
        colors[2] = lv_color_hex(0x34D399);
        colors[3] = lv_color_hex(0xA78BFA);
        colors[4] = lv_color_hex(0xF87171);
        colors[5] = lv_color_hex(0xFBBF24);
        colors[6] = lv_color_hex(0xE879F9);
        colors[7] = lv_color_hex(0x60A5FA);
        init = true;
    }
    return colors;
}
