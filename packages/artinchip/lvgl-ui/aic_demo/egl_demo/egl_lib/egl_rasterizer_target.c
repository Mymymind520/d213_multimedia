//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_rasterizer_target.h"
//----------------------------------------------------------------------------

//============================================================================
// depth_format_pixel_size
//============================================================================
uint8_t egl_depth_format_pixel_size(egl_depth_format fmt_)
{
    switch (fmt_) {
        case depthfmt_none: return 0;
        case depthfmt_uint8: return 1;
        case depthfmt_uint16: return 2;
        case depthfmt_float32: return 4;
    }
    EGL_ERROR_NOT_IMPL();
    return 0;
}
//----------------------------------------------------------------------------

//============================================================================
// egl_rt_blend
//============================================================================
void egl_rt_blend(void* dst_px_, egl_pixel_format dst_fmt_, uint8_t blend_,
                  const void* src_px_, egl_pixel_format src_fmt_)
{
    if (blend_ == blendfunc_opaque) {
        egl_px_copy(dst_px_, dst_fmt_, src_px_, src_fmt_);
        return;
    }
    {
        egl_color_rgbaf dst, src;
        egl_px_get_rgbaf(dst_px_, dst_fmt_, &dst);
        egl_px_get_rgbaf(src_px_, src_fmt_, &src);
        if (blend_ == blendfunc_add) {
            dst.r = egl_min_f(1.0f, dst.r + src.r);
            dst.g = egl_min_f(1.0f, dst.g + src.g);
            dst.b = egl_min_f(1.0f, dst.b + src.b);
            dst.a = egl_min_f(1.0f, dst.a + src.a);
        } else {
            dst.r = egl_lerp(dst.r, src.r, src.a);
            dst.g = egl_lerp(dst.g, src.g, src.a);
            dst.b = egl_lerp(dst.b, src.b, src.a);
            dst.a = egl_lerp(dst.a, src.a, src.a);
        }
        egl_px_set_rgbaf(dst_px_, dst_fmt_, dst.r, dst.g, dst.b, dst.a);
    }
}
//----------------------------------------------------------------------------
