/*
 * Copyright (C) 2022-2024 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors:  Ning Fang <ning.fang@artinchip.com>
 */

#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include "gif_ui.h"

#include "sandsim.h"


// Canvas 配置
#define CANVAS_WIDTH  SIM_WIDTH
#define CANVAS_HEIGHT SIM_HEIGHT

// 颜色映射表 (从 sandsim.c 复制或通过接口获取)
static const lv_color_t material_colors_lv[] = {
    [MAT_ID_EMPTY]      = LV_COLOR_MAKE(0, 0, 0),       // 黑色
    [MAT_ID_SAND]       = LV_COLOR_MAKE(253, 208, 32),  // 沙黄色
    [MAT_ID_WATER]      = LV_COLOR_MAKE(0, 65, 255),    // 蓝色
    [MAT_ID_SALT]       = LV_COLOR_MAKE(255, 255, 255), // 白色
    [MAT_ID_WOOD]       = LV_COLOR_MAKE(132, 66, 0),    // 棕色
    [MAT_ID_FIRE]       = LV_COLOR_MAKE(255, 0, 0),     // 红色
    [MAT_ID_SMOKE]      = LV_COLOR_MAKE(128, 128, 128), // 灰色
    [MAT_ID_EMBER]      = LV_COLOR_MAKE(255, 128, 0),   // 橙红色
    [MAT_ID_STEAM]      = LV_COLOR_MAKE(173, 216, 230), // 浅灰蓝
    [MAT_ID_GUNPOWDER]  = LV_COLOR_MAKE(64, 64, 64),    // 深灰色
    [MAT_ID_OIL]        = LV_COLOR_MAKE(61, 56, 14),    // 深棕色
    [MAT_ID_LAVA]       = LV_COLOR_MAKE(255, 90, 0),    // 亮橙色
    [MAT_ID_STONE]      = LV_COLOR_MAKE(123, 123, 123), // 浅灰色
    [MAT_ID_ACID]       = LV_COLOR_MAKE(0, 255, 0),     // 亮绿色
};

static lv_obj_t * canvas;
static int emitter_x = CANVAS_WIDTH / 2; // 投掷器水平位置
static int throw_size = 5;               // 投掷物大小
static uint8_t selected_type = MAT_ID_SAND; // 选择的物体类型

// 下拉列表选项与其对应的 ID 映射
static const uint8_t id_map[] = {
    MAT_ID_SAND, MAT_ID_WATER, MAT_ID_SALT, MAT_ID_WOOD, 
    MAT_ID_FIRE, MAT_ID_SMOKE, MAT_ID_EMBER, MAT_ID_STEAM, MAT_ID_GUNPOWDER, MAT_ID_OIL, MAT_ID_LAVA, 
    MAT_ID_STONE, MAT_ID_ACID, MAT_ID_EMPTY
};

// 定时器回调：处理物理模拟与渲染
static void sim_timer_cb(lv_timer_t * timer)
{
    static int i = 0;
    sim_update(); 
    if(!(i++ % 5)) 
    {
        for (int y = 0; y < CANVAS_HEIGHT; y++) {
            for (int x = 0; x < CANVAS_WIDTH; x++) {
                uint8_t type = sim_get_particle(x, y); //
                lv_canvas_set_px(canvas, x, y, material_colors_lv[type], LV_OPA_COVER);
            }
        }
    }
}

// 按钮点击回调：立即投掷物体
static void throw_btn_event_cb(lv_event_t * e)
{
    // 在投掷器位置(顶部)添加粒子
    sim_add_particle(emitter_x, 10, selected_type, throw_size); //
}

// Slider回调：更新投掷器位置
static void slider_x_event_cb(lv_event_t * e)
{
    lv_obj_t * slider = lv_event_get_target(e);
    emitter_x = (int)lv_slider_get_value(slider);
}

// Slider回调：更新投掷物大小
static void slider_size_event_cb(lv_event_t * e)
{
    lv_obj_t * slider = lv_event_get_target(e);
    throw_size = (int)lv_slider_get_value(slider);
}

// 下拉列表回调：选择物质类型
static void dd_event_cb(lv_event_t * e) {
    lv_obj_t * dd = lv_event_get_target(e);
    uint16_t sel = lv_dropdown_get_selected(dd);
    if (sel < sizeof(id_map)) {
        selected_type = id_map[sel];
        sim_set_brush(selected_type);
    }
}

// 触摸/鼠标事件
static void canvas_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_PRESSING || code == LV_EVENT_PRESSED) {
        lv_indev_t * indev = lv_indev_active();
        if (indev == NULL) return;
        
        lv_point_t point;
        lv_indev_get_point(indev, &point);
        
        // 坐标转换
        lv_obj_t * obj = lv_event_get_target(e);
        point.x -= obj->coords.x1;
        point.y -= obj->coords.y1;
        
        // 边界检查
        if (point.x >= 0 && point.x < CANVAS_WIDTH && 
            point.y >= 0 && point.y < CANVAS_HEIGHT) {
            sim_add_particle(point.x, point.y, sim_get_brush(), throw_size);
        }
    }
}

void gif_ui_init()
{
    sim_init(); //
    sim_set_brush(MAT_ID_SAND);

    lv_obj_set_style_bg_color(lv_screen_active(), lv_palette_main(LV_PALETTE_GREY), 0);

    // 1. 创建控制面板容器 (放置在右侧)
    lv_obj_t * ctrl_panel = lv_obj_create(lv_screen_active());
    lv_obj_set_size(ctrl_panel, 500, 300);
    lv_obj_align(ctrl_panel, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_flex_flow(ctrl_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(ctrl_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // 2. 投掷位置 Slider
    lv_obj_t * label_x = lv_label_create(ctrl_panel);
    lv_label_set_text(label_x, "Position X");
    lv_obj_t * slider_x = lv_slider_create(ctrl_panel);
    lv_slider_set_range(slider_x, 0, CANVAS_WIDTH - 1);
    lv_slider_set_value(slider_x, emitter_x, LV_ANIM_OFF);
    lv_obj_set_width(slider_x, lv_pct(100));
    lv_obj_add_event_cb(slider_x, slider_x_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // 3. 投掷大小 Slider
    lv_obj_t * label_s = lv_label_create(ctrl_panel);
    lv_label_set_text(label_s, "Size");
    lv_obj_t * slider_s = lv_slider_create(ctrl_panel);
    lv_slider_set_range(slider_s, 1, 20);
    lv_slider_set_value(slider_s, throw_size, LV_ANIM_OFF);
    lv_obj_set_width(slider_s, lv_pct(100));
    lv_obj_add_event_cb(slider_s, slider_size_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // 4. 物体类型 Dropdown
    lv_obj_t * dd = lv_dropdown_create(ctrl_panel);
    lv_dropdown_set_options(dd, 
        "Sand\n"
        "Water\n"
        "Salt\n"
        "Wood\n"
        "Fire\n"
        "Smoke\n"
        "Ember\n"
        "Steam\n"
        "Gunpowder\n"
        "Oil\n"
        "Lava\n"
        "Stone\n"
        "Acid\n"
        "Erase");
    lv_obj_set_width(dd, lv_pct(100));
    lv_obj_add_event_cb(dd, dd_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // 5. 立即投掷按钮
    lv_obj_t * btn = lv_button_create(ctrl_panel);
    lv_obj_set_width(btn, 200);
    lv_obj_add_event_cb(btn, throw_btn_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t * btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "THROW");
    lv_obj_center(btn_label);

    // 6. Canvas 初始化 (放置在左侧)
    LV_DRAW_BUF_DEFINE(draw_buf, CANVAS_WIDTH, CANVAS_HEIGHT, LV_COLOR_FORMAT_ARGB8888);
    canvas = lv_canvas_create(lv_screen_active());
    lv_canvas_set_draw_buf(canvas, &draw_buf);
    lv_obj_align(canvas, LV_ALIGN_LEFT_MID, 10, 0);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_COVER);

    // 使Canvas可交互
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas, canvas_event_cb, LV_EVENT_ALL, NULL);

    // 定时器更新
    lv_timer_create(sim_timer_cb, 10, NULL);

    printf("SandSim with UI Controls initialized\n");
}

void ui_init(void)
{
    gif_ui_init();
}
