//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_mesh.h"
//----------------------------------------------------------------------------

EGL_STATIC_ASSERT(offsetof(egl_p3g_header, segs) == 40);
EGL_STATIC_ASSERT(sizeof(egl_p3g_mesh_segment) == 16);
EGL_STATIC_ASSERT(sizeof(egl_p3g_meshlet) == 16);

//============================================================================
// p3g_mesh
//============================================================================
int egl_p3g_mesh_init(egl_p3g_mesh* m_, const void* p3g_file_)
{
    const egl_p3g_header* hdr = (const egl_p3g_header*)p3g_file_;
    uint16_t              flags;

    m_->m_header       = 0;
    m_->m_meshlets     = 0;
    m_->m_meshlet_size = 0;
    EGL_ASSERT(p3g_file_);
    EGL_ASSERT(((size_t)p3g_file_ & 0x3u) == 0);
    EGL_ASSERT(*(const uint32_t*)p3g_file_ == 0x67643370u);  // "p3gd"
    EGL_ASSERT(hdr->file_ver == EGL_P3G_FILE_VER);
    if (*(const uint32_t*)p3g_file_ != 0x67643370u || hdr->file_ver != EGL_P3G_FILE_VER)
        return 0;

    m_->m_header  = hdr;
    m_->m_meshlets = (const uint8_t*)(hdr->segs + hdr->num_segs);
    flags         = hdr->flags;
    m_->m_meshlet_size = (uint8_t)(sizeof(egl_p3g_meshlet) -
                                   ((flags & p3gflag_bvols) ? 0 : 4) -
                                   ((flags & p3gflag_vcones) ? 0 : 4));
    EGL_ASSERT(!(flags & p3gflag_vcones) || (flags & p3gflag_bvols));
    return 1;
}
//----------------------------------------------------------------------------

egl_p3g_sphere3f egl_p3g_mesh_segment_bvol(const egl_p3g_mesh* m_, const egl_p3g_mesh_segment* seg_)
{
    float           mesh_bvol_rad = m_->m_header->mesh_bvol.rad;
    float           rad_scale     = mesh_bvol_rad / 32767.0f;
    egl_p3g_sphere3f bvol;
    bvol.pos.x = (float)seg_->qbvol_pos[0] * rad_scale + m_->m_header->mesh_bvol.pos.x;
    bvol.pos.y = (float)seg_->qbvol_pos[1] * rad_scale + m_->m_header->mesh_bvol.pos.y;
    bvol.pos.z = (float)seg_->qbvol_pos[2] * rad_scale + m_->m_header->mesh_bvol.pos.z;
    bvol.rad   = (float)seg_->qbvol_rad * mesh_bvol_rad / 65535.0f;
    return bvol;
}
//----

const egl_p3g_meshlet* egl_p3g_mesh_meshlet(const egl_p3g_mesh* m_, const egl_p3g_mesh_segment* seg_, uint16_t mlet_idx_)
{
    uint16_t idx;
    EGL_ASSERT_PEDANTIC(mlet_idx_ < m_->m_header->num_mlets);
    idx = (uint16_t)(seg_->mlet_start_idx + mlet_idx_);
    return (const egl_p3g_meshlet*)(m_->m_meshlets + (size_t)idx * m_->m_meshlet_size);
}
//----

egl_p3g_sphere3f egl_p3g_mesh_meshlet_bvol(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_, const egl_p3g_sphere3f* seg_bsphere_)
{
    float            seg_bvol_rad = seg_bsphere_->rad;
    float            rad_scale    = seg_bvol_rad / 127.0f;
    egl_p3g_sphere3f bvol;
    (void)m_;
    bvol.pos.x = (float)l_->qbvol_pos[0] * rad_scale + seg_bsphere_->pos.x;
    bvol.pos.y = (float)l_->qbvol_pos[1] * rad_scale + seg_bsphere_->pos.y;
    bvol.pos.z = (float)l_->qbvol_pos[2] * rad_scale + seg_bsphere_->pos.z;
    bvol.rad   = (float)l_->qbvol_rad * seg_bvol_rad / 255.0f;
    return bvol;
}
//----

egl_p3g_cone3f egl_p3g_mesh_meshlet_vcone(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_)
{
    egl_p3g_cone3f cone;
    (void)m_;
    cone.dir.x = (float)l_->qvcone_dir[0] * (1.0f / 127.0f);
    cone.dir.y = (float)l_->qvcone_dir[1] * (1.0f / 127.0f);
    cone.dir.z = (float)l_->qvcone_dir[2] * (1.0f / 127.0f);
    cone.dot   = (float)l_->qvcone_dot * (1.0f / 127.0f);
    return cone;
}
//----

const uint16_t* egl_p3g_mesh_meshlet_vidx16(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_)
{
    return (const uint16_t*)(((const uint8_t*)m_->m_header) + l_->vidx_offs);
}
//----

const uint32_t* egl_p3g_mesh_meshlet_vidx32(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_)
{
    return (const uint32_t*)(((const uint8_t*)m_->m_header) + l_->vidx_offs);
}
//----

const uint8_t* egl_p3g_mesh_meshlet_tidx(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_)
{
    return ((const uint8_t*)m_->m_header) + l_->tidx_offs;
}
//----------------------------------------------------------------------------

//============================================================================
// psc_p3g_mesh
//============================================================================
static uint16_t p3g_num_clusters(const egl_psc* psc_)
{
    const egl_psc_p3g_mesh* p = (const egl_psc_p3g_mesh*)psc_;
    return p->seg->num_mlets;
}
//----

static const void* p3g_cluster(const egl_psc* psc_, egl_rasterizer_local_cluster_index_t idx_)
{
    const egl_psc_p3g_mesh* p = (const egl_psc_p3g_mesh*)psc_;
    return egl_p3g_mesh_meshlet(p->mesh, p->seg, idx_);
}
//----

static uint8_t p3g_num_cluster_vertices(const egl_psc* psc_, const void* cluster_)
{
    (void)psc_;
    return egl_p3g_meshlet_num_vertices((const egl_p3g_meshlet*)cluster_);
}
//----

static uint8_t p3g_num_cluster_triangles(const egl_psc* psc_, const void* cluster_)
{
    (void)psc_;
    return egl_p3g_meshlet_num_triangles((const egl_p3g_meshlet*)cluster_);
}
//----

static void p3g_get_pso_state(const egl_psc* psc_, void* state_)
{
    const egl_psc_p3g_mesh* p  = (const egl_psc_p3g_mesh*)psc_;
    egl_psc_p3g_mesh_pso_state* s = (egl_psc_p3g_mesh_pso_state*)state_;
    egl_tform3f world_to_object;

    egl_tf3_mul(&s->obj_to_view, &p->obj_to_world, &p->camera->world_to_view);
    egl_tf3_mul_m44(&s->obj_to_proj, &p->obj_to_world, &p->camera->world_to_proj);
    egl_tf3_inv(&world_to_object, &p->obj_to_world);
    s->cam_opos = egl_v3_mul_tf3(egl_cam_world_pos(p->camera), &world_to_object);
    s->meshlet_bvol_scale = sqrtf(egl_max_f(egl_v3_norm2(egl_tf3_x_axis(&p->obj_to_world)),
                                           egl_max_f(egl_v3_norm2(egl_tf3_y_axis(&p->obj_to_world)),
                                                     egl_v3_norm2(egl_tf3_z_axis(&p->obj_to_world)))));
}
//----

static void p3g_bin_cluster(const egl_psc* psc_, egl_rasterizer_tiling* tiling_, const void* state_,
                            egl_rasterizer_dispatch_index_t dispatch_idx_, egl_rasterizer_local_cluster_index_t cluster_idx_)
{
    const egl_psc_p3g_mesh*           p     = (const egl_psc_p3g_mesh*)psc_;
    const egl_psc_p3g_mesh_pso_state* state = (const egl_psc_p3g_mesh_pso_state*)state_;
    const egl_p3g_meshlet*            mlet;
    egl_p3g_sphere3f                  mlet_bvol;
    egl_p3g_sphere3f                  seg_bvol;
    egl_vec3f                         view_pos;
    float                             view_rad;

    mlet      = egl_p3g_mesh_meshlet(p->mesh, p->seg, cluster_idx_);
    seg_bvol  = egl_p3g_mesh_segment_bvol(p->mesh, p->seg);
    mlet_bvol = egl_p3g_mesh_meshlet_bvol(p->mesh, mlet, &seg_bvol);

    // visibility cone culling
    if (egl_p3g_mesh_use_meshlet_vcones(p->mesh)) {
        egl_p3g_cone3f mlet_vcone = egl_p3g_mesh_meshlet_vcone(p->mesh, mlet);
        egl_vec3f      apex      = egl_v3_sub(mlet_bvol.pos, egl_v3_muls(mlet_vcone.dir, mlet_bvol.rad));
        if (egl_v3_dot(mlet_vcone.dir, egl_v3_unit(egl_v3_sub(state->cam_opos, apex))) < mlet_vcone.dot)
            return;
    }

    view_pos = egl_v3_mul_tf3(mlet_bvol.pos, &state->obj_to_view);
    view_rad = mlet_bvol.rad * state->meshlet_bvol_scale;
    egl_rasterizer_tiling_add_cluster_sphere(tiling_, &p->camera->view_to_proj, view_pos, view_rad, dispatch_idx_, cluster_idx_);
}
//----

static void p3g_tform_cluster(const egl_psc* psc_, void* ptvs_, const void* state_, const void* cluster_)
{
    const egl_psc_p3g_mesh*           p     = (const egl_psc_p3g_mesh*)psc_;
    const egl_psc_p3g_mesh_pso_state* state = (const egl_psc_p3g_mesh_pso_state*)state_;
    const egl_p3g_meshlet*            mlet  = (const egl_p3g_meshlet*)cluster_;
    uint8_t                           num_vtx;
    const uint8_t*                    vbuf;
    egl_vtx_tstate                    ts;
    uint8_t                           i;

    num_vtx = egl_p3g_meshlet_num_vertices(mlet);
    vbuf    = (const uint8_t*)egl_p3g_mesh_vertex_buffer(p->mesh);
    egl_vtx_tstate_init(&ts, egl_p3g_mesh_bvol(p->mesh).pos, egl_p3g_mesh_bvol(p->mesh).rad);

    if (egl_p3g_mesh_use_32bit_vidx(p->mesh)) {
        const uint32_t* vibuf = egl_p3g_mesh_meshlet_vidx32(p->mesh, mlet);
        for (i = 0; i < num_vtx; ++i)
            p->psc.vs_fn(egl_psc_vs_state(&p->psc),
                         (uint8_t*)ptvs_ + (size_t)i * p->psc.ptv_size,
                         state, &ts, vbuf + (size_t)vibuf[i] * p->psc.vin_size, i);
    } else {
        const uint16_t* vibuf = egl_p3g_mesh_meshlet_vidx16(p->mesh, mlet);
        for (i = 0; i < num_vtx; ++i)
            p->psc.vs_fn(egl_psc_vs_state(&p->psc),
                         (uint8_t*)ptvs_ + (size_t)i * p->psc.ptv_size,
                         state, &ts, vbuf + (size_t)vibuf[i] * p->psc.vin_size, i);
    }
}
//----

static void p3g_setup_primitive(const egl_psc* psc_, const void* cluster_, uint8_t prim_idx_, uint8_t vidx_[3])
{
    const egl_psc_p3g_mesh* p    = (const egl_psc_p3g_mesh*)psc_;
    const uint8_t*          pidx = egl_p3g_mesh_meshlet_tidx(p->mesh, (const egl_p3g_meshlet*)cluster_) + (size_t)prim_idx_ * 3;
    vidx_[0] = pidx[0];
    vidx_[1] = pidx[1];
    vidx_[2] = pidx[2];
}
//----

static void p3g_shade_pixel(const egl_psc* psc_, egl_psout* out_, const void* state_,
                            const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const egl_psc_p3g_mesh* p = (const egl_psc_p3g_mesh*)psc_;
    p->psc.ps_fn(egl_psc_ps_state(&p->psc), out_, state_, v0_, v1_, v2_, bc_, prim_idx_);
}
//----

static const egl_psc_vtbl s_p3g_vtbl = {
    p3g_num_clusters,
    p3g_cluster,
    p3g_num_cluster_vertices,
    p3g_num_cluster_triangles,
    p3g_get_pso_state,
    p3g_bin_cluster,
    p3g_tform_cluster,
    p3g_setup_primitive,
    p3g_shade_pixel
};
//----------------------------------------------------------------------------

void egl_psc_p3g_mesh_init(egl_psc_p3g_mesh* pso_, egl_vs_fn vs_fn_, egl_ps_fn ps_fn_)
{
    egl_mem_zero(pso_, sizeof(*pso_));
    egl_psc_init(&pso_->psc, &s_p3g_vtbl, (uint16_t)sizeof(*pso_), vs_fn_, ps_fn_);
    pso_->psc.pso_state_size = (uint16_t)sizeof(egl_psc_p3g_mesh_pso_state);
}
//----

void egl_psc_p3g_mesh_set_geometry(egl_psc_p3g_mesh* pso_, const egl_p3g_mesh* m_, uint16_t seg_idx_)
{
    pso_->mesh = m_;
    pso_->seg  = egl_p3g_mesh_get_segment(m_, seg_idx_);
}
//----

void egl_psc_p3g_mesh_set_transform(egl_psc_p3g_mesh* pso_, const egl_cameraf* cam_, const egl_tform3f* object_to_world_)
{
    pso_->camera       = cam_;
    pso_->obj_to_world = *object_to_world_;
}
//----------------------------------------------------------------------------
