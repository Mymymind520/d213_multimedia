//============================================================================
// EmberGL-C example 03: MultiDispatch
//
// C port of the original 03_MultiDispatch/src/app.cpp
//
// Dispatches several PSOs (different geometry and different pixel shaders) into
// the same frame. The monkey has two material segments and the torus uses a
// different vertex format ("pn"), which shows how the PSC/PSO interface is
// shared across geometry types.
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"
#include "egl_shaders.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_monkey_2mat_data[] = {
#include "p3g_monkey_2mat.h"
};
static egl_p3g_mesh s_p3g_monkey_2mat;
typedef egl_vertex_p48n32 vtx_monkey_t;

static const EGL_ALIGN(4) uint32_t s_p3g_torus_data[] = {
#include "p3g_torus.h"
};
static egl_p3g_mesh s_p3g_torus;
typedef egl_vertex_pn vtx_torus_t;

//------------------------------------------------------------------------------
// rasterizer memory
//------------------------------------------------------------------------------
enum {
    TILE_W         = 64,
    TILE_H         = 64,
    NUM_TILES      = (EGL_FB_WIDTH + TILE_W - 1) / TILE_W * ((EGL_FB_HEIGHT + TILE_H - 1) / TILE_H),
    NUM_CLUSTERS   = 256,
    NUM_STRIPS     = 256,
    STRIP_CLUSTERS = 32,
    PSOSTORE_SIZE  = 2048,
    VCACHE_SIZE    = 2048,
    PTV_SIZE       = 2048
};

static egl_px_b5g6r5           s_rtile0[TILE_W * TILE_H];
static uint16_t                s_depth_tile[TILE_W * TILE_H];
static uint16_t                s_hiz_tile[TILE_W * TILE_H / rasterizer_hiz_tile_pixels];
static egl_rasterizer_dispatch s_dispatches[8];
static uint32_t                s_pso_store[PSOSTORE_SIZE / 4];
static egl_rasterizer_tile     s_tiles[NUM_TILES];
static uint16_t                s_tile_map[NUM_TILES];
static egl_rasterizer_cluster  s_clusters[NUM_CLUSTERS];
static EGL_ALIGN(4) uint8_t    s_cluster_strips[EGL_CLUSTER_STRIP_SIZE(STRIP_CLUSTERS) * NUM_STRIPS];
static uint32_t                s_ptv_buffer[PTV_SIZE / 4];
static uint32_t                s_vcache[VCACHE_SIZE / 4];
static egl_rasterizer_vertex_cache_offset_t s_vcache_offs[NUM_CLUSTERS];

static egl_rasterizer_memory s_gfx_device_mem = {
    TILE_W, TILE_H,
    tileorder_morton,
    1,
    pixfmt_b5g6r5,
    pixfmt_none,
    pixfmt_none,
    pixfmt_none,
    depthfmt_uint16,
    1,
    8,                 /* max_dispatches */
    PSOSTORE_SIZE,
    256,               /* max_pso_state_size */
    NUM_CLUSTERS,
    NUM_STRIPS,
    STRIP_CLUSTERS,
    PTV_SIZE,
    VCACHE_SIZE,
    0, 0,
    { s_rtile0, 0, 0, 0 },
    s_depth_tile,
    s_hiz_tile,
    s_dispatches,
    s_pso_store,
    s_tiles,
    s_tile_map,
    s_clusters,
    s_cluster_strips,
    s_ptv_buffer,
    s_vcache,
    s_vcache_offs,
    s_pso_store,
    0
};

static egl_gfx_device_t s_gfx_device;
static egl_cameraf      s_camera;

//------------------------------------------------------------------------------
// vs_ndotl
//------------------------------------------------------------------------------
typedef struct vs_ndotl {
    egl_vec3f light_obj_dir;
} vs_ndotl;

typedef struct ps_ndotl_psin {
    egl_vec4f pos;
    float     ndotl;
} ps_ndotl_psin;

static void vs_ndotl_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                          const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const vs_ndotl*                   vs = (const vs_ndotl*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_ndotl_psin*                    out = (ps_ndotl_psin*)out_ptv_;
    (void)vidx_;

    // expects the monkey vertex format; the torus PSO uses egl_vs_static-like
    // access through its own adapter (see below)
    {
        egl_vec3f pos = egl_vtx_p48n32_get_pos(vin_, tstate_);
        out->pos     = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
        out->ndotl   = egl_v3_dot(egl_vtx_p48n32_get_normal(vin_, tstate_), vs->light_obj_dir);
    }
}

// vertex shader for the "pn" torus format
static void vs_ndotl_pn_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                             const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const vs_ndotl*                   vs = (const vs_ndotl*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_ndotl_psin*                    out = (ps_ndotl_psin*)out_ptv_;
    (void)vidx_;

    {
        egl_vec3f pos = egl_vtx_pn_get_pos(vin_, tstate_);
        out->pos     = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
        out->ndotl   = egl_v3_dot(egl_vtx_pn_get_normal(vin_, tstate_), vs->light_obj_dir);
    }
}

//------------------------------------------------------------------------------
// ps_ndotl
//------------------------------------------------------------------------------
typedef struct ps_ndotl {
    egl_color_rgbaf color;
} ps_ndotl;

static void ps_ndotl_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                          const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_ndotl*      ps = (const ps_ndotl*)ps_state_;
    const ps_ndotl_psin* p0 = (const ps_ndotl_psin*)v0_;
    const ps_ndotl_psin* p1 = (const ps_ndotl_psin*)v1_;
    const ps_ndotl_psin* p2 = (const ps_ndotl_psin*)v2_;
    float                ndotl, k;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    k     = egl_abs_f(ndotl);
    egl_psout_export_rt0(out_, EGL_RGBA(ps->color.r * k, ps->color.g * k, ps->color.b * k, ps->color.a * k));
}

//------------------------------------------------------------------------------
// ps_color (simple constant color, uses the library shader)
//------------------------------------------------------------------------------
static void ps_color_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                          const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const egl_ps_color* ps = (const egl_ps_color*)ps_state_;
    (void)pso_state_;
    (void)v0_;
    (void)v1_;
    (void)v2_;
    (void)bc_;
    (void)prim_idx_;
    egl_psout_export_rt0(out_, ps->color);
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh pso_monkey_0, pso_monkey_1, pso_torus;
    vs_ndotl         vs;
    ps_ndotl         ps_nd;
    egl_ps_color     ps_col;
    egl_mat44f       view2proj;
    egl_tform3f      identity;
    egl_vec3f        light_dir;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_p3g_mesh_init(&s_p3g_monkey_2mat, s_p3g_monkey_2mat_data);
    egl_p3g_mesh_init(&s_p3g_torus, s_p3g_torus_data);

    {
        float cam_fov          = 60.0f;
        float cam_aspect_ratio = (float)EGL_FB_WIDTH / (float)EGL_FB_HEIGHT;
        float cam_near_plane   = 0.1f;
        float cam_far_plane    = 100.0f;

        egl_cam_init(&s_camera);
        egl_m44_perspective(&view2proj, cam_fov * EGL_DEG_TO_RAD, cam_aspect_ratio, cam_near_plane, cam_far_plane);
        egl_cam_set_view_to_proj(&s_camera, &view2proj, cam_near_plane, cam_far_plane);
        identity = egl_tf3_identity();
        egl_cam_set_view_to_world(&s_camera, &identity);
    }

    light_dir = egl_v3_unit(EGL_V3(1.0f, 1.0f, -1.0f));

    while (1) {
        egl_vec3f  monkey_pos = EGL_V3(0.0f, 0.0f, 4.0f);
        egl_mat33f monkey_rot = EGL_M33(1.0f, 0.0f, 0.0f,
                                        0.0f, 0.0f, -1.0f,
                                        0.0f, 1.0f, 0.0f);
        egl_tform3f monkey_xform;
        static float s_t = 0.2f;
        float        s_rad = 2.0f;
        float        s_torus_scale = 0.5f;
        egl_mat33f   torus_rot;
        egl_mat33f   torus_rot_scaled;
        egl_tform3f  torus_xform;
        egl_vec3f    torus_pos;

        monkey_xform = egl_tf3_make(&monkey_rot, monkey_pos);

        // --- monkey segment 0: n.l shaded, green
        egl_psc_p3g_mesh_init(&pso_monkey_0, vs_ndotl_exec, ps_ndotl_exec);
        egl_psc_set_vertex_info(&pso_monkey_0.psc, (uint16_t)sizeof(vtx_monkey_t), (uint16_t)sizeof(ps_ndotl_psin), egl_ptvpos_vec4);
        pso_monkey_0.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
        pso_monkey_0.psc.depth_format = (uint8_t)depthfmt_uint16;
        vs.light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&monkey_rot, light_dir));
        ps_nd.color      = EGL_RGBA(0.0f, 1.0f, 0.0f, 0.0f);
        egl_psc_set_shaders(&pso_monkey_0.psc, &vs, sizeof(vs), &ps_nd, sizeof(ps_nd));
        egl_psc_p3g_mesh_set_geometry(&pso_monkey_0, &s_p3g_monkey_2mat, 0);
        egl_psc_p3g_mesh_set_transform(&pso_monkey_0, &s_camera, &monkey_xform);
        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso_monkey_0.psc);

        // --- monkey segment 1 (eyes): constant red
        egl_psc_p3g_mesh_init(&pso_monkey_1, vs_ndotl_exec, ps_color_exec);
        egl_psc_set_vertex_info(&pso_monkey_1.psc, (uint16_t)sizeof(vtx_monkey_t), (uint16_t)sizeof(ps_ndotl_psin), egl_ptvpos_vec4);
        pso_monkey_1.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
        pso_monkey_1.psc.depth_format = (uint8_t)depthfmt_uint16;
        ps_col.color = EGL_RGBA(1.0f, 0.0f, 0.0f, 0.0f);
        egl_psc_set_shaders(&pso_monkey_1.psc, &vs, sizeof(vs), &ps_col, sizeof(ps_col));
        egl_psc_p3g_mesh_set_geometry(&pso_monkey_1, &s_p3g_monkey_2mat, 1);
        egl_psc_p3g_mesh_set_transform(&pso_monkey_1, &s_camera, &monkey_xform);
        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso_monkey_1.psc);

        // --- torus: different vertex format, blue
        s_t += 0.02f;
        egl_m33_set_rotation_xyz(&torus_rot, s_t * 2.2f, s_t * 3.7f, 0.0f);
        torus_rot_scaled = egl_m33_muls(&torus_rot, s_torus_scale);
        torus_pos   = egl_v3_add(monkey_pos, EGL_V3(cosf(s_t) * s_rad, 0.0f, sinf(s_t) * s_rad));
        torus_xform = egl_tf3_make(&torus_rot_scaled, torus_pos);

        egl_psc_p3g_mesh_init(&pso_torus, vs_ndotl_pn_exec, ps_ndotl_exec);
        egl_psc_set_vertex_info(&pso_torus.psc, (uint16_t)sizeof(vtx_torus_t), (uint16_t)sizeof(ps_ndotl_psin), egl_ptvpos_vec4);
        pso_torus.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
        pso_torus.psc.depth_format = (uint8_t)depthfmt_uint16;
        vs.light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&torus_rot, light_dir));
        ps_nd.color      = EGL_RGBA(0.0f, 0.0f, 1.0f, 0.0f);
        egl_psc_set_shaders(&pso_torus.psc, &vs, sizeof(vs), &ps_nd, sizeof(ps_nd));
        egl_psc_p3g_mesh_set_geometry(&pso_torus, &s_p3g_torus, 0);
        egl_psc_p3g_mesh_set_transform(&pso_torus, &s_camera, &torus_xform);
        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso_torus.psc);

        egl_graphics_device_commit(&s_gfx_device);
    }
}
//----------------------------------------------------------------------------
