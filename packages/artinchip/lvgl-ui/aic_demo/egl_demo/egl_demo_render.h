//============================================================================
// EGL demo render context
//
// Ties the EmberGL rasterizer to the LVGL canvas device and owns everything
// that is shared by the demos: camera, light, animation time, the rasterizer
// memory configuration and the "composite over a background" tile shader.
//
// Every demo (the ports of the EmberGL examples) only implements a
// egl_demo_scene: init/deinit of its assets plus one render callback. All
// render parameters (camera distance / angles / fov, light direction, speed)
// are stored in the context, so the UI controls work for every demo without
// the demo having to care about them.
//============================================================================

#ifndef EGL_DEMO_RENDER_H
#define EGL_DEMO_RENDER_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_demo_config.h"
#include "egl_device_canvas.h"
#include "egl_math.h"
#include "egl_mesh.h"
#include "egl_texture.h"
#include "egl_shaders.h"

// the canvas is a 32bpp buffer with B,G,R,A byte order, which is exactly what
// LVGL uses for LV_COLOR_FORMAT_ARGB8888 (XRGB8888 as well)
#define EGL_DEMO_FB_FORMAT pixfmt_b8g8r8a8

//============================================================================
// render parameters (driven by the control panel)
//============================================================================
typedef struct egl_demo_params {
    int32_t demo_index;  // index into egl_demo_scenes[]
    float   cam_dist;    // distance of the orbit camera to the origin
    float   cam_yaw;     // orbit yaw, degrees
    float   cam_pitch;   // orbit pitch, degrees
    float   cam_fov;     // horizontal field of view, degrees
    float   light_az;    // light azimuth, degrees
    float   light_el;    // light elevation, degrees
    float   speed;       // animation speed multiplier (0..4)
    float   custom;      // demo specific parameter, 0..100 (see scene.param_name)
    int32_t scale_pct;   // canvas resolution, percent of the available area
    uint8_t paused;      // freeze the animation
    uint8_t show_bg;     // draw the gradient background instead of black
} egl_demo_params;

//============================================================================
// scene
//============================================================================
typedef struct egl_demo_ctx egl_demo_ctx;

typedef struct egl_demo_scene {
    const char* name;          // shown in the demo selector
    const char* param_name;    // name of the demo parameter, 0 if it has none
    float       param_default; // initial value of egl_demo_params::custom (0..100)
    uint8_t     uses_camera;   // 3D demo: the camera controls have an effect
    uint8_t     uses_light;    // lit demo: the light controls have an effect
    float       default_dist;  // orbit camera distance used when the demo starts
    float       near_plane;
    float       far_plane;
    // rasterizer memory this demo needs (see egl_rasterizer_memory)
    egl_rasterizer_memory* mem;
    int  (*init)(egl_demo_ctx* ctx);
    void (*render)(egl_demo_ctx* ctx);
    void (*deinit)(egl_demo_ctx* ctx);
} egl_demo_scene;

//============================================================================
// render context
//============================================================================
struct egl_demo_ctx {
    egl_graphics_device_canvas dev;
    egl_cameraf                cam;
    egl_mat44f                 view2proj;
    egl_tform3f                view2world;
    egl_vec3f                  light_dir;  // world space, unit length
    egl_demo_params            prm;
    const egl_demo_scene*      scene;
    int                        fb_width, fb_height;
    float                      frame_time;  // animation time in seconds
    float                      near_plane, far_plane;
    uint32_t                   frame_index;
    uint8_t                    ready;
};

//============================================================================
// scene registry (defined in egl_demo_render.c)
//============================================================================
extern const egl_demo_scene* const egl_demo_scenes[];
extern const int                   egl_demo_scene_count;

// shared rasterizer memory of the 3D demos: 64x64px tiles, 16bpp depth
extern egl_rasterizer_memory egl_demo_mem_shared;

//============================================================================
// renderer entry points
//============================================================================
// bind the context to a 32bpp frame buffer and bring up the first demo
int  egl_demo_render_init(egl_demo_ctx* ctx, void* fb, uint32_t stride, int width, int height);
void egl_demo_render_deinit(egl_demo_ctx* ctx);
// canvas resized: the rasterizer is reconfigured for the new size
int  egl_demo_render_resize(egl_demo_ctx* ctx, void* fb, uint32_t stride, int width, int height);
// switch to another demo (0 <= index < egl_demo_scene_count)
int  egl_demo_render_select(egl_demo_ctx* ctx, int index);
// render one frame; dt is the elapsed time in seconds
void egl_demo_render_frame(egl_demo_ctx* ctx, float dt);
// reset all render parameters of the active demo to their defaults
void egl_demo_render_reset_params(egl_demo_ctx* ctx);
// recompute egl_demo_ctx::cam from the parameters
void egl_demo_render_update_camera(egl_demo_ctx* ctx);

//============================================================================
// helpers shared by the demo implementations
//============================================================================
// submit the rasterized tiles, compositing them over the demo background.
// src_fmt is the render target format used by the PSOs of this frame.
void egl_demo_commit(egl_demo_ctx* ctx, egl_pixel_format src_fmt);
// fill the whole canvas with the demo background (immediate mode, no rasterizer)
void egl_demo_draw_background(egl_demo_ctx* ctx);
// background gradient color at screen row y
void egl_demo_bg_color(float* r, float* g, float* b, int y, int height);

// object to world transform without a rotation (position only)
EGL_INLINE egl_tform3f egl_demo_tf3_translate(float x, float y, float z)
{
    egl_mat33f rot = egl_m33_identity();
    return egl_tf3_make(&rot, EGL_V3(x, y, z));
}
//----------------------------------------------------------------------------

#endif  // EGL_DEMO_RENDER_H
