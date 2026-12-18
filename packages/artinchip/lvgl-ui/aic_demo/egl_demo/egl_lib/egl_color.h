//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Color types and operations. The C++ original has color_rgb<T>/color_rgba<T>
// for every scalar type; the port provides the two float variants used by the
// renderer (color_rgbf for HDR/lighting math, color_rgbaf for the pipeline).
//============================================================================

#ifndef EGL_COLOR_H
#define EGL_COLOR_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_math.h"

//============================================================================
// color types
//============================================================================
typedef struct egl_color_rgbf {
    float r, g, b;
} egl_color_rgbf;

typedef struct egl_color_rgbaf {
    float r, g, b, a;
} egl_color_rgbaf;

#define EGL_RGB(r__, g__, b__) ((egl_color_rgbf){(r__), (g__), (b__)})
#define EGL_RGBA(r__, g__, b__, a__) ((egl_color_rgbaf){(r__), (g__), (b__), (a__)})
#define EGL_RGB_ONE() EGL_RGB(1.0f, 1.0f, 1.0f)
#define EGL_RGB_ZERO() EGL_RGB(0.0f, 0.0f, 0.0f)
#define EGL_RGBA_ONE() EGL_RGBA(1.0f, 1.0f, 1.0f, 1.0f)
#define EGL_RGBA_ZERO() EGL_RGBA(0.0f, 0.0f, 0.0f, 0.0f)

//============================================================================
// color_rgbf
//============================================================================
EGL_FINLINE egl_color_rgbf egl_crgb_make(float r_, float g_, float b_) { egl_color_rgbf c; c.r = r_; c.g = g_; c.b = b_; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_splat(float v_) { egl_color_rgbf c; c.r = c.g = c.b = v_; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_add(egl_color_rgbf a_, egl_color_rgbf b_) { egl_color_rgbf c; c.r = a_.r + b_.r; c.g = a_.g + b_.g; c.b = a_.b + b_.b; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_sub(egl_color_rgbf a_, egl_color_rgbf b_) { egl_color_rgbf c; c.r = a_.r - b_.r; c.g = a_.g - b_.g; c.b = a_.b - b_.b; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_mul(egl_color_rgbf a_, egl_color_rgbf b_) { egl_color_rgbf c; c.r = a_.r * b_.r; c.g = a_.g * b_.g; c.b = a_.b * b_.b; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_muls(egl_color_rgbf a_, float s_) { egl_color_rgbf c; c.r = a_.r * s_; c.g = a_.g * s_; c.b = a_.b * s_; return c; }
EGL_FINLINE egl_color_rgbf egl_crgb_lerp(egl_color_rgbf a_, egl_color_rgbf b_, float t_)
{
    egl_color_rgbf c;
    c.r = egl_lerp(a_.r, b_.r, t_);
    c.g = egl_lerp(a_.g, b_.g, t_);
    c.b = egl_lerp(a_.b, b_.b, t_);
    return c;
}
EGL_FINLINE egl_color_rgbf egl_crgb_sat(egl_color_rgbf a_)
{
    egl_color_rgbf c;
    c.r = egl_sat(a_.r);
    c.g = egl_sat(a_.g);
    c.b = egl_sat(a_.b);
    return c;
}
EGL_FINLINE egl_color_rgbaf egl_crgb_to_rgba(egl_color_rgbf a_, float alpha_)
{
    egl_color_rgbaf c;
    c.r = a_.r;
    c.g = a_.g;
    c.b = a_.b;
    c.a = alpha_;
    return c;
}

//============================================================================
// color_rgbaf
//============================================================================
EGL_FINLINE egl_color_rgbaf egl_crgba_make(float r_, float g_, float b_, float a_) { egl_color_rgbaf c; c.r = r_; c.g = g_; c.b = b_; c.a = a_; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_splat(float v_) { egl_color_rgbaf c; c.r = c.g = c.b = c.a = v_; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_add(egl_color_rgbaf a_, egl_color_rgbaf b_) { egl_color_rgbaf c; c.r = a_.r + b_.r; c.g = a_.g + b_.g; c.b = a_.b + b_.b; c.a = a_.a + b_.a; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_sub(egl_color_rgbaf a_, egl_color_rgbaf b_) { egl_color_rgbaf c; c.r = a_.r - b_.r; c.g = a_.g - b_.g; c.b = a_.b - b_.b; c.a = a_.a - b_.a; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_mul(egl_color_rgbaf a_, egl_color_rgbaf b_) { egl_color_rgbaf c; c.r = a_.r * b_.r; c.g = a_.g * b_.g; c.b = a_.b * b_.b; c.a = a_.a * b_.a; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_muls(egl_color_rgbaf a_, float s_) { egl_color_rgbaf c; c.r = a_.r * s_; c.g = a_.g * s_; c.b = a_.b * s_; c.a = a_.a * s_; return c; }
EGL_FINLINE egl_color_rgbaf egl_crgba_lerp(egl_color_rgbaf a_, egl_color_rgbaf b_, float t_)
{
    egl_color_rgbaf c;
    c.r = egl_lerp(a_.r, b_.r, t_);
    c.g = egl_lerp(a_.g, b_.g, t_);
    c.b = egl_lerp(a_.b, b_.b, t_);
    c.a = egl_lerp(a_.a, b_.a, t_);
    return c;
}
EGL_FINLINE egl_color_rgbaf egl_crgba_sat(egl_color_rgbaf a_)
{
    egl_color_rgbaf c;
    c.r = egl_sat(a_.r);
    c.g = egl_sat(a_.g);
    c.b = egl_sat(a_.b);
    c.a = egl_sat(a_.a);
    return c;
}
EGL_FINLINE egl_color_rgbf egl_crgba_to_rgb(egl_color_rgbaf a_)
{
    egl_color_rgbf c;
    c.r = a_.r;
    c.g = a_.g;
    c.b = a_.b;
    return c;
}
//----------------------------------------------------------------------------

#endif  // EGL_COLOR_H
