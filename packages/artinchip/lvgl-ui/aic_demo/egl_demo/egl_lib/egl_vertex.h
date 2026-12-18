//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Default vertex input formats.
//
// In C++ the vertex accessors (get_pos/get_normal/get_tbn/get_uv) are templates
// selected by overload resolution on the vertex type. In C every format gets a
// typed "egl_vtx_<fmt>_get_*()" inline function, and the formats are also
// described by a small egl_vtx_adapter vtable so that format independent
// shaders (e.g. egl_vs_static) can be shared between formats.
//============================================================================

#ifndef EGL_VERTEX_H
#define EGL_VERTEX_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_math.h"

//============================================================================
// transform state (mesh bounding volume used to dequantize 48-bit positions)
//============================================================================
typedef struct egl_vtx_tstate {
    egl_vec3f pos_offset;
    float     pos_scale;
} egl_vtx_tstate;

EGL_FINLINE void egl_vtx_tstate_init(egl_vtx_tstate* ts_, egl_vec3f bvol_pos_, float bvol_rad_)
{
    ts_->pos_offset = bvol_pos_;
    ts_->pos_scale  = bvol_rad_ / 32767.0f;
}
//----------------------------------------------------------------------------

//============================================================================
// vertex formats
//============================================================================
typedef struct egl_vertex_p {
    egl_vec3f pos;
} egl_vertex_p;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p) == 12);

typedef struct egl_vertex_pn {
    egl_vec3f pos;
    egl_vec3f normal;
} egl_vertex_pn;
EGL_STATIC_ASSERT(sizeof(egl_vertex_pn) == 24);

typedef struct egl_vertex_pnu {
    egl_vec3f pos;
    egl_vec3f normal;
    egl_vec2f uv;
} egl_vertex_pnu;
EGL_STATIC_ASSERT(sizeof(egl_vertex_pnu) == 32);

typedef struct egl_vertex_p48 {
    egl_vec3i16 pos;
} egl_vertex_p48;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p48) == 6);

typedef struct egl_vertex_p48n32 {
    egl_vec3i16 pos;
    int8_t     normal[3], dummy;
} egl_vertex_p48n32;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p48n32) == 10);

typedef struct egl_vertex_p48tbn32 {
    egl_vec3i16 pos;
    egl_vec2u16 rot;
} egl_vertex_p48tbn32;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p48tbn32) == 10);

typedef struct egl_vertex_p48n32uv32 {
    egl_vec3i16 pos;
    int8_t     normal[3], dummy;
    egl_vec2i16 uv;
} egl_vertex_p48n32uv32;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p48n32uv32) == 14);

typedef struct egl_vertex_p48tbn32uv32 {
    egl_vec3i16 pos;
    egl_vec2u16 rot;
    egl_vec2i16 uv;
} egl_vertex_p48tbn32uv32;
EGL_STATIC_ASSERT(sizeof(egl_vertex_p48tbn32uv32) == 14);

//============================================================================
// accessors: vertex_p / vertex_pn / vertex_pnu
//============================================================================
EGL_FINLINE egl_vec3f egl_vtx_p_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_p*)v_)->pos;
}
EGL_FINLINE egl_vec3f egl_vtx_pn_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_pn*)v_)->pos;
}
EGL_FINLINE egl_vec3f egl_vtx_pn_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_pn*)v_)->normal;
}
EGL_FINLINE egl_vec3f egl_vtx_pnu_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_pnu*)v_)->pos;
}
EGL_FINLINE egl_vec3f egl_vtx_pnu_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_pnu*)v_)->normal;
}
EGL_FINLINE egl_vec2f egl_vtx_pnu_get_uv(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return ((const egl_vertex_pnu*)v_)->uv;
}

//============================================================================
// accessors: 48-bit quantized position formats
//============================================================================
EGL_FINLINE egl_vec3f egl_vtx_p48_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48* v = (const egl_vertex_p48*)v_;
    egl_vec3f             r;
    r.x = (float)v->pos.x * ts_->pos_scale + ts_->pos_offset.x;
    r.y = (float)v->pos.y * ts_->pos_scale + ts_->pos_offset.y;
    r.z = (float)v->pos.z * ts_->pos_scale + ts_->pos_offset.z;
    return r;
}
EGL_FINLINE egl_vec3f egl_vtx_p48n32_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48n32* v = (const egl_vertex_p48n32*)v_;
    egl_vec3f                r;
    r.x = (float)v->pos.x * ts_->pos_scale + ts_->pos_offset.x;
    r.y = (float)v->pos.y * ts_->pos_scale + ts_->pos_offset.y;
    r.z = (float)v->pos.z * ts_->pos_scale + ts_->pos_offset.z;
    return r;
}
EGL_FINLINE egl_vec3f egl_vtx_p48n32_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48n32* v = (const egl_vertex_p48n32*)v_;
    egl_vec3f                n;
    (void)ts_;
    egl_unpack_s1_vec3(&n, v->normal);
    return n;
}
EGL_FINLINE egl_vec3f egl_vtx_p48tbn32_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48tbn32* v = (const egl_vertex_p48tbn32*)v_;
    egl_vec3f                  r;
    r.x = (float)v->pos.x * ts_->pos_scale + ts_->pos_offset.x;
    r.y = (float)v->pos.y * ts_->pos_scale + ts_->pos_offset.y;
    r.z = (float)v->pos.z * ts_->pos_scale + ts_->pos_offset.z;
    return r;
}
EGL_FINLINE uint32_t egl_vtx_p48tbn32_qrot(const void* v_)
{
    const egl_vertex_p48tbn32* v = (const egl_vertex_p48tbn32*)v_;
    return (uint32_t)v->rot.x | ((uint32_t)v->rot.y << 16);
}
EGL_FINLINE egl_vec3f egl_vtx_p48tbn32_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return egl_dequantize_mat33z_32(egl_vtx_p48tbn32_qrot(v_));
}
EGL_FINLINE egl_mat33f egl_vtx_p48tbn32_get_tbn(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return egl_dequantize_mat33_32(egl_vtx_p48tbn32_qrot(v_));
}
EGL_FINLINE egl_vec3f egl_vtx_p48n32uv32_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48n32uv32* v = (const egl_vertex_p48n32uv32*)v_;
    egl_vec3f                    r;
    r.x = (float)v->pos.x * ts_->pos_scale + ts_->pos_offset.x;
    r.y = (float)v->pos.y * ts_->pos_scale + ts_->pos_offset.y;
    r.z = (float)v->pos.z * ts_->pos_scale + ts_->pos_offset.z;
    return r;
}
EGL_FINLINE egl_vec3f egl_vtx_p48n32uv32_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48n32uv32* v = (const egl_vertex_p48n32uv32*)v_;
    egl_vec3f                    n;
    (void)ts_;
    egl_unpack_s1_vec3(&n, v->normal);
    return n;
}
EGL_FINLINE egl_vec2f egl_vtx_p48n32uv32_get_uv(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48n32uv32* v = (const egl_vertex_p48n32uv32*)v_;
    (void)ts_;
    return EGL_V2((float)v->uv.x / 2048.0f, (float)v->uv.y / 2048.0f);
}
EGL_FINLINE uint32_t egl_vtx_p48tbn32uv32_qrot(const void* v_)
{
    const egl_vertex_p48tbn32uv32* v = (const egl_vertex_p48tbn32uv32*)v_;
    return (uint32_t)v->rot.x | ((uint32_t)v->rot.y << 16);
}
EGL_FINLINE egl_vec3f egl_vtx_p48tbn32uv32_get_pos(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48tbn32uv32* v = (const egl_vertex_p48tbn32uv32*)v_;
    egl_vec3f                      r;
    r.x = (float)v->pos.x * ts_->pos_scale + ts_->pos_offset.x;
    r.y = (float)v->pos.y * ts_->pos_scale + ts_->pos_offset.y;
    r.z = (float)v->pos.z * ts_->pos_scale + ts_->pos_offset.z;
    return r;
}
EGL_FINLINE egl_vec3f egl_vtx_p48tbn32uv32_get_normal(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return egl_dequantize_mat33z_32(egl_vtx_p48tbn32uv32_qrot(v_));
}
EGL_FINLINE egl_mat33f egl_vtx_p48tbn32uv32_get_tbn(const void* v_, const egl_vtx_tstate* ts_)
{
    (void)ts_;
    return egl_dequantize_mat33_32(egl_vtx_p48tbn32uv32_qrot(v_));
}
EGL_FINLINE egl_vec2f egl_vtx_p48tbn32uv32_get_uv(const void* v_, const egl_vtx_tstate* ts_)
{
    const egl_vertex_p48tbn32uv32* v = (const egl_vertex_p48tbn32uv32*)v_;
    (void)ts_;
    return EGL_V2((float)v->uv.x / 2048.0f, (float)v->uv.y / 2048.0f);
}

//============================================================================
// vertex adapters (format independent vertex shaders)
//============================================================================
typedef struct egl_vtx_adapter {
    egl_vec3f (*get_pos)(const void* v_, const egl_vtx_tstate* ts_);
    egl_vec3f (*get_normal)(const void* v_, const egl_vtx_tstate* ts_);
    void (*get_tbn)(egl_mat33f* res_, const void* v_, const egl_vtx_tstate* ts_);
    egl_vec2f (*get_uv)(const void* v_, const egl_vtx_tstate* ts_);
} egl_vtx_adapter;

// adapters with zero (missing) attributes where the format has none
extern const egl_vtx_adapter egl_vtx_adapt_p;
extern const egl_vtx_adapter egl_vtx_adapt_pn;
extern const egl_vtx_adapter egl_vtx_adapt_pnu;
extern const egl_vtx_adapter egl_vtx_adapt_p48;
extern const egl_vtx_adapter egl_vtx_adapt_p48n32;
extern const egl_vtx_adapter egl_vtx_adapt_p48tbn32;
extern const egl_vtx_adapter egl_vtx_adapt_p48n32uv32;
extern const egl_vtx_adapter egl_vtx_adapt_p48tbn32uv32;
//----------------------------------------------------------------------------

#endif  // EGL_VERTEX_H
