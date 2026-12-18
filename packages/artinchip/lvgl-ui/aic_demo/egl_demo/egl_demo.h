//============================================================================
// egl_demo.h - EGL (EmberGL) demo entry point
//
// egl_demo_init() builds the whole screen:
//   * an LVGL canvas that owns the frame buffer the EmberGL rasterizer draws
//     into (see egl_device_canvas.c)
//   * a control panel to switch the demo, to change its parameters and to
//     change the render parameters (camera distance / angles / fov, light
//     direction, animation speed, canvas resolution)
//   * an LVGL timer that renders the active demo in a loop
//============================================================================

#ifndef _EGL_DEMO_H
#define _EGL_DEMO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include "lvgl.h"

/* Create the demo UI and start rendering. Hook this up as the application UI
 * entry point (ui_init() below does exactly that). */
void egl_demo_init(void);

/* Stop / restart the render timer (the canvas keeps its last frame). */
void egl_demo_start(void);
void egl_demo_stop(void);

/* Select a demo by index (0..egl_demo_scene_count-1). Returns 0 on success. */
int egl_demo_set_demo(int index);

/* Number of demos that are compiled in. */
int egl_demo_get_demo_count(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
