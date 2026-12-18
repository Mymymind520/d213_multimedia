/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Lightweight multi channel waveform widget.
 */

#ifndef FM_GRAPH_H
#define FM_GRAPH_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FM_GRAPH_MAX_CH 16

typedef struct {
    int             points;
    int             channels;
    const int16_t  *data[FM_GRAPH_MAX_CH];
    lv_color_t      color[FM_GRAPH_MAX_CH];
    int32_t         min[FM_GRAPH_MAX_CH];
    int32_t         max[FM_GRAPH_MAX_CH];
    bool            visible[FM_GRAPH_MAX_CH];
    int             cursor;         /* -1 = none */
    lv_color_t      bg;
    lv_color_t      grid;
    lv_color_t      text;
} fm_graph_data_t;

lv_obj_t *fm_graph_create(lv_obj_t *parent, fm_graph_data_t *data);
void      fm_graph_refresh(lv_obj_t *graph);

#ifdef __cplusplus
}
#endif

#endif /* FM_GRAPH_H */
