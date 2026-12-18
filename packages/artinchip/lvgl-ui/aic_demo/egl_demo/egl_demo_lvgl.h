//============================================================================
// LVGL version compatibility helpers for the EGL demo
//
// The demo is written against the LVGL 9 API (the SDK default) and keeps a
// thin compatibility layer so that it also builds against the LVGL 8 tree.
//============================================================================

#ifndef EGL_DEMO_LVGL_H
#define EGL_DEMO_LVGL_H
//----------------------------------------------------------------------------

#include "lvgl.h"

#if LVGL_VERSION_MAJOR >= 9
/* ---- LVGL 9 ---- */
#define EGL_DEMO_SCREEN_ACTIVE()  lv_screen_active()
#define EGL_DEMO_HOR_RES()        lv_display_get_horizontal_resolution(NULL)
#define EGL_DEMO_VER_RES()        lv_display_get_vertical_resolution(NULL)
#define EGL_DEMO_OBJ_DELETE(o)    lv_obj_delete(o)
#define EGL_DEMO_OBJ_REMOVE_FLAG(o, f) lv_obj_remove_flag((o), (f))
#define EGL_DEMO_OBJ_CLEAR_STATE(o, s) lv_obj_remove_state((o), (s))
#define EGL_DEMO_TIMER_DELETE(t)  lv_timer_delete(t)
#define EGL_DEMO_BTN_CREATE(p)    lv_button_create(p)
#define EGL_DEMO_OBJ_TO_BACKGROUND(o) lv_obj_move_to_index((o), 0)
/* a 32bpp canvas with B,G,R,A byte order; LVGL converts it to the display */
#define EGL_DEMO_CANVAS_CF        LV_COLOR_FORMAT_ARGB8888
#define EGL_DEMO_CANVAS_HAS_DRAW_BUF 1
#else
/* ---- LVGL 8 ---- */
#if LV_COLOR_DEPTH != 32
#error "egl_demo: the LVGL 8 fallback needs LV_COLOR_DEPTH == 32 (canvas_alpha)"
#endif
#define EGL_DEMO_SCREEN_ACTIVE()  lv_scr_act()
#define EGL_DEMO_HOR_RES()        lv_disp_get_hor_res(NULL)
#define EGL_DEMO_VER_RES()        lv_disp_get_ver_res(NULL)
#define EGL_DEMO_OBJ_DELETE(o)    lv_obj_del(o)
#define EGL_DEMO_OBJ_REMOVE_FLAG(o, f) lv_obj_clear_flag((o), (f))
#define EGL_DEMO_OBJ_CLEAR_STATE(o, s) lv_obj_clear_state((o), (s))
#define EGL_DEMO_TIMER_DELETE(t)  lv_timer_del(t)
#define EGL_DEMO_BTN_CREATE(p)    lv_btn_create(p)
#define EGL_DEMO_OBJ_TO_BACKGROUND(o) lv_obj_move_background(o)
#define EGL_DEMO_CANVAS_CF        LV_IMG_CF_TRUE_COLOR_ALPHA
#define EGL_DEMO_CANVAS_HAS_DRAW_BUF 0
#endif

//----------------------------------------------------------------------------

#endif  // EGL_DEMO_LVGL_H
