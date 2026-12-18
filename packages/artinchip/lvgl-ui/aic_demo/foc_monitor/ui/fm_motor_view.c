/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "fm_motor_view.h"
#include "fm_theme.h"
#include "fm_widgets.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int    size;
    float  angle;        /* displayed electrical angle, degrees */
    float  target;       /* requested angle */
    bool   forced;
    int    state;
    int    dir;
    int    speed;
    int    iu, iv, iw;
    int    hall;
    bool   active;
    lv_obj_t *speed_label;
    lv_obj_t *dir_label;
} motor_view_ctx_t;

static motor_view_ctx_t *view_ctx(lv_obj_t *obj)
{
    return (motor_view_ctx_t *)lv_obj_get_user_data(obj);
}

static void view_delete(lv_event_t *e)
{
    motor_view_ctx_t *ctx = view_ctx(lv_event_get_target(e));

    if (ctx != NULL) {
        lv_free(ctx);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

static float norm180(float a)
{
    while (a > 180.0f)
        a -= 360.0f;
    while (a < -180.0f)
        a += 360.0f;
    return a;
}

static void view_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    motor_view_ctx_t *ctx = view_ctx(obj);
    const fm_palette_t *p = fm_theme();
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    int cx, cy, r;
    int i;
    float a;
    lv_draw_arc_dsc_t adsc;
    lv_draw_line_dsc_t ldsc;
    lv_draw_rect_dsc_t rdsc;
    lv_color_t phase_col[3];

    if (ctx == NULL)
        return;

    lv_obj_get_coords(obj, &area);
    cx = (area.x1 + area.x2) / 2;
    cy = (area.y1 + area.y2) / 2;
    r = (ctx->size < (area.x2 - area.x1) ? ctx->size : (area.x2 - area.x1)) / 2 - 4;
    if (r < 30)
        return;

    phase_col[0] = lv_color_hex(0xF87171);
    phase_col[1] = lv_color_hex(0x34D399);
    phase_col[2] = lv_color_hex(0x60A5FA);

    /* plate */
    lv_draw_rect_dsc_init(&rdsc);
    rdsc.bg_color = p->surface2;
    rdsc.bg_opa = LV_OPA_COVER;
    rdsc.radius = LV_RADIUS_CIRCLE;
    rdsc.border_width = 1;
    rdsc.border_color = p->border;
    rdsc.border_opa = LV_OPA_70;
    {
        lv_area_t plate = { cx - r, cy - r, cx + r, cy + r };
        lv_draw_rect(layer, &rdsc, &plate);
    }

    /* stator ring */
    lv_draw_arc_dsc_init(&adsc);
    adsc.center.x = cx;
    adsc.center.y = cy;
    adsc.radius = r - 2;
    adsc.start_angle = 0;
    adsc.end_angle = 360;
    adsc.color = p->border;
    adsc.width = 2;
    adsc.opa = LV_OPA_60;
    lv_draw_arc(layer, &adsc);

    /* phase teeth, brightness follows the phase current */
    for (i = 0; i < 12; i++) {
        int phase = i % 3;
        int mag = phase == 0 ? ctx->iu : (phase == 1 ? ctx->iv : ctx->iw);
        int opa = 40 + (int)(215.0f * (mag < 0 ? -mag : mag) / 5000.0f);

        if (opa > 255)
            opa = 255;
        a = (float)i * 30.0f * (float)M_PI / 180.0f;
        lv_draw_line_dsc_init(&ldsc);
        ldsc.color = phase_col[phase];
        ldsc.width = 7;
        ldsc.opa = (lv_opa_t)opa;
        ldsc.round_start = 1;
        ldsc.round_end = 1;
        ldsc.p1.x = cx + (int)(cosf(a) * (r - 30));
        ldsc.p1.y = cy + (int)(sinf(a) * (r - 30));
        ldsc.p2.x = cx + (int)(cosf(a) * (r - 10));
        ldsc.p2.y = cy + (int)(sinf(a) * (r - 10));
        lv_draw_line(layer, &ldsc);
    }

    /* hall sector boundaries */
    lv_draw_line_dsc_init(&ldsc);
    ldsc.color = p->text_dim;
    ldsc.width = 1;
    ldsc.opa = LV_OPA_30;
    for (i = 0; i < 6; i++) {
        a = (float)i * 60.0f * (float)M_PI / 180.0f;
        ldsc.p1.x = cx + (int)(cosf(a) * (r * 0.35f));
        ldsc.p1.y = cy + (int)(sinf(a) * (r * 0.35f));
        ldsc.p2.x = cx + (int)(cosf(a) * (r - 26));
        ldsc.p2.y = cy + (int)(sinf(a) * (r - 26));
        lv_draw_line(layer, &ldsc);
    }

    /* field vector */
    a = ctx->angle * (float)M_PI / 180.0f;
    lv_draw_line_dsc_init(&ldsc);
    ldsc.color = p->success;
    ldsc.width = 2;
    ldsc.opa = LV_OPA_80;
    ldsc.round_start = 1;
    ldsc.round_end = 1;
    ldsc.p1.x = cx;
    ldsc.p1.y = cy;
    ldsc.p2.x = cx + (int)(cosf(a) * (r * 0.82f));
    ldsc.p2.y = cy + (int)(sinf(a) * (r * 0.82f));
    lv_draw_line(layer, &ldsc);
    /* arrow head */
    {
        float ah = 0.42f;
        int tipx = cx + (int)(cosf(a) * (r * 0.82f));
        int tipy = cy + (int)(sinf(a) * (r * 0.82f));
        ldsc.p1.x = tipx;
        ldsc.p1.y = tipy;
        ldsc.p2.x = cx + (int)(cosf(a - ah) * (r * 0.68f));
        ldsc.p2.y = cy + (int)(sinf(a - ah) * (r * 0.68f));
        lv_draw_line(layer, &ldsc);
        ldsc.p2.x = cx + (int)(cosf(a + ah) * (r * 0.68f));
        ldsc.p2.y = cy + (int)(sinf(a + ah) * (r * 0.68f));
        lv_draw_line(layer, &ldsc);
    }

    /* rotor: a bar with the north pole highlighted */
    lv_draw_line_dsc_init(&ldsc);
    ldsc.width = 13;
    ldsc.opa = LV_OPA_COVER;
    ldsc.round_start = 1;
    ldsc.round_end = 1;

    ldsc.color = lv_color_hex(0x60A5FA);
    ldsc.p1.x = cx;
    ldsc.p1.y = cy;
    ldsc.p2.x = cx - (int)(cosf(a) * (r * 0.48f));
    ldsc.p2.y = cy - (int)(sinf(a) * (r * 0.48f));
    lv_draw_line(layer, &ldsc);

    ldsc.color = lv_color_hex(0xF87171);
    ldsc.p2.x = cx + (int)(cosf(a) * (r * 0.48f));
    ldsc.p2.y = cy + (int)(sinf(a) * (r * 0.48f));
    lv_draw_line(layer, &ldsc);

    /* shaft */
    lv_draw_rect_dsc_init(&rdsc);
    rdsc.bg_color = p->bg;
    rdsc.bg_opa = LV_OPA_COVER;
    rdsc.radius = LV_RADIUS_CIRCLE;
    rdsc.border_width = 2;
    rdsc.border_color = p->text_dim;
    rdsc.border_opa = LV_OPA_70;
    {
        int hub = r / 7 + 3;
        lv_area_t h = { cx - hub, cy - hub, cx + hub, cy + hub };
        lv_draw_rect(layer, &rdsc, &h);
    }
}

lv_obj_t *fm_motor_view_create(lv_obj_t *parent, int size)
{
    const fm_palette_t *p = fm_theme();
    motor_view_ctx_t *ctx;
    lv_obj_t *obj = lv_obj_create(parent);

    ctx = (motor_view_ctx_t *)lv_malloc(sizeof(motor_view_ctx_t));
    if (ctx == NULL)
        return obj;
    memset(ctx, 0, sizeof(*ctx));
    ctx->size = size;

    lv_obj_set_size(obj, size, size);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_user_data(obj, ctx);
    lv_obj_add_event_cb(obj, view_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, view_delete, LV_EVENT_DELETE, NULL);

    ctx->speed_label = fm_label_create(obj, "0 rpm", FM_FONT_SMALL, p->text);
    lv_obj_align(ctx->speed_label, LV_ALIGN_BOTTOM_MID, 0, -6);

    ctx->dir_label = fm_label_create(obj, "", FM_FONT_TINY, p->text_dim);
    lv_obj_align(ctx->dir_label, LV_ALIGN_TOP_MID, 0, 6);

    return obj;
}

void fm_motor_view_set(lv_obj_t *obj, const fm_motor_tele_t *tele,
                       const fm_feedback_t *fb)
{
    motor_view_ctx_t *ctx = view_ctx(obj);
    char buf[32];

    if (ctx == NULL || tele == NULL)
        return;

    if (!ctx->forced) {
        ctx->target = (float)tele->angle * 360.0f / 65536.0f;
    }
    ctx->state = tele->state;
    ctx->dir = (tele->speed > 0) ? 1 : (tele->speed < 0 ? -1 : 0);
    ctx->speed = tele->speed;
    ctx->iu = tele->i_u;
    ctx->iv = tele->i_v;
    ctx->iw = tele->i_w;
    ctx->active = (tele->state == FM_ST_RUN || tele->state == FM_ST_OLTEST ||
                   tele->state == FM_ST_ALIGN || tele->state == FM_ST_HOLD);
    if (fb != NULL)
        ctx->hall = fb->hall_sector;

    snprintf(buf, sizeof(buf), "%ld rpm", (long)tele->speed);
    fm_set_text(ctx->speed_label, buf);

    if (tele->state == FM_ST_FAULT)
        fm_set_text(ctx->dir_label, fm_tr(FM_S_FAULT));
    else if (tele->state == FM_ST_HOLD)
        fm_set_text(ctx->dir_label, fm_tr(FM_S_ST_HOLD));
    else if (ctx->dir > 0)
        fm_set_text(ctx->dir_label, fm_tr(FM_S_CW));
    else if (ctx->dir < 0)
        fm_set_text(ctx->dir_label, fm_tr(FM_S_CCW));
    else
        fm_set_text(ctx->dir_label, fm_tr(FM_S_STOPPED));

    lv_obj_set_style_text_color(ctx->dir_label,
                                tele->state == FM_ST_FAULT ? fm_theme()->danger : fm_theme()->text_dim, 0);
}

void fm_motor_view_set_angle(lv_obj_t *obj, float degrees)
{
    motor_view_ctx_t *ctx = view_ctx(obj);

    if (ctx != NULL)
        ctx->target = degrees;
}

void fm_motor_view_set_forced(lv_obj_t *obj, bool forced)
{
    motor_view_ctx_t *ctx = view_ctx(obj);

    if (ctx != NULL)
        ctx->forced = forced;
}

void fm_motor_view_tick(lv_obj_t *obj)
{
    motor_view_ctx_t *ctx = view_ctx(obj);
    float delta;

    if (ctx == NULL)
        return;

    delta = norm180(ctx->target - ctx->angle);
    ctx->angle += delta * 0.25f;
    ctx->angle = norm180(ctx->angle);
    lv_obj_invalidate(obj);
}
