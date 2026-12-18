//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_shaders.h"
#include "egl_mesh.h"
//----------------------------------------------------------------------------

//============================================================================
// ips_color_rgba32
//============================================================================
void egl_ips_color_rgba32_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const egl_ips_color_rgba32* s = (const egl_ips_color_rgba32*)state_;
    (void)x_;
    (void)y_;
    egl_px_set_rgba8(dst_px_, dst_fmt_, s->r, s->g, s->b, s->a);
}
//----------------------------------------------------------------------------

//============================================================================
// ips_texture
//============================================================================
void egl_ips_texture_set(egl_ips_texture* s_, const egl_texture* tex_, int16_t x_, int16_t y_,
                         float scale_x_, float scale_y_, const egl_color_rgbaf* tint_, uint8_t swap_uv_)
{
    s_->tex     = tex_;
    s_->x       = x_;
    s_->y       = y_;
    s_->scale_x = scale_x_;
    s_->scale_y = scale_y_;
    s_->tint    = tint_ ? *tint_ : EGL_RGBA_ONE();
    s_->swap_uv = swap_uv_;
}
//----

void egl_ips_texture_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const egl_ips_texture* s = (const egl_ips_texture*)state_;
    float                  u = ((float)((int32_t)x_ - s->x) + 0.5f) * s->scale_x;
    float                  v = ((float)((int32_t)y_ - s->y) + 0.5f) * s->scale_y;
    egl_color_rgbaf        col;
    egl_vec2f              uv = s->swap_uv ? EGL_V2(v, u) : EGL_V2(u, v);
    egl_sampler2d_sample_rgbaf(&s->sampler, &col, s->tex, uv);
    col = egl_crgba_mul(col, s->tint);
    egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, col.a);
}
//----------------------------------------------------------------------------

//============================================================================
// vs_static
//============================================================================
void egl_vs_static(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                   const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_vs_static_state*       st = (const egl_vs_static_state*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    egl_vs_static_psin*              out = (egl_vs_static_psin*)out_ptv_;
    egl_vec3f                        opos;
    (void)vidx_;
    opos   = st->adapter->get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(opos, 1.0f), &ps->obj_to_proj);
    out->opos = opos;
    out->normal = st->adapter->get_normal(vin_, tstate_);
    st->adapter->get_tbn(&out->tbn, vin_, tstate_);
    out->uv = st->adapter->get_uv(vin_, tstate_);
}
//----------------------------------------------------------------------------

//============================================================================
// vs_static_pos / vs_static_pos_normal
//============================================================================
void egl_vs_static_pos(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                       const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_vs_static_state*        st = (const egl_vs_static_state*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    egl_vs_static_pos_psin*           out = (egl_vs_static_pos_psin*)out_ptv_;
    egl_vec3f                         opos;
    (void)vidx_;
    opos     = st->adapter->get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(opos, 1.0f), &ps->obj_to_proj);
}
//----

void egl_vs_static_pos_normal(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                              const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_vs_static_state*        st = (const egl_vs_static_state*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    egl_vs_static_pos_normal_psin*    out = (egl_vs_static_pos_normal_psin*)out_ptv_;
    egl_vec3f                         opos;
    (void)vidx_;
    opos        = st->adapter->get_pos(vin_, tstate_);
    out->pos    = egl_v4_mul_m44(egl_v4_from_v3(opos, 1.0f), &ps->obj_to_proj);
    out->normal = st->adapter->get_normal(vin_, tstate_);
}
//----------------------------------------------------------------------------
void egl_ps_color_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                       const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const egl_ps_color* s = (const egl_ps_color*)ps_state_;
    (void)pso_state_;
    (void)v0_;
    (void)v1_;
    (void)v2_;
    (void)bc_;
    (void)prim_idx_;
    egl_psout_export_rt0(out_, s->color);
}
//----------------------------------------------------------------------------

//============================================================================
// ps_texture
//============================================================================
void egl_ps_texture_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                         const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const egl_ps_texture*      s  = (const egl_ps_texture*)ps_state_;
    const egl_ps_texture_psin* p0 = (const egl_ps_texture_psin*)v0_;
    const egl_ps_texture_psin* p1 = (const egl_ps_texture_psin*)v1_;
    const egl_ps_texture_psin* p2 = (const egl_ps_texture_psin*)v2_;
    egl_vec2f                  uv;
    egl_px_r32g32b32a32f       smp;
    (void)pso_state_;
    (void)prim_idx_;
    EGL_ASSERT_PEDANTIC(s->tex);
    uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
    uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;
    egl_sampler2d_sample_px(&s->sampler, &smp, pixfmt_r32g32b32a32f, s->tex, uv);
    egl_psout_export_rt0(out_, EGL_RGBA(smp.r, smp.g, smp.b, smp.a));
}
//----------------------------------------------------------------------------
