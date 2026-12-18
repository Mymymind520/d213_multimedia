//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Depth targets, render target blending and the pixel shader output interface
// (rasterizer_pixel_out in the C++ original).
//============================================================================

#ifndef EGL_RASTERIZER_TARGET_H
#define EGL_RASTERIZER_TARGET_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_pixel.h"
#include "egl_rasterizer_config.h"

//============================================================================
// depth format
//============================================================================
typedef enum egl_depth_format {
    depthfmt_none,    // no depth (test always passes, writes do nothing)
    depthfmt_uint8,   // 8-bit depth in range [0, 255]
    depthfmt_uint16,  // 16-bit depth in range [0, 65535]
    depthfmt_float32  // float32 depth in range [0, 1]
} egl_depth_format;

typedef enum egl_clear_depth {
    cleardepth_max,  // clear to maximum depth value
    cleardepth_min   // clear to minimum depth value
} egl_clear_depth;

uint8_t egl_depth_format_pixel_size(egl_depth_format fmt_);

typedef struct egl_rasterizer_depth_target {
    void*            data;
    uint16_t*        hiz_data;
    egl_depth_format format;
} egl_rasterizer_depth_target;

//============================================================================
// depth buffer access (integer where the storage is integer)
//============================================================================
EGL_FINLINE uint16_t egl_depth_read_u16(const void* dbuf_, uint32_t offs_, egl_depth_format fmt_)
{
    if (fmt_ == depthfmt_uint8)
        return (uint16_t)((const uint8_t*)dbuf_)[offs_] * 257u;
    if (fmt_ == depthfmt_uint16)
        return ((const uint16_t*)dbuf_)[offs_];
    return 0;
}
//----

EGL_FINLINE void egl_depth_write_u16(void* dbuf_, uint32_t offs_, egl_depth_format fmt_, uint16_t z_)
{
    if (fmt_ == depthfmt_uint8) {
        ((uint8_t*)dbuf_)[offs_] = (uint8_t)(z_ >> 8);
    } else if (fmt_ == depthfmt_uint16) {
        ((uint16_t*)dbuf_)[offs_] = z_;
    }
}
//----

// depth test functions (same enum as egl_rstate_depth_func)
typedef enum egl_rstate_depth_func {
    rstate_depthfunc_always,
    rstate_depthfunc_never,
    rstate_depthfunc_equal,
    rstate_depthfunc_not_equal,
    rstate_depthfunc_less,
    rstate_depthfunc_less_equal,
    rstate_depthfunc_greater,
    rstate_depthfunc_greater_equal
} egl_rstate_depth_func;

EGL_FINLINE int egl_depth_test_u16(uint8_t func_, uint16_t z_, uint16_t zbuf_)
{
    switch ((egl_rstate_depth_func)func_) {
        case rstate_depthfunc_always: return 1;
        case rstate_depthfunc_never: return 0;
        case rstate_depthfunc_equal: return z_ == zbuf_;
        case rstate_depthfunc_not_equal: return z_ != zbuf_;
        case rstate_depthfunc_less: return z_ < zbuf_;
        case rstate_depthfunc_less_equal: return z_ <= zbuf_;
        case rstate_depthfunc_greater: return z_ > zbuf_;
        case rstate_depthfunc_greater_equal: return z_ >= zbuf_;
    }
    return 1;
}
//----

EGL_FINLINE int egl_depth_test_f(uint8_t func_, float z_, float zbuf_)
{
    switch ((egl_rstate_depth_func)func_) {
        case rstate_depthfunc_always: return 1;
        case rstate_depthfunc_never: return 0;
        case rstate_depthfunc_equal: return z_ == zbuf_;
        case rstate_depthfunc_not_equal: return z_ != zbuf_;
        case rstate_depthfunc_less: return z_ < zbuf_;
        case rstate_depthfunc_less_equal: return z_ <= zbuf_;
        case rstate_depthfunc_greater: return z_ > zbuf_;
        case rstate_depthfunc_greater_equal: return z_ >= zbuf_;
    }
    return 1;
}
//----------------------------------------------------------------------------

//============================================================================
// blend functions
//============================================================================
typedef enum egl_blend_func {
    blendfunc_opaque,       // dst = src
    blendfunc_add,          // dst = min(1, dst+src)
    blendfunc_alpha_blend   // dst = lerp(dst, src, src.a)
} egl_blend_func;

// blend one pixel into the render target in place
void egl_rt_blend(void* dst_px_, egl_pixel_format dst_fmt_, uint8_t blend_,
                  const void* src_px_, egl_pixel_format src_fmt_);

//============================================================================
// rasterizer_pixel_out
//============================================================================
typedef struct egl_psout {
    void*    rts[rasterizer_max_rts];
    uint32_t px_offs;
    uint8_t  rt0_fmt, rt1_fmt, rt2_fmt, rt3_fmt;
    uint8_t  blend_rt0, blend_rt1, blend_rt2, blend_rt3;
} egl_psout;

EGL_INLINE void egl_psout_export_rt_rgbaf(egl_psout* o_, uint8_t rt_idx_, egl_color_rgbaf c_)
{
    egl_px_r32g32b32a32f src;
    uint8_t              fmt;
    src.r = c_.r;
    src.g = c_.g;
    src.b = c_.b;
    src.a = c_.a;
    fmt = rt_idx_ == 0 ? o_->rt0_fmt : (rt_idx_ == 1 ? o_->rt1_fmt : (rt_idx_ == 2 ? o_->rt2_fmt : o_->rt3_fmt));
    egl_rt_blend((uint8_t*)o_->rts[rt_idx_] + (size_t)o_->px_offs * egl_pixfmt_size((egl_pixel_format)fmt),
                 (egl_pixel_format)fmt,
                 rt_idx_ == 0 ? o_->blend_rt0 : (rt_idx_ == 1 ? o_->blend_rt1 : (rt_idx_ == 2 ? o_->blend_rt2 : o_->blend_rt3)),
                 &src, pixfmt_r32g32b32a32f);
}
//----

EGL_INLINE void egl_psout_export_rt_px(egl_psout* o_, uint8_t rt_idx_, const void* px_, egl_pixel_format src_fmt_)
{
    uint8_t fmt = rt_idx_ == 0 ? o_->rt0_fmt : (rt_idx_ == 1 ? o_->rt1_fmt : (rt_idx_ == 2 ? o_->rt2_fmt : o_->rt3_fmt));
    egl_rt_blend((uint8_t*)o_->rts[rt_idx_] + (size_t)o_->px_offs * egl_pixfmt_size((egl_pixel_format)fmt),
                 (egl_pixel_format)fmt,
                 rt_idx_ == 0 ? o_->blend_rt0 : (rt_idx_ == 1 ? o_->blend_rt1 : (rt_idx_ == 2 ? o_->blend_rt2 : o_->blend_rt3)),
                 px_, src_fmt_);
}
//----

EGL_FINLINE void egl_psout_export_rt0(egl_psout* o_, egl_color_rgbaf c_) { egl_psout_export_rt_rgbaf(o_, 0, c_); }
EGL_FINLINE void egl_psout_export_rt1(egl_psout* o_, egl_color_rgbaf c_) { egl_psout_export_rt_rgbaf(o_, 1, c_); }
EGL_FINLINE void egl_psout_export_rt2(egl_psout* o_, egl_color_rgbaf c_) { egl_psout_export_rt_rgbaf(o_, 2, c_); }
EGL_FINLINE void egl_psout_export_rt3(egl_psout* o_, egl_color_rgbaf c_) { egl_psout_export_rt_rgbaf(o_, 3, c_); }
EGL_FINLINE void egl_psout_export_rt0_px(egl_psout* o_, const void* px_, egl_pixel_format f_) { egl_psout_export_rt_px(o_, 0, px_, f_); }
EGL_FINLINE void egl_psout_export_rt1_px(egl_psout* o_, const void* px_, egl_pixel_format f_) { egl_psout_export_rt_px(o_, 1, px_, f_); }
EGL_FINLINE void egl_psout_export_rt2_px(egl_psout* o_, const void* px_, egl_pixel_format f_) { egl_psout_export_rt_px(o_, 2, px_, f_); }
EGL_FINLINE void egl_psout_export_rt3_px(egl_psout* o_, const void* px_, egl_pixel_format f_) { egl_psout_export_rt_px(o_, 3, px_, f_); }
//----------------------------------------------------------------------------

#endif  // EGL_RASTERIZER_TARGET_H
