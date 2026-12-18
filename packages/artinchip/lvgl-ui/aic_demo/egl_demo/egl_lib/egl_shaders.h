//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Reusable shaders (vs_static, ps_color, ps_texture) and immediate mode
// shaders (ips_color_rgba32, ips_texture).
//============================================================================

#ifndef EGL_SHADERS_H
#define EGL_SHADERS_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_texture.h"
#include "egl_rasterizer.h"
#include "egl_device.h"
#include "egl_vertex.h"

//============================================================================
// ips_color_rgba32
//============================================================================
// immediate mode shader that fills with a constant color
typedef struct egl_ips_color_rgba32 {
    uint8_t r, g, b, a;
} egl_ips_color_rgba32;

void egl_ips_color_rgba32_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_);

EGL_INLINE void egl_ips_color_rgba32_set(egl_ips_color_rgba32* s_, uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_)
{
    s_->r = r_;
    s_->g = g_;
    s_->b = b_;
    s_->a = a_;
}
//----

EGL_INLINE egl_ips egl_ips_make_color(egl_ips_color_rgba32* s_)
{
    egl_ips ips;
    ips.exec  = egl_ips_color_rgba32_exec;
    ips.state = s_;
    return ips;
}

//============================================================================
// ips_texture
//============================================================================
// immediate mode shader that draws a texture into a rectangle.
// swap_uv replicates the C++ "ips_texture<Sampler, true>" variant.
typedef struct egl_ips_texture {
    const egl_texture* tex;
    int16_t            x, y;
    float              scale_x, scale_y;
    egl_color_rgbaf    tint;
    egl_sampler2d      sampler;
    uint8_t            swap_uv;
} egl_ips_texture;

void egl_ips_texture_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_);
void egl_ips_texture_set(egl_ips_texture* s_, const egl_texture* tex_, int16_t x_, int16_t y_,
                         float scale_x_, float scale_y_, const egl_color_rgbaf* tint_, uint8_t swap_uv_);
EGL_INLINE egl_ips egl_ips_make_texture(egl_ips_texture* s_)
{
    egl_ips ips;
    ips.exec  = egl_ips_texture_exec;
    ips.state = s_;
    return ips;
}

//============================================================================
// vs_static
//============================================================================
// Vertex shader that outputs position, object position, TBN, normal and uv.
// It works with any vertex format through an egl_vtx_adapter and expects the
// PSO state of egl_psc_p3g_mesh (which provides obj_to_proj).
typedef struct egl_vs_static_psin {
    egl_vec4f  pos;
    egl_vec3f  opos;
    egl_mat33f tbn;
    egl_vec3f  normal;
    egl_vec2f  uv;
} egl_vs_static_psin;

typedef struct egl_vs_static_state {
    const egl_vtx_adapter* adapter;
} egl_vs_static_state;

void egl_vs_static(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                   const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_);

// PTV with only the clip-space position (for constant color pixel shaders)
typedef struct egl_vs_static_pos_psin {
    egl_vec4f pos;
} egl_vs_static_pos_psin;

void egl_vs_static_pos(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                       const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_);

// PTV with the clip-space position and the object space normal
typedef struct egl_vs_static_pos_normal_psin {
    egl_vec4f pos;
    egl_vec3f normal;
} egl_vs_static_pos_normal_psin;

void egl_vs_static_pos_normal(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                              const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_);

//============================================================================
// ps_color
//============================================================================
typedef struct egl_ps_color {
    egl_color_rgbaf color;
} egl_ps_color;

void egl_ps_color_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                       const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_);

//============================================================================
// ps_texture
//============================================================================
typedef struct egl_ps_texture_psin {
    egl_vec4f pos;
    egl_vec2f uv;
} egl_ps_texture_psin;

typedef struct egl_ps_texture {
    const egl_texture* tex;
    egl_sampler2d      sampler;
} egl_ps_texture;

void egl_ps_texture_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                         const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_);
//----------------------------------------------------------------------------

#endif  // EGL_SHADERS_H
