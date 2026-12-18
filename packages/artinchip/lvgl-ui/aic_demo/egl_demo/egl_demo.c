//============================================================================
// EGL (EmberGL) demo - LVGL integration
//
// Layout:
//   +-----------------------------------+------------------+
//   |                                   |   demo selector  |
//   |        LVGL canvas (32bpp)        |   render params  |
//   |   the EmberGL rasterizer draws    |   demo params    |
//   |   into the canvas buffer          |   FPS / reset    |
//   +-----------------------------------+------------------+
//
// The canvas owns a draw buffer which is handed to the EmberGL canvas device
// (egl_device_canvas.c), so the whole 3D pipeline ends up in an LVGL object.
// An LVGL timer renders the active demo continuously.
//============================================================================

#include "egl_demo.h"
#include "egl_demo_lvgl.h"
#include "egl_demo_config.h"
#include "egl_demo_render.h"

#include <string.h>
#include <stdint.h>
//----------------------------------------------------------------------------

//============================================================================
// state
//============================================================================
enum {
    SL_CAM_DIST,
    SL_CAM_YAW,
    SL_CAM_PITCH,
    SL_CAM_FOV,
    SL_LIGHT_AZ,
    SL_LIGHT_EL,
    SL_SPEED,
    SL_CUSTOM,
    SL_COUNT
};

static egl_demo_ctx s_ctx;

static lv_obj_t* s_canvas;
#if EGL_DEMO_CANVAS_HAS_DRAW_BUF
static lv_draw_buf_t* s_canvas_buf;
#else
static void* s_canvas_buf;
#endif
static uint32_t s_canvas_bytes;

static lv_timer_t* s_timer;
static lv_obj_t*   s_panel;
static lv_obj_t*   s_show_btn;
static lv_obj_t*   s_scene_dd;
static lv_obj_t*   s_res_dd;
static lv_obj_t*   s_pause_sw;
static lv_obj_t*   s_bg_sw;
static lv_obj_t*   s_fps_label;
static lv_obj_t*   s_slider[SL_COUNT];
static lv_obj_t*   s_value[SL_COUNT];
static lv_obj_t*   s_row[SL_COUNT];
static lv_obj_t*   s_param_label;

static uint8_t  s_initialized;
static uint32_t s_last_tick;
static uint32_t s_fps_frames;
static uint32_t s_fps_tick;

//============================================================================
// helpers
//============================================================================
static lv_obj_t* make_transparent(lv_obj_t* parent, lv_flex_flow_t flow)
{
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_set_width(obj, lv_pct(100));
    lv_obj_set_height(obj, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_pad_row(obj, 2, 0);
    lv_obj_set_flex_flow(obj, flow);
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
    EGL_DEMO_OBJ_REMOVE_FLAG(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}
//----

static lv_obj_t* make_label(lv_obj_t* parent, const char* text_, lv_color_t color_)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text_);
    lv_obj_set_style_text_color(label, color_, 0);
    return label;
}
//----

// a header row: description on the left, current value on the right
static lv_obj_t* make_header(lv_obj_t* row_, const char* text_, lv_obj_t** value_)
{
    lv_obj_t*   header = make_transparent(row_, LV_FLEX_FLOW_ROW);
    lv_obj_t*   label  = make_label(header, text_, lv_color_hex(0xC8D4E0));
    lv_obj_t*   value  = make_label(header, "", lv_color_hex(0x7FD4FF));
    lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_flex_grow(label, 1);
    if (value_)
        *value_ = value;
    return header;
}
//----

// name label of the header of a slider row (row -> header -> label)
static lv_obj_t* row_name_label(lv_obj_t* row_)
{
    lv_obj_t* header = lv_obj_get_child(row_, 0);
    return header ? lv_obj_get_child(header, 0) : 0;
}

//============================================================================
// render parameters <-> slider values
//============================================================================
static int32_t slider_get(int id_)
{
    const egl_demo_params* p = &s_ctx.prm;
    switch (id_) {
        case SL_CAM_DIST: return (int32_t)(p->cam_dist * 10.0f);
        case SL_CAM_YAW: return (int32_t)p->cam_yaw;
        case SL_CAM_PITCH: return (int32_t)p->cam_pitch;
        case SL_CAM_FOV: return (int32_t)p->cam_fov;
        case SL_LIGHT_AZ: return (int32_t)p->light_az;
        case SL_LIGHT_EL: return (int32_t)p->light_el;
        case SL_SPEED: return (int32_t)(p->speed * 100.0f);
        case SL_CUSTOM: return (int32_t)p->custom;
        default: return 0;
    }
}
//----

static void slider_set(int id_, int32_t v_)
{
    egl_demo_params* p = &s_ctx.prm;
    switch (id_) {
        case SL_CAM_DIST: p->cam_dist = (float)v_ * 0.1f; break;
        case SL_CAM_YAW: p->cam_yaw = (float)v_; break;
        case SL_CAM_PITCH: p->cam_pitch = (float)v_; break;
        case SL_CAM_FOV: p->cam_fov = (float)v_; break;
        case SL_LIGHT_AZ: p->light_az = (float)v_; break;
        case SL_LIGHT_EL: p->light_el = (float)v_; break;
        case SL_SPEED: p->speed = (float)v_ * 0.01f; break;
        case SL_CUSTOM: p->custom = (float)v_; break;
        default: break;
    }
}
//----

static void slider_text(int id_)
{
    lv_obj_t* label = s_value[id_];
    if (!label)
        return;
    switch (id_) {
        case SL_CAM_DIST: lv_label_set_text_fmt(label, "%.1f", (double)s_ctx.prm.cam_dist); break;
        case SL_CAM_YAW:
        case SL_CAM_PITCH:
            lv_label_set_text_fmt(label, "%d\xC2\xB0", (int)slider_get(id_));
            break;
        case SL_CAM_FOV:
            lv_label_set_text_fmt(label, "%.0f\xC2\xB0", (double)s_ctx.prm.cam_fov);
            break;
        case SL_LIGHT_AZ:
        case SL_LIGHT_EL:
            lv_label_set_text_fmt(label, "%d\xC2\xB0", (int)slider_get(id_));
            break;
        case SL_SPEED: lv_label_set_text_fmt(label, "%.2fx", (double)s_ctx.prm.speed); break;
        case SL_CUSTOM: lv_label_set_text_fmt(label, "%d", (int)slider_get(id_)); break;
        default: break;
    }
}
//----

static void slider_sync(int id_)
{
    if (!s_slider[id_])
        return;
    lv_slider_set_value(s_slider[id_], slider_get(id_), LV_ANIM_OFF);
    slider_text(id_);
}

//============================================================================
// resolution / canvas
//============================================================================
static int canvas_width_for(int scale_pct_)
{
    int scr_w = (int)EGL_DEMO_HOR_RES();
    int panel_w = EGL_DEMO_PANEL_WIDTH;
    int avail;
    int w;

    if (panel_w > scr_w / 2)
        panel_w = scr_w / 2;
    avail = scr_w - panel_w;

    w = avail * scale_pct_ / 100;
    if (w > EGL_DEMO_CANVAS_MAX_W)
        w = EGL_DEMO_CANVAS_MAX_W;
    if (w < EGL_DEMO_CANVAS_MIN_W)
        w = EGL_DEMO_CANVAS_MIN_W;
    if (w > avail)
        w = avail;
    return w;
}
//----

static int canvas_height_for(int scale_pct_)
{
    int scr_h = (int)EGL_DEMO_VER_RES();
    int h = scr_h * scale_pct_ / 100;

    if (h > EGL_DEMO_CANVAS_MAX_H)
        h = EGL_DEMO_CANVAS_MAX_H;
    if (h < EGL_DEMO_CANVAS_MIN_H)
        h = EGL_DEMO_CANVAS_MIN_H;
    if (h > scr_h)
        h = scr_h;
    return h;
}
//----

static void canvas_buf_free(void)
{
    if (!s_canvas_buf)
        return;
#if EGL_DEMO_CANVAS_HAS_DRAW_BUF
    lv_draw_buf_destroy(s_canvas_buf);
#else
    lv_mem_free(s_canvas_buf);
#endif
    s_canvas_buf   = 0;
    s_canvas_bytes = 0;
}
//----

// (re)create the canvas + its frame buffer for the requested size; returns 0
// when the size didn't change, 1 when the canvas was recreated, -1 on error
static int canvas_apply_size(int width_, int height_)
{
    uint32_t stride;
    void*    pixels;

    if (s_canvas && width_ == s_ctx.fb_width && height_ == s_ctx.fb_height)
        return 0;

    // drop the old canvas and buffer
    if (s_canvas) {
        EGL_DEMO_OBJ_DELETE(s_canvas);
        s_canvas = 0;
    }
    canvas_buf_free();

#if EGL_DEMO_CANVAS_HAS_DRAW_BUF
    s_canvas_buf = lv_draw_buf_create((uint32_t)width_, (uint32_t)height_, EGL_DEMO_CANVAS_CF, LV_STRIDE_AUTO);
    if (!s_canvas_buf) {
        EGL_DEBUG_LOG("egl_demo: canvas buffer allocation failed\r\n");
        return -1;
    }
    stride         = s_canvas_buf->header.stride;
    pixels         = s_canvas_buf->data;
    s_canvas_bytes = s_canvas_buf->data_size;
#else
    s_canvas_bytes = (uint32_t)width_ * (uint32_t)height_ * 4u;
    s_canvas_buf   = lv_mem_alloc(s_canvas_bytes);
    if (!s_canvas_buf) {
        EGL_DEBUG_LOG("egl_demo: canvas buffer allocation failed\r\n");
        return -1;
    }
    stride = (uint32_t)width_ * 4u;
    pixels = s_canvas_buf;
#endif

    s_canvas = lv_canvas_create(EGL_DEMO_SCREEN_ACTIVE());
#if EGL_DEMO_CANVAS_HAS_DRAW_BUF
    lv_canvas_set_draw_buf(s_canvas, s_canvas_buf);
#else
    lv_canvas_set_buffer(s_canvas, s_canvas_buf, width_, height_, EGL_DEMO_CANVAS_CF);
#endif
    lv_obj_set_size(s_canvas, width_, height_);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_set_style_pad_all(s_canvas, 0, 0);
    lv_obj_set_style_border_width(s_canvas, 0, 0);
    EGL_DEMO_OBJ_REMOVE_FLAG(s_canvas, LV_OBJ_FLAG_SCROLLABLE);
    EGL_DEMO_OBJ_REMOVE_FLAG(s_canvas, LV_OBJ_FLAG_CLICKABLE);
    // the canvas is a background layer: the control panel must stay on top
    EGL_DEMO_OBJ_TO_BACKGROUND(s_canvas);

    // hand the pixels over to the EmberGL device
    if (!s_ctx.dev.fb)
        egl_demo_render_init(&s_ctx, pixels, stride, width_, height_);
    else
        egl_demo_render_resize(&s_ctx, pixels, stride, width_, height_);

    return 1;
}
//----

static void canvas_layout(void)
{
    int width  = canvas_width_for(s_ctx.prm.scale_pct);
    int height = canvas_height_for(s_ctx.prm.scale_pct);
    int panel_w = EGL_DEMO_PANEL_WIDTH;
    int scr_w   = (int)EGL_DEMO_HOR_RES();
    int scr_h   = (int)EGL_DEMO_VER_RES();
    int avail_w;
    int x, y;

    if (panel_w > scr_w / 2)
        panel_w = scr_w / 2;
    avail_w = scr_w - panel_w;

    if (canvas_apply_size(width, height) < 0)
        return;

    // center the canvas in the area left of the control panel
    x = (avail_w - width) / 2;
    y = (scr_h - height) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    lv_obj_set_pos(s_canvas, x, y);
}
//----------------------------------------------------------------------------

//============================================================================
// control panel
//============================================================================
static void refresh_controls(void)
{
    int i;

    for (i = 0; i < SL_COUNT; ++i)
        slider_sync(i);

    // camera / light controls are only meaningful for the matching demos
    if (s_ctx.scene) {
        for (i = SL_CAM_DIST; i <= SL_CAM_FOV; ++i) {
            if (s_slider[i]) {
                if (s_ctx.scene->uses_camera)
                    EGL_DEMO_OBJ_CLEAR_STATE(s_slider[i], LV_STATE_DISABLED);
                else
                    lv_obj_add_state(s_slider[i], LV_STATE_DISABLED);
            }
        }
        for (i = SL_LIGHT_AZ; i <= SL_LIGHT_EL; ++i) {
            if (s_slider[i]) {
                if (s_ctx.scene->uses_light)
                    EGL_DEMO_OBJ_CLEAR_STATE(s_slider[i], LV_STATE_DISABLED);
                else
                    lv_obj_add_state(s_slider[i], LV_STATE_DISABLED);
            }
        }
        // the demo parameter is named by the demo itself
        if (s_param_label)
            lv_label_set_text(s_param_label, s_ctx.scene->param_name ? s_ctx.scene->param_name : "Demo param (n/a)");
        if (s_slider[SL_CUSTOM]) {
            if (s_ctx.scene->param_name)
                EGL_DEMO_OBJ_CLEAR_STATE(s_slider[SL_CUSTOM], LV_STATE_DISABLED);
            else
                lv_obj_add_state(s_slider[SL_CUSTOM], LV_STATE_DISABLED);
        }
    }
    if (s_scene_dd)
        lv_dropdown_set_selected(s_scene_dd, (uint16_t)s_ctx.prm.demo_index);
    if (s_pause_sw) {
        if (s_ctx.prm.paused)
            lv_obj_add_state(s_pause_sw, LV_STATE_CHECKED);
        else
            EGL_DEMO_OBJ_CLEAR_STATE(s_pause_sw, LV_STATE_CHECKED);
    }
    if (s_bg_sw) {
        if (s_ctx.prm.show_bg)
            lv_obj_add_state(s_bg_sw, LV_STATE_CHECKED);
        else
            EGL_DEMO_OBJ_CLEAR_STATE(s_bg_sw, LV_STATE_CHECKED);
    }
}
//----

static void slider_event_cb(lv_event_t* e)
{
    int      id = (int)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t* slider = lv_event_get_target(e);

    slider_set(id, lv_slider_get_value(slider));
    slider_text(id);
    egl_demo_render_update_camera(&s_ctx);
}
//----

static void scene_event_cb(lv_event_t* e)
{
    lv_obj_t* dd = lv_event_get_target(e);
    uint32_t  sel = lv_dropdown_get_selected(dd);

    if (egl_demo_render_select(&s_ctx, (int)sel) != 0)
        EGL_DEBUG_LOG("egl_demo: cannot select the demo\r\n");
    refresh_controls();
}
//----

static void res_event_cb(lv_event_t* e)
{
    static const int scales[] = {100, 75, 50, 33};
    uint32_t         sel = lv_dropdown_get_selected(lv_event_get_target(e));

    if (sel >= sizeof(scales) / sizeof(scales[0]))
        sel = 0;
    s_ctx.prm.scale_pct = scales[sel];
    canvas_layout();
}
//----

static void pause_event_cb(lv_event_t* e)
{
    s_ctx.prm.paused = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;
}
//----

static void bg_event_cb(lv_event_t* e)
{
    s_ctx.prm.show_bg = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;
}
//----

static void reset_event_cb(lv_event_t* e)
{
    (void)e;
    egl_demo_render_reset_params(&s_ctx);
    refresh_controls();
}
//----

static void panel_toggle_cb(lv_event_t* e)
{
    int hidden;

    (void)e;
    hidden = lv_obj_has_flag(s_panel, LV_OBJ_FLAG_HIDDEN) ? 1 : 0;
    if (hidden) {
        EGL_DEMO_OBJ_REMOVE_FLAG(s_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_show_btn, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_panel, LV_OBJ_FLAG_HIDDEN);
        EGL_DEMO_OBJ_REMOVE_FLAG(s_show_btn, LV_OBJ_FLAG_HIDDEN);
    }
}
//----

static void add_slider(lv_obj_t* panel_, int id_, const char* text_, int32_t min_, int32_t max_)
{
    lv_obj_t* row = make_transparent(panel_, LV_FLEX_FLOW_COLUMN);
    lv_obj_t* slider;

    make_header(row, text_, &s_value[id_]);
    slider = lv_slider_create(row);
    lv_obj_set_width(slider, lv_pct(100));
    lv_obj_set_height(slider, 16);
    lv_slider_set_range(slider, min_, max_);
    lv_obj_add_event_cb(slider, slider_event_cb, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)id_);

    s_row[id_]    = row;
    s_slider[id_] = slider;
    slider_sync(id_);
}
//----

static lv_obj_t* add_switch(lv_obj_t* panel_, const char* text_)
{
    lv_obj_t* row = make_transparent(panel_, LV_FLEX_FLOW_ROW);
    lv_obj_t* sw;

    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    make_label(row, text_, lv_color_hex(0xC8D4E0));
    sw = lv_switch_create(row);
    lv_obj_set_width(sw, 40);
    return sw;
}
//----

static lv_obj_t* add_button(lv_obj_t* parent_, const char* text_, lv_event_cb_t cb_)
{
    lv_obj_t* btn = EGL_DEMO_BTN_CREATE(parent_);
    lv_obj_t* label;

    lv_obj_set_width(btn, lv_pct(100));
    lv_obj_set_height(btn, 34);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x1F6FB2), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    label = make_label(btn, text_, lv_color_white());
    lv_obj_center(label);
    lv_obj_add_event_cb(btn, cb_, LV_EVENT_CLICKED, 0);
    return btn;
}
//----

static void create_panel(void)
{
    lv_obj_t* scr      = EGL_DEMO_SCREEN_ACTIVE();
    lv_obj_t* title;
    int       scr_w    = (int)EGL_DEMO_HOR_RES();
    int       panel_w  = EGL_DEMO_PANEL_WIDTH;
    char      options[384];
    int       i;
    size_t    len;

    if (panel_w > scr_w / 2)
        panel_w = scr_w / 2;

    s_panel = lv_obj_create(scr);
    lv_obj_set_size(s_panel, panel_w, lv_pct(100));
    lv_obj_align(s_panel, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(s_panel, lv_color_hex(0x101820), 0);
    lv_obj_set_style_bg_opa(s_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_panel, 0, 0);
    lv_obj_set_style_radius(s_panel, 0, 0);
    lv_obj_set_style_pad_all(s_panel, 8, 0);
    lv_obj_set_style_pad_row(s_panel, 8, 0);
    lv_obj_set_flex_flow(s_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_panel, LV_DIR_VER);

    title = make_label(s_panel, "EmberGL / EGL demo", lv_color_white());
    lv_obj_set_style_text_letter_space(title, 1, 0);

    // demo selector
    {
        lv_obj_t* header = make_header(s_panel, "Demo", 0);
        (void)header;
    }
    s_scene_dd = lv_dropdown_create(s_panel);
    lv_obj_set_width(s_scene_dd, lv_pct(100));
    len    = 0;
    options[0] = 0;
    for (i = 0; i < egl_demo_scene_count; ++i) {
        size_t n = strlen(egl_demo_scenes[i]->name);
        if (len + n + 2 >= sizeof(options))
            break;
        memcpy(options + len, egl_demo_scenes[i]->name, n);
        len += n;
        if (i + 1 < egl_demo_scene_count) {
            options[len++] = '\n';
        }
        options[len] = 0;
    }
    lv_dropdown_set_options(s_scene_dd, options);
    lv_dropdown_set_selected(s_scene_dd, (uint16_t)s_ctx.prm.demo_index);
    lv_obj_add_event_cb(s_scene_dd, scene_event_cb, LV_EVENT_VALUE_CHANGED, 0);

    // canvas resolution
    {
        lv_obj_t* header = make_header(s_panel, "Resolution", 0);
        (void)header;
    }
    s_res_dd = lv_dropdown_create(s_panel);
    lv_obj_set_width(s_res_dd, lv_pct(100));
    lv_dropdown_set_options(s_res_dd, "100 %\n75 %\n50 %\n33 %");
    {
        int sel = 0;
        if (s_ctx.prm.scale_pct == 75)
            sel = 1;
        else if (s_ctx.prm.scale_pct == 50)
            sel = 2;
        else if (s_ctx.prm.scale_pct == 33)
            sel = 3;
        lv_dropdown_set_selected(s_res_dd, (uint16_t)sel);
    }
    lv_obj_add_event_cb(s_res_dd, res_event_cb, LV_EVENT_VALUE_CHANGED, 0);

    // camera
    {
        lv_obj_t* header = make_header(s_panel, "Camera", 0);
        lv_obj_set_style_text_color(lv_obj_get_child(header, 0), lv_color_hex(0x4FC3F7), 0);
    }
    add_slider(s_panel, SL_CAM_DIST, "Distance", 1, 600);
    add_slider(s_panel, SL_CAM_YAW, "Yaw", -180, 180);
    add_slider(s_panel, SL_CAM_PITCH, "Pitch", -85, 85);
    add_slider(s_panel, SL_CAM_FOV, "FOV", 20, 110);

    // light
    {
        lv_obj_t* header = make_header(s_panel, "Light", 0);
        lv_obj_set_style_text_color(lv_obj_get_child(header, 0), lv_color_hex(0x4FC3F7), 0);
    }
    add_slider(s_panel, SL_LIGHT_AZ, "Azimuth", 0, 360);
    add_slider(s_panel, SL_LIGHT_EL, "Elevation", -85, 85);

    // animation
    {
        lv_obj_t* header = make_header(s_panel, "Animation", 0);
        lv_obj_set_style_text_color(lv_obj_get_child(header, 0), lv_color_hex(0x4FC3F7), 0);
    }
    add_slider(s_panel, SL_SPEED, "Speed", 0, 400);
    add_slider(s_panel, SL_CUSTOM, "Demo param", 0, 100);
    s_param_label = row_name_label(s_row[SL_CUSTOM]);
    s_pause_sw = add_switch(s_panel, "Pause");
    lv_obj_add_event_cb(s_pause_sw, pause_event_cb, LV_EVENT_VALUE_CHANGED, 0);
    s_bg_sw = add_switch(s_panel, "Background");
    lv_obj_add_event_cb(s_bg_sw, bg_event_cb, LV_EVENT_VALUE_CHANGED, 0);

    s_fps_label = make_label(s_panel, "FPS --", lv_color_hex(0x7FD4FF));
    add_button(s_panel, "Reset parameters", reset_event_cb);
    add_button(s_panel, "Hide panel", panel_toggle_cb);

    // floating button shown while the panel is hidden
    s_show_btn = EGL_DEMO_BTN_CREATE(scr);
    lv_obj_set_size(s_show_btn, 64, 32);
    lv_obj_align(s_show_btn, LV_ALIGN_TOP_RIGHT, -8, 8);
    lv_obj_set_style_bg_color(s_show_btn, lv_color_hex(0x1F6FB2), 0);
    lv_obj_set_style_shadow_width(s_show_btn, 0, 0);
    {
        lv_obj_t* label = make_label(s_show_btn, "EGL", lv_color_white());
        lv_obj_center(label);
    }
    lv_obj_add_event_cb(s_show_btn, panel_toggle_cb, LV_EVENT_CLICKED, 0);
    lv_obj_add_flag(s_show_btn, LV_OBJ_FLAG_HIDDEN);

    refresh_controls();
}
//----------------------------------------------------------------------------

//============================================================================
// render timer
//============================================================================
static void render_timer_cb(lv_timer_t* timer_)
{
    egl_demo_ctx* ctx = (egl_demo_ctx*)lv_timer_get_user_data(timer_);
    uint32_t      now = lv_tick_get();
    float         dt  = (float)(now - s_last_tick) * 0.001f;

    s_last_tick = now;
    if (dt <= 0.0f)
        dt = (float)EGL_DEMO_TIMER_PERIOD * 0.001f;

    if (!s_canvas || !s_canvas_buf)
        return;

    egl_demo_render_frame(ctx, dt);

    // the frame buffer was written by the CPU: make sure the data is visible
    // to the display pipeline before LVGL redraws the canvas
#if EGL_DEMO_CANVAS_HAS_DRAW_BUF
    lv_draw_buf_invalidate_cache(s_canvas_buf, 0);
#endif
    lv_obj_invalidate(s_canvas);

    // fps counter
    ++s_fps_frames;
    if (now - s_fps_tick >= 500) {
        uint32_t fps = s_fps_frames * 1000u / (now - s_fps_tick);
        s_fps_frames = 0;
        s_fps_tick   = now;
        if (s_fps_label)
            lv_label_set_text_fmt(s_fps_label, "FPS %u  (%dx%d)", (unsigned)fps, ctx->fb_width, ctx->fb_height);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// public API
//============================================================================
void egl_demo_start(void)
{
    if (!s_initialized || s_timer)
        return;
    s_last_tick  = lv_tick_get();
    s_fps_tick   = s_last_tick;
    s_fps_frames = 0;
    s_timer      = lv_timer_create(render_timer_cb, EGL_DEMO_TIMER_PERIOD, &s_ctx);
}
//----

void egl_demo_stop(void)
{
    if (!s_timer)
        return;
    EGL_DEMO_TIMER_DELETE(s_timer);
    s_timer = 0;
}
//----

int egl_demo_set_demo(int index_)
{
    if (!s_initialized)
        return -1;
    if (egl_demo_render_select(&s_ctx, index_) != 0)
        return -1;
    refresh_controls();
    return 0;
}
//----

int egl_demo_get_demo_count(void)
{
    return egl_demo_scene_count;
}
//----

void egl_demo_init(void)
{
    lv_obj_t* scr;

    // make sure a second call doesn't leak the timer / canvas
    if (s_initialized) {
        egl_demo_stop();
        if (s_canvas) {
            EGL_DEMO_OBJ_DELETE(s_canvas);
            s_canvas = 0;
        }
        canvas_buf_free();
        egl_demo_render_deinit(&s_ctx);
        s_initialized = 0;
    }
    if (!egl_demo_scene_count) {
        lv_obj_t* label = lv_label_create(EGL_DEMO_SCREEN_ACTIVE());
        lv_label_set_text(label, "EGL demo: no demo compiled in");
        lv_obj_center(label);
        return;
    }

    scr = EGL_DEMO_SCREEN_ACTIVE();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x05070C), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    EGL_DEMO_OBJ_REMOVE_FLAG(scr, LV_OBJ_FLAG_SCROLLABLE);

    egl_mem_zero(&s_ctx, sizeof(s_ctx));
    s_ctx.prm.demo_index = 0;
    s_ctx.prm.scale_pct  = 100;

    // first create the canvas (this also initializes the EGL device with the
    // very first demo), then lay out the controls on top of it
    canvas_layout();
    create_panel();

    s_initialized = 1;
    egl_demo_start();
}
//----

// the SDK calls ui_init() from aic_ui_init()
void ui_init(void)
{
    egl_demo_init();
}
//----------------------------------------------------------------------------
