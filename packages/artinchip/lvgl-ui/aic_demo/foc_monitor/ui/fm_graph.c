/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include "fm_graph.h"
#include "fm_theme.h"

typedef struct {
    fm_graph_data_t *data;
} graph_ctx_t;

static void graph_delete(lv_event_t *e)
{
    graph_ctx_t *ctx = (graph_ctx_t *)lv_obj_get_user_data(lv_event_get_target(e));

    if (ctx != NULL) {
        lv_free(ctx);
        lv_obj_set_user_data(lv_event_get_target(e), NULL);
    }
}

static void graph_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    graph_ctx_t *ctx = (graph_ctx_t *)lv_obj_get_user_data(obj);
    fm_graph_data_t *d;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_draw_rect_dsc_t rdsc;
    lv_draw_line_dsc_t ldsc;
    int left, right, top, bottom;
    int i, ch;

    if (ctx == NULL || ctx->data == NULL)
        return;
    d = ctx->data;

    lv_obj_get_coords(obj, &area);
    left = area.x1 + 6;
    right = area.x2 - 6;
    top = area.y1 + 6;
    bottom = area.y2 - 6;
    if (right - left < 20 || bottom - top < 20)
        return;

    lv_draw_rect_dsc_init(&rdsc);
    rdsc.bg_color = (d->bg.blue || d->bg.green || d->bg.red) ? d->bg : fm_theme()->surface2;
    rdsc.bg_opa = LV_OPA_COVER;
    rdsc.radius = 10;
    rdsc.border_width = 1;
    rdsc.border_color = fm_theme()->border;
    rdsc.border_opa = LV_OPA_60;
    lv_draw_rect(layer, &rdsc, &area);

    /* grid */
    lv_draw_line_dsc_init(&ldsc);
    ldsc.color = (d->grid.blue || d->grid.green || d->grid.red) ? d->grid : fm_theme()->grid;
    ldsc.width = 1;
    ldsc.opa = LV_OPA_50;
    ldsc.dash_width = 3;
    ldsc.dash_gap = 4;

    for (i = 1; i < 5; i++) {
        int y = top + (bottom - top) * i / 5;
        ldsc.p1.x = left;
        ldsc.p1.y = y;
        ldsc.p2.x = right;
        ldsc.p2.y = y;
        lv_draw_line(layer, &ldsc);
    }
    for (i = 1; i < 6; i++) {
        int x = left + (right - left) * i / 6;
        ldsc.p1.x = x;
        ldsc.p1.y = top;
        ldsc.p2.x = x;
        ldsc.p2.y = bottom;
        lv_draw_line(layer, &ldsc);
    }

    /* series */
    ldsc.dash_width = 0;
    ldsc.dash_gap = 0;
    ldsc.opa = LV_OPA_COVER;
    ldsc.round_start = 1;
    ldsc.round_end = 1;
    ldsc.width = 2;

    for (ch = 0; ch < d->channels && ch < FM_GRAPH_MAX_CH; ch++) {
        const int16_t *src = d->data[ch];
        int n = d->points;
        int step;
        int32_t lo, hi, span;
        int px, py, started = 0;

        if (!d->visible[ch] || src == NULL || n < 2)
            continue;

        lo = d->min[ch];
        hi = d->max[ch];
        if (hi <= lo)
            hi = lo + 1;
        span = hi - lo;

        step = (n + ((right - left) / 2) - 1) / ((right - left) / 2);
        if (step < 1)
            step = 1;

        ldsc.color = d->color[ch];

        for (i = 0; i < n; i += step) {
            int x = left + (i * (right - left)) / (n - 1);
            int64_t v = src[i];
            int y;

            if (v < lo)
                v = lo;
            if (v > hi)
                v = hi;
            y = bottom - (int)(((v - lo) * (bottom - top)) / span);

            if (started) {
                ldsc.p1.x = px;
                ldsc.p1.y = py;
                ldsc.p2.x = x;
                ldsc.p2.y = y;
                lv_draw_line(layer, &ldsc);
            }
            px = x;
            py = y;
            started = 1;
        }
    }

    /* cursor */
    if (d->cursor >= 0 && d->cursor < d->points) {
        int x = left + (d->cursor * (right - left)) / (d->points > 1 ? d->points - 1 : 1);

        lv_draw_line_dsc_init(&ldsc);
        ldsc.color = fm_theme()->text;
        ldsc.width = 1;
        ldsc.opa = LV_OPA_60;
        ldsc.dash_width = 5;
        ldsc.dash_gap = 4;
        ldsc.p1.x = x;
        ldsc.p1.y = top;
        ldsc.p2.x = x;
        ldsc.p2.y = bottom;
        lv_draw_line(layer, &ldsc);
    }
}

lv_obj_t *fm_graph_create(lv_obj_t *parent, fm_graph_data_t *data)
{
    lv_obj_t *obj = lv_obj_create(parent);
    graph_ctx_t *ctx = (graph_ctx_t *)lv_malloc(sizeof(graph_ctx_t));

    if (ctx == NULL)
        return NULL;
    ctx->data = data;

    lv_obj_set_size(obj, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_user_data(obj, ctx);
    lv_obj_add_event_cb(obj, graph_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, graph_delete, LV_EVENT_DELETE, NULL);
    return obj;
}

void fm_graph_refresh(lv_obj_t *graph)
{
    if (graph != NULL)
        lv_obj_invalidate(graph);
}
