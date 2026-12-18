/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <math.h>

#include "fm_logo.h"
#include "fm_theme.h"
#include "fm_widgets.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int   size;
    float phase;
    int   progress;
    lv_obj_t *text;
} logo_ctx_t;

static logo_ctx_t *logo_get(lv_obj_t *obj)
{
    return (logo_ctx_t *)lv_obj_get_user_data(obj);
}

static void logo_delete(lv_event_t *e)
{
    logo_ctx_t *ctx = logo_get(lv_event_get_target(e));

    if (ctx != NULL) {
        lv_free(ctx);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

static void logo_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    logo_ctx_t *ctx = logo_get(obj);
    const fm_palette_t *p = fm_theme();
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_draw_arc_dsc_t adsc;
    lv_draw_line_dsc_t ldsc;
    int cx, cy, r, i;
    float base;

    if (ctx == NULL)
        return;

    lv_obj_get_coords(obj, &area);
    cx = (area.x1 + area.x2) / 2;
    cy = (area.y1 + area.y2) / 2;
    r = (ctx->size < (area.x2 - area.x1) ? ctx->size : (area.x2 - area.x1)) / 2 - 6;
    if (r < 30)
        return;

    base = ctx->phase;

    /* outer orbit */
    lv_draw_arc_dsc_init(&adsc);
    adsc.center.x = cx;
    adsc.center.y = cy;
    adsc.radius = r;
    adsc.start_angle = base;
    adsc.end_angle = base + 260;
    adsc.color = p->accent;
    adsc.width = 5;
    adsc.opa = LV_OPA_80;
    adsc.rounded = 1;
    lv_draw_arc(layer, &adsc);

    adsc.radius = r - 8;
    adsc.start_angle = -base * 1.4f;
    adsc.end_angle = -base * 1.4f + 210;
    adsc.color = p->accent2;
    adsc.width = 3;
    adsc.opa = LV_OPA_60;
    lv_draw_arc(layer, &adsc);

    /* three phase arcs */
    for (i = 0; i < 3; i++) {
        adsc.radius = r - 18 - i * 7;
        adsc.start_angle = base * (i % 2 ? -1.2f : 1.0f) + i * 120.0f;
        adsc.end_angle = adsc.start_angle + 86;
        adsc.color = i == 0 ? lv_color_hex(0xF87171) :
                     (i == 1 ? lv_color_hex(0x34D399) : lv_color_hex(0x60A5FA));
        adsc.width = 4;
        adsc.opa = LV_OPA_90;
        lv_draw_arc(layer, &adsc);
    }

    /* rotor spokes */
    lv_draw_line_dsc_init(&ldsc);
    ldsc.width = 3;
    ldsc.opa = LV_OPA_50;
    ldsc.color = p->text_dim;
    ldsc.round_start = 1;
    ldsc.round_end = 1;
    for (i = 0; i < 6; i++) {
        float a = (base * 0.5f + i * 60.0f) * (float)M_PI / 180.0f;
        ldsc.p1.x = cx + (int)(cosf(a) * (r * 0.18f));
        ldsc.p1.y = cy + (int)(sinf(a) * (r * 0.18f));
        ldsc.p2.x = cx + (int)(cosf(a) * (r * 0.48f));
        ldsc.p2.y = cy + (int)(sinf(a) * (r * 0.48f));
        lv_draw_line(layer, &ldsc);
    }

    /* progress ring */
    if (ctx->progress > 0) {
        adsc.radius = r - 4;
        adsc.start_angle = 90;
        adsc.end_angle = 90 + 360.0f * ctx->progress / 100.0f;
        adsc.color = p->success;
        adsc.width = 2;
        adsc.opa = LV_OPA_90;
        lv_draw_arc(layer, &adsc);
    }
}

lv_obj_t *fm_logo_create(lv_obj_t *parent, int size)
{
    const fm_palette_t *p = fm_theme();
    logo_ctx_t *ctx;
    lv_obj_t *obj = lv_obj_create(parent);

    ctx = (logo_ctx_t *)lv_malloc(sizeof(logo_ctx_t));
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
    lv_obj_add_event_cb(obj, logo_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, logo_delete, LV_EVENT_DELETE, NULL);

    ctx->text = fm_label_create(obj, "FOC", FM_FONT_LARGE, p->text);
    lv_obj_set_style_text_font(ctx->text, fm_font(FM_FONT_LARGE), 0);
    lv_obj_align(ctx->text, LV_ALIGN_CENTER, 0, -2);

    return obj;
}

void fm_logo_tick(lv_obj_t *obj)
{
    logo_ctx_t *ctx = logo_get(obj);

    if (ctx == NULL)
        return;
    ctx->phase += 1.2f;
    if (ctx->phase >= 360.0f)
        ctx->phase -= 360.0f;
    lv_obj_invalidate(obj);
}

void fm_logo_set_progress(lv_obj_t *obj, int percent)
{
    logo_ctx_t *ctx = logo_get(obj);

    if (ctx == NULL)
        return;
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;
    ctx->progress = percent;
    lv_obj_invalidate(obj);
}
