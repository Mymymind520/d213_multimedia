//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_rasterizer_psc.h"
//----------------------------------------------------------------------------

// the PSO store rounds the written PSO size to sizeof(size_t), so the base PSC
// must have a compatible alignment
EGL_STATIC_ASSERT((sizeof(egl_psc) & (sizeof(size_t) - 1)) == 0);

//============================================================================
// egl_psc
//============================================================================
void egl_psc_init(egl_psc* psc_, const egl_psc_vtbl* vtbl_, uint16_t total_size_,
                  egl_vs_fn vs_fn_, egl_ps_fn ps_fn_)
{
    egl_mem_zero(psc_, sizeof(*psc_));
    psc_->vtbl = vtbl_;
    psc_->total_size = total_size_;
    // defaults match rasterizer_psc_base of the C++ original
    psc_->rt0_fmt        = (uint8_t)pixfmt_none;
    psc_->rt1_fmt        = (uint8_t)pixfmt_none;
    psc_->rt2_fmt        = (uint8_t)pixfmt_none;
    psc_->rt3_fmt        = (uint8_t)pixfmt_none;
    psc_->blend_rt0      = (uint8_t)blendfunc_opaque;
    psc_->blend_rt1      = (uint8_t)blendfunc_opaque;
    psc_->blend_rt2      = (uint8_t)blendfunc_opaque;
    psc_->blend_rt3      = (uint8_t)blendfunc_opaque;
    psc_->depth_format   = (uint8_t)depthfmt_none;
    psc_->depth_func     = (uint8_t)rstate_depthfunc_less_equal;
    psc_->depth_write    = 1;
    psc_->hiz_test       = 1;
    psc_->hiz_update     = 1;
    psc_->tbfc_mode      = (uint8_t)rstate_tbfc_ccw;
    psc_->bci_mode       = (uint8_t)rstate_bcimode_perspective;
    psc_->vertex_cache   = 1;
    psc_->debug_disable_pixel_depth_test = 0;
    psc_->ptv_pos_type   = (uint8_t)egl_ptvpos_vec4;
    psc_->ptv_size       = (uint16_t)sizeof(egl_vec4f);
    psc_->vin_size       = 0;
    psc_->pso_state_size = 0;
    psc_->vs_fn          = vs_fn_;
    psc_->ps_fn          = ps_fn_;
}
//----

void egl_psc_set_vertex_info(egl_psc* psc_, uint16_t vin_size_, uint16_t ptv_size_, uint8_t ptv_pos_type_)
{
    psc_->vin_size      = vin_size_;
    psc_->ptv_size      = ptv_size_;
    psc_->ptv_pos_type  = ptv_pos_type_;
}
//----

void egl_psc_set_shaders(egl_psc* psc_, const void* vs_state_, size_t vs_size_,
                         const void* ps_state_, size_t ps_size_)
{
    EGL_ASSERT(vs_size_ <= EGL_PSC_VS_STATE_SIZE);
    EGL_ASSERT(ps_size_ <= EGL_PSC_PS_STATE_SIZE);
    if (vs_state_ && vs_size_) {
        egl_mem_copy(psc_->vs_blob, vs_state_, vs_size_);
        psc_->vs_state_offs = (uint16_t)offsetof(egl_psc, vs_blob);
    } else {
        psc_->vs_state_offs = 0;
    }
    if (ps_state_ && ps_size_) {
        egl_mem_copy(psc_->ps_blob, ps_state_, ps_size_);
        psc_->ps_state_offs = (uint16_t)offsetof(egl_psc, ps_blob);
    } else {
        psc_->ps_state_offs = 0;
    }
}
//----

uint8_t egl_psc_hiz_mode(const egl_psc* psc_)
{
#if EGL_BUILDOP_RASTERIZER_HIZ == 1
    if (!psc_->hiz_test)
        return hizmode_none;
    switch ((egl_rstate_depth_func)psc_->depth_func) {
        case rstate_depthfunc_equal:
        case rstate_depthfunc_not_equal: return hizmode_any;
        case rstate_depthfunc_less:
        case rstate_depthfunc_less_equal: return hizmode_max;
        case rstate_depthfunc_greater:
        case rstate_depthfunc_greater_equal: return hizmode_min;
        default: break;
    }
#endif
    return hizmode_none;
}
//----

void egl_ndc_transform(void* ptvs_, uint16_t ptv_size_, uint8_t pos_type_, uint8_t num_vertices_)
{
    uint8_t i;
    // only vec4 clip-space positions need the perspective divide; vec2/vec3
    // positions are expected to already be in normalized device coordinates
    if (pos_type_ != egl_ptvpos_vec4)
        return;
    for (i = 0; i < num_vertices_; ++i) {
        egl_vec4f* p   = (egl_vec4f*)((uint8_t*)ptvs_ + (size_t)i * ptv_size_);
        float      oow = 1.0f / p->w;
        p->x *= oow;
        p->y *= oow;
        p->z *= oow;
        p->w = oow;
    }
}
//----------------------------------------------------------------------------

//============================================================================
// egl_psc_geometry_cluster
//============================================================================
static uint16_t gc_num_clusters(const egl_psc* psc_)
{
    (void)psc_;
    return 1;
}
//----

static const void* gc_cluster(const egl_psc* psc_, egl_rasterizer_local_cluster_index_t idx_)
{
    (void)psc_;
    (void)idx_;
    return 0;
}
//----

static uint8_t gc_num_cluster_vertices(const egl_psc* psc_, const void* cluster_)
{
    (void)cluster_;
    return ((const egl_psc_geometry_cluster*)psc_)->num_vertices;
}
//----

static uint8_t gc_num_cluster_triangles(const egl_psc* psc_, const void* cluster_)
{
    (void)cluster_;
    return ((const egl_psc_geometry_cluster*)psc_)->num_triangles;
}
//----

static void gc_get_pso_state(const egl_psc* psc_, void* state_)
{
    (void)psc_;
    ((egl_psc_geometry_cluster_pso_state*)state_)->dummy = 0;
}
//----

static void gc_bin_cluster(const egl_psc* psc_, egl_rasterizer_tiling* tiling_, const void* state_,
                           egl_rasterizer_dispatch_index_t dispatch_idx_,
                           egl_rasterizer_local_cluster_index_t cluster_idx_)
{
    (void)psc_;
    (void)state_;
    egl_rasterizer_tiling_add_cluster(tiling_, dispatch_idx_, cluster_idx_);
}
//----

static void gc_tform_cluster(const egl_psc* psc_, void* ptvs_, const void* state_, const void* cluster_)
{
    const egl_psc_geometry_cluster* p = (const egl_psc_geometry_cluster*)psc_;
    egl_psc_geometry_cluster_pso_state pso_state;
    egl_vtx_tstate                     ts;
    uint8_t                            i;
    (void)state_;
    (void)cluster_;
    pso_state.dummy = 0;
    ts.pos_offset   = EGL_V3(0.0f, 0.0f, 0.0f);
    ts.pos_scale    = 0.0f;
    for (i = 0; i < p->num_vertices; ++i) {
        p->psc.vs_fn(egl_psc_vs_state(&p->psc),
                     (uint8_t*)ptvs_ + (size_t)i * p->psc.ptv_size,
                     &pso_state, &ts,
                     (const uint8_t*)p->vertices + (size_t)i * p->psc.vin_size,
                     i);
    }
}
//----

static void gc_setup_primitive(const egl_psc* psc_, const void* cluster_, uint8_t prim_idx_, uint8_t vidx_[3])
{
    const egl_psc_geometry_cluster* p    = (const egl_psc_geometry_cluster*)psc_;
    const uint8_t*                  pidx = p->tri_indices + (size_t)prim_idx_ * 3;
    (void)cluster_;
    vidx_[0] = pidx[0];
    vidx_[1] = pidx[1];
    vidx_[2] = pidx[2];
}
//----

static void gc_shade_pixel(const egl_psc* psc_, egl_psout* out_, const void* state_,
                           const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const egl_psc_geometry_cluster*  p = (const egl_psc_geometry_cluster*)psc_;
    egl_psc_geometry_cluster_pso_state pso_state;
    (void)state_;
    pso_state.dummy = 0;
    p->psc.ps_fn(egl_psc_ps_state(&p->psc), out_, &pso_state, v0_, v1_, v2_, bc_, prim_idx_);
}
//----

static const egl_psc_vtbl s_gc_vtbl = {
    gc_num_clusters,
    gc_cluster,
    gc_num_cluster_vertices,
    gc_num_cluster_triangles,
    gc_get_pso_state,
    gc_bin_cluster,
    gc_tform_cluster,
    gc_setup_primitive,
    gc_shade_pixel
};
//----------------------------------------------------------------------------

void egl_psc_geometry_cluster_init(egl_psc_geometry_cluster* pso_, egl_vs_fn vs_fn_, egl_ps_fn ps_fn_)
{
    egl_mem_zero(pso_, sizeof(*pso_));
    egl_psc_init(&pso_->psc, &s_gc_vtbl, (uint16_t)sizeof(*pso_), vs_fn_, ps_fn_);
    pso_->psc.pso_state_size = (uint16_t)sizeof(egl_psc_geometry_cluster_pso_state);
    pso_->psc.ptv_pos_type   = (uint8_t)egl_ptvpos_vec2;
    pso_->psc.ptv_size       = (uint16_t)sizeof(egl_vec2f);
    pso_->psc.depth_format   = (uint8_t)depthfmt_none;
    pso_->psc.vertex_cache   = 0;
    pso_->object_to_proj     = egl_m44_identity();
}
//----

void egl_psc_geometry_cluster_set_geometry(egl_psc_geometry_cluster* pso_, const void* vertices_, uint8_t num_vertices_,
                                           const uint8_t* tri_indices_, uint8_t num_triangles_)
{
    pso_->vertices      = vertices_;
    pso_->tri_indices   = tri_indices_;
    pso_->num_vertices  = num_vertices_;
    pso_->num_triangles = num_triangles_;
}
//----

void egl_psc_geometry_cluster_set_transform(egl_psc_geometry_cluster* pso_, const egl_cameraf* cam_, const egl_tform3f* object_to_world_)
{
    egl_tf3_mul_m44(&pso_->object_to_proj, object_to_world_, &cam_->world_to_proj);
}
//----------------------------------------------------------------------------
