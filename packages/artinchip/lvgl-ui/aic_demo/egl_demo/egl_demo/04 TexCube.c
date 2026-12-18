//============================================================================
// EmberGL-C example 04: TexCube
//
// C port of the original 04_TexCube/src/app.cpp
//
// Renders a rotating textured cube. This shows texture sampling inside a pixel
// shader, interpolated (perspective correct) texture coordinates and the
// vertex format with uv coordinates.
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"
#include "egl_texture.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_cube_data[] = {
#include "p3g_cube.h"
};
static egl_p3g_mesh s_p3g_cube;
typedef egl_vertex_p48n32uv32 vtx_cube_t;

static const EGL_ALIGN(4) uint32_t s_ptx_smiley_data[] = {
#include "ptx_smiley.h"
};
static egl_texture s_tex_smiley;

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
    PSOSTORE_SIZE  = 4096,
    VCACHE_SIZE    = 4096,
    PTV_SIZE       = 2048
};

static egl_px_b5g6r5           s_rtile0[TILE_W * TILE_H];
static uint16_t                s_depth_tile[TILE_W * TILE_H];
static uint16_t                s_hiz_tile[TILE_W * TILE_H / rasterizer_hiz_tile_pixels];
static egl_rasterizer_dispatch s_dispatches[4];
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
    4,
    PSOSTORE_SIZE,
    256,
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
// vs_uv
//------------------------------------------------------------------------------
typedef struct ps_tex_psin {
    egl_vec4f pos;
    egl_vec2f uv;
} ps_tex_psin;

static void vs_uv_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                       const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_psc_p3g_mesh_pso_state* ps  = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_tex_psin*                      out = (ps_tex_psin*)out_ptv_;
    egl_vec3f                         pos;
    (void)vs_state_;
    (void)vidx_;

    pos      = egl_vtx_p48n32uv32_get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    out->uv  = egl_vtx_p48n32uv32_get_uv(vin_, tstate_);
}

//------------------------------------------------------------------------------
// ps_tex
//------------------------------------------------------------------------------
typedef struct ps_tex {
    const egl_texture* tex;
    egl_sampler2d      sampler;
} ps_tex;

static void ps_tex_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                        const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_tex*      ps = (const ps_tex*)ps_state_;
    const ps_tex_psin* p0 = (const ps_tex_psin*)v0_;
    const ps_tex_psin* p1 = (const ps_tex_psin*)v1_;
    const ps_tex_psin* p2 = (const ps_tex_psin*)v2_;
    egl_vec2f          uv;
    egl_px_r32g32b32a32f res;
    (void)pso_state_;
    (void)prim_idx_;

    uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
    uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;

    egl_sampler2d_sample_px(&ps->sampler, &res, pixfmt_r32g32b32a32f, ps->tex, uv);
    egl_psout_export_rt0(out_, EGL_RGBA(res.r, res.g, res.b, res.a));
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh pso;
    ps_tex           ps;
    egl_mat44f       view2proj;
    egl_tform3f      identity;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_p3g_mesh_init(&s_p3g_cube, s_p3g_cube_data);
    egl_texture_init(&s_tex_smiley, s_ptx_smiley_data);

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

    egl_psc_p3g_mesh_init(&pso, vs_uv_exec, ps_tex_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_cube_t), (uint16_t)sizeof(ps_tex_psin), egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
    pso.psc.depth_format = (uint8_t)depthfmt_uint16;
    pso.psc.bci_mode     = (uint8_t)rstate_bcimode_perspective;

    ps.tex = &s_tex_smiley;
    egl_sampler2d_init(&ps.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_wrap);
    egl_psc_set_shaders(&pso.psc, 0, 0, &ps, sizeof(ps));

    while (1) {
        static float s_rot_x = -0.8f, s_rot_y = -0.7f;
        egl_vec3f    obj_pos = EGL_V3(0.0f, 0.0f, 8.0f);
        egl_mat33f   obj_rot;
        egl_tform3f  obj_to_world;

        egl_m33_set_rotation_xyz(&obj_rot, s_rot_x, s_rot_y, 0.0f);
        s_rot_x += 0.0123f;
        s_rot_y += 0.0321f;
        obj_to_world = egl_tf3_make(&obj_rot, obj_pos);

        egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_cube, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &obj_to_world);

        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
        egl_graphics_device_commit(&s_gfx_device);
    }
}
//----------------------------------------------------------------------------
