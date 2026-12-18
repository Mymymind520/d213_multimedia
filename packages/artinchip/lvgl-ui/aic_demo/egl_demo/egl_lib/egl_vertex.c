//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_vertex.h"
//----------------------------------------------------------------------------

//============================================================================
// default (missing) vertex attributes
//============================================================================
static egl_vec3f vtx_zero_v3(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    return EGL_V3(0.0f, 0.0f, 0.0f);
}
//----

static egl_vec2f vtx_zero_v2(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    return EGL_V2(0.0f, 0.0f);
}
//----

static void vtx_zero_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    res_->x = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->y = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->z = EGL_V3(0.0f, 0.0f, 0.0f);
}
//----

static void vtx_pn_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    res_->x = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->y = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->z = EGL_V3(0.0f, 0.0f, 0.0f);
}
//----

static void vtx_p48n32_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    res_->x = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->y = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->z = EGL_V3(0.0f, 0.0f, 0.0f);
}
//----

static void vtx_p48n32uv32_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    (void)v_;
    (void)ts_;
    res_->x = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->y = EGL_V3(0.0f, 0.0f, 0.0f);
    res_->z = EGL_V3(0.0f, 0.0f, 0.0f);
}
//----

static void vtx_p48tbn32_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    *res_ = egl_vtx_p48tbn32_get_tbn(v_, ts_);
}
//----

static void vtx_p48tbn32uv32_m33(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_)
{
    *res_ = egl_vtx_p48tbn32uv32_get_tbn(v_, ts_);
}
//----------------------------------------------------------------------------

//============================================================================
// vertex adapters
//============================================================================
const egl_vtx_adapter egl_vtx_adapt_p = {
    egl_vtx_p_get_pos, vtx_zero_v3, vtx_zero_m33, vtx_zero_v2
};
const egl_vtx_adapter egl_vtx_adapt_pn = {
    egl_vtx_pn_get_pos, egl_vtx_pn_get_normal, vtx_pn_m33, vtx_zero_v2
};
const egl_vtx_adapter egl_vtx_adapt_pnu = {
    egl_vtx_pnu_get_pos, egl_vtx_pnu_get_normal, vtx_zero_m33, egl_vtx_pnu_get_uv
};
const egl_vtx_adapter egl_vtx_adapt_p48 = {
    egl_vtx_p48_get_pos, vtx_zero_v3, vtx_zero_m33, vtx_zero_v2
};
const egl_vtx_adapter egl_vtx_adapt_p48n32 = {
    egl_vtx_p48n32_get_pos, egl_vtx_p48n32_get_normal, vtx_p48n32_m33, vtx_zero_v2
};
const egl_vtx_adapter egl_vtx_adapt_p48tbn32 = {
    egl_vtx_p48tbn32_get_pos, egl_vtx_p48tbn32_get_normal, vtx_p48tbn32_m33, vtx_zero_v2
};
const egl_vtx_adapter egl_vtx_adapt_p48n32uv32 = {
    egl_vtx_p48n32uv32_get_pos, egl_vtx_p48n32uv32_get_normal, vtx_p48n32uv32_m33, egl_vtx_p48n32uv32_get_uv
};
const egl_vtx_adapter egl_vtx_adapt_p48tbn32uv32 = {
    egl_vtx_p48tbn32uv32_get_pos, egl_vtx_p48tbn32uv32_get_normal, vtx_p48tbn32uv32_m33, egl_vtx_p48tbn32uv32_get_uv
};
//----------------------------------------------------------------------------
