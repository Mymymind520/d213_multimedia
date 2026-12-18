//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Fast approximations (Newton/integer tricks) for reciprocal, sqrt and rsqrt.
//============================================================================

#ifndef EGL_FAST_MATH_H
#define EGL_FAST_MATH_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_core.h"

// fast reciprocal square root (https://en.wikipedia.org/wiki/Fast_inverse_square_root)
EGL_FINLINE float egl_fast_rsqrt(float v_)
{
    union {
        float    f;
        uint32_t u;
    } v;
    v.f = v_;
    v.u = 0x5f375a86u - (v.u >> 1);
    return v.f;
}
//----

// fast square root
EGL_FINLINE float egl_fast_sqrt(float v_)
{
    union {
        float    f;
        uint32_t u;
    } v;
    v.f = v_;
    v.u = 0x5f375a86u - (v.u >> 1);
    return v_ * v.f;
}
//----

// fast reciprocal
EGL_FINLINE float egl_fast_rcp(float v_)
{
    union {
        float    f;
        uint32_t u;
    } v;
    v.f = v_;
    v.u = 0x5f375a85u - (v.u >> 1);
    return v.f * v.f;
}
//----------------------------------------------------------------------------

#endif  // EGL_FAST_MATH_H
