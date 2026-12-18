/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include "fm_gauge.h"
#include "fm_theme.h"
#include "fm_font.h"
#include "fm_widgets.h"

typedef struct {
    int      size;
    float    display;
    float    target;
    float    max;
    float    target_val;
    int      reverse;
    lv_obj_t *value_label;
    lv_obj_t *unit_label;
    lv_obj_t *target_label;
} gauge_ctx_t;

#define GAUGE_START 135.0f
#define GAUGE_SPAN  270.0f

static gauge_ctx_t *gauge_ctx(lv_obj_t *obj)
{
    return (gauge_ctx_t *)lv_obj_get_user_data(obj);
}

static void gauge_delete(lv_event_t *e)
{
    gauge_ctx_t *ctx = gauge_ctx(lv_event_get_target(e));

    if (ctx != NULL) {
        lv_free(ctx);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

static void gauge_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    gauge_ctx_t *ctx = gauge_ctx(obj);
    const fm_palette_t *p = fm_theme();
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_draw_arc_dsc_t adsc;
    lv_draw_line_dsc_t ldsc;
    int cx, cy, radius;
    float ratio;
    float ang;
    int i;
    lv_color_t accent;

    if (ctx == NULL)
        return;

    lv_obj_get_coords(obj, &area);
    cx = (area.x1 + area.x2) / 2;
    cy = (area.y1 + area.y2) / 2;
    radius = (ctx->size < (area.x2 - area.x1) ? ctx->size : (area.x2 - area.x1)) / 2 - 10;
    if (radius < 24)
        return;

    accent = ctx->reverse ? p->warn : p->accent;

    /* track */
    lv_draw_arc_dsc_init(&adsc);
    adsc.center.x = cx;
    adsc.center.y = cy;
    adsc.radius = radius;
    adsc.start_angle = GAUGE_START;
    adsc.end_angle = GAUGE_START + GAUGE_SPAN;
    adsc.color = p->surface2;
    adsc.width = 12;
    adsc.opa = LV_OPA_COVER;
    adsc.rounded = 1;
    lv_draw_arc(layer, &adsc);

    /* value arc with a soft glow underneath */
    ratio = ctx->display / (ctx->max > 0 ? ctx->max : 1);
    if (ratio < 0)
        ratio = -ratio;
    if (ratio > 1)
        ratio = 1;

    if (ratio > 0.005f) {
        adsc.radius = radius;
        adsc.color = accent;
        adsc.width = 20;
        adsc.opa = LV_OPA_20;
        adsc.start_angle = GAUGE_START;
        adsc.end_angle = GAUGE_START + GAUGE_SPAN * ratio;
        lv_draw_arc(layer, &adsc);

        adsc.width = 12;
        adsc.opa = LV_OPA_COVER;
        lv_draw_arc(layer, &adsc);
    }

    /* ticks */
    lv_draw_line_dsc_init(&ldsc);
    ldsc.color = p->text_dim;
    ldsc.width = 2;
    ldsc.opa = LV_OPA_60;
    ldsc.round_start = 1;
    ldsc.round_end = 1;

    for (i = 0; i <= 10; i++) {
        float a = (GAUGE_START + GAUGE_SPAN * i / 10.0f) * (float)M_PI / 180.0f;
        int r1 = radius - 18;
        int r2 = radius - (i % 5 == 0 ? 28 : 24);

        ldsc.p1.x = cx + (int)(cosf(a) * r1);
        ldsc.p1.y = cy + (int)(sinf(a) * r1);
        ldsc.p2.x = cx + (int)(cosf(a) * r2);
        ldsc.p2.y = cy + (int)(sinf(a) * r2);
        ldsc.opa = (i % 5 == 0) ? LV_OPA_80 : LV_OPA_30;
        lv_draw_line(layer, &ldsc);
    }

    /* target marker */
    {
        float tr = ctx->target_val / (ctx->max > 0 ? ctx->max : 1);
        if (tr < 0)
            tr = 0;
        if (tr > 1)
            tr = 1;
        ang = (GAUGE_START + GAUGE_SPAN * tr) * (float)M_PI / 180.0f;
        lv_draw_line_dsc_init(&ldsc);
        ldsc.color = p->accent2;
        ldsc.width = 3;
        ldsc.opa = LV_OPA_COVER;
        ldsc.round_start = 1;
        ldsc.round_end = 1;
        ldsc.p1.x = cx + (int)(cosf(ang) * (radius - 30));
        ldsc.p1.y = cy + (int)(sinf(ang) * (radius - 30));
        ldsc.p2.x = cx + (int)(cosf(ang) * (radius - 2));
        ldsc.p2.y = cy + (int)(sinf(ang) * (radius - 2));
        lv_draw_line(layer, &ldsc);
    }
}

lv_obj_t *fm_gauge_create(lv_obj_t *parent, int size)
{
    gauge_ctx_t *ctx;
    lv_obj_t *obj = lv_obj_create(parent);
    const fm_palette_t *p = fm_theme();
    int value_px = size / 4;

    if (value_px < 16)
        value_px = 16;
    if (value_px > 56)
        value_px = 56;

    ctx = (gauge_ctx_t *)lv_malloc(sizeof(gauge_ctx_t));
    if (ctx == NULL)
        return obj;
    memset(ctx, 0, sizeof(*ctx));
    ctx->size = size;
    ctx->max = 3000;

    lv_obj_set_size(obj, size, size);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_user_data(obj, ctx);
    lv_obj_add_event_cb(obj, gauge_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, gauge_delete, LV_EVENT_DELETE, NULL);

    ctx->value_label = fm_label_create(obj, "0", FM_FONT_HUGE, p->text);
    lv_obj_set_style_text_font(ctx->value_label, fm_font(value_px > 34 ? FM_FONT_LARGE : FM_FONT_TITLE), 0);
    lv_obj_align(ctx->value_label, LV_ALIGN_CENTER, 0, -8);

    ctx->unit_label = fm_label_create(obj, "rpm", FM_FONT_TINY, p->text_dim);
    lv_obj_align(ctx->unit_label, LV_ALIGN_CENTER, 0, size / 10);

    ctx->target_label = fm_label_create(obj, "", FM_FONT_TINY, p->accent2);
    lv_obj_align(ctx->target_label, LV_ALIGN_CENTER, 0, size / 10 + size / 14);

    return obj;
}

void fm_gauge_set(lv_obj_t *obj, int32_t value, int32_t max, int32_t target,
                  bool reverse)
{
    gauge_ctx_t *ctx = gauge_ctx(obj);
    char buf[24];

    if (ctx == NULL)
        return;
    if (max < 10)
        max = 3000;

    ctx->target = (float)value;
    ctx->max = (float)max;
    ctx->target_val = (float)target;
    ctx->reverse = reverse;

    snprintf(buf, sizeof(buf), "%s %ld", fm_tr(FM_S_TARGET_SPEED), (long)target);
    fm_set_text(ctx->target_label, buf);
    lv_obj_set_style_text_color(ctx->target_label, reverse ? fm_theme()->warn : fm_theme()->accent2, 0);
}

void fm_gauge_tick(lv_obj_t *obj)
{
    gauge_ctx_t *ctx = gauge_ctx(obj);
    char buf[24];

    if (ctx == NULL)
        return;

    ctx->display += (ctx->target - ctx->display) * 0.22f;
    if (fabsf(ctx->target - ctx->display) < 0.4f)
        ctx->display = ctx->target;

    snprintf(buf, sizeof(buf), "%ld", (long)(ctx->display >= 0 ? ctx->display + 0.5f : ctx->display - 0.5f));
    fm_set_text(ctx->value_label, buf);
    lv_obj_invalidate(obj);
}
