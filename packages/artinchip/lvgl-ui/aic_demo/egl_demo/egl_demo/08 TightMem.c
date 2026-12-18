//============================================================================
// EmberGL-C example 08: TightMem
//
// C port of the original 08_TightMem/src/app.cpp
//
// Renders a torus with the smallest possible rasterizer memory footprint:
//   * 8bpp depth buffer (fits the tuned near/far planes)
//   * Hi-Z disabled
//   * 8bpp single channel intermediate render target (pixfmt_r8)
//   * 32x32px tiles and linear tile order
//   * 32 vertices per cluster and no v-cache / no DMA
// A tile shader converts the red channel image to grayscale on transfer.
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_torus_data[] = {
#include "p3g_torus.h"
};
static egl_p3g_mesh s_p3g_torus;
typedef egl_vertex_p48n32 vtx_torus_t;

//------------------------------------------------------------------------------
// rasterizer memory
//------------------------------------------------------------------------------
enum {
    TILE_W         = 32,
    TILE_H         = 32,
    NUM_TILES      = (EGL_FB_WIDTH + TILE_W - 1) / TILE_W * ((EGL_FB_HEIGHT + TILE_H - 1) / TILE_H),
    NUM_CLUSTERS   = 8,
    NUM_STRIPS     = 12,
    STRIP_CLUSTERS = 8,
    PSOSTORE_SIZE  = 256,
    PTV_SIZE       = 32 * 20
};

static egl_px_r8               s_rtile0[TILE_W * TILE_H];
static uint8_t                 s_depth_tile[TILE_W * TILE_H];
static egl_rasterizer_dispatch s_dispatches[1];
static uint32_t                s_pso_store[PSOSTORE_SIZE / 4];
static egl_rasterizer_tile     s_tiles[NUM_TILES];
static egl_rasterizer_cluster  s_clusters[NUM_CLUSTERS];
static EGL_ALIGN(4) uint8_t    s_cluster_strips[EGL_CLUSTER_STRIP_SIZE(STRIP_CLUSTERS) * NUM_STRIPS];
static uint32_t                s_ptv_buffer[PTV_SIZE / 4];
static uint32_t                s_vcache[1];
static egl_rasterizer_vertex_cache_offset_t s_vcache_offs[1];

static egl_rasterizer_memory s_gfx_device_mem = {
    TILE_W, TILE_H,
    tileorder_linear,  /* linear order saves the tile map */
    1,
    pixfmt_r8,         /* 8bpp intermediate color */
    pixfmt_none,
    pixfmt_none,
    pixfmt_none,
    depthfmt_uint8,    /* 8bpp depth */
    0,                 /* depth_hiz disabled */
    1,
    PSOSTORE_SIZE,
    128,
    NUM_CLUSTERS,
    NUM_STRIPS,
    STRIP_CLUSTERS,
    PTV_SIZE,
    0,                 /* no v-cache */
    0, 0,
    { s_rtile0, 0, 0, 0 },
    s_depth_tile,
    0,                 /* no hi-z */
    s_dispatches,
    s_pso_store,
    s_tiles,
    0,                 /* no tile map (linear order) */
    s_clusters,
    s_cluster_strips,
    s_ptv_buffer,
    s_vcache,
    s_vcache_offs,
    s_pso_store,
    0
};

static egl_gfx_device_t s_gfx_device;
static egl_cameraf      s_cam;

//------------------------------------------------------------------------------
// vs_simple_ndotl
//------------------------------------------------------------------------------
typedef struct ps_simple_ndotl_psin {
    egl_vec4f pos;
    float     ndotl;
} ps_simple_ndotl_psin;

static void vs_simple_ndotl_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                                 const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_psc_p3g_mesh_pso_state* ps  = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_simple_ndotl_psin*             out = (ps_simple_ndotl_psin*)out_ptv_;
    egl_vec3f                         pos;
    (void)vs_state_;
    (void)vidx_;

    pos      = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    out->ndotl = egl_v3_dot(egl_vtx_p48n32_get_normal(vin_, tstate_), EGL_V3(0.577f, 0.577f, -0.577f));
}

//------------------------------------------------------------------------------
// ps_simple_ndotl
//------------------------------------------------------------------------------
static void ps_simple_ndotl_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                 const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_simple_ndotl_psin* p0 = (const ps_simple_ndotl_psin*)v0_;
    const ps_simple_ndotl_psin* p1 = (const ps_simple_ndotl_psin*)v1_;
    const ps_simple_ndotl_psin* p2 = (const ps_simple_ndotl_psin*)v2_;
    float                       ndotl;
    (void)ps_state_;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    egl_psout_export_rt0(out_, EGL_RGBA(egl_abs_f(ndotl), 0.0f, 0.0f, 0.0f));
}

//------------------------------------------------------------------------------
// ts_red_as_grayscale
//
// Converts the intermediate red channel (8bpp) to a grayscale display pixel.
//------------------------------------------------------------------------------
static void ts_red_as_grayscale_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                                     const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                                     size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    uint8_t v = ((const uint8_t*)rts_[0])[src_px_offs_];
    (void)state_;
    (void)dt_;
    (void)x_;
    (void)y_;
    egl_px_set_rgba8(dst_px_, dst_fmt_, v, v, v, 0);
}

static egl_tile_shader s_tshader_gray = {
    ts_red_as_grayscale_exec,
    0
};
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh pso;
    egl_mat44f       view2proj;
    egl_tform3f      identity;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_p3g_mesh_init(&s_p3g_torus, s_p3g_torus_data);

    {
        const float cam_fov          = 60.0f;
        const float cam_aspect_ratio = (float)EGL_FB_WIDTH / (float)EGL_FB_HEIGHT;
        const float cam_near_plane   = 5.0f;   /* tuned for 8bpp depth precision */
        const float cam_far_plane    = 20.0f;

        egl_cam_init(&s_cam);
        egl_m44_perspective(&view2proj, cam_fov * EGL_DEG_TO_RAD, cam_aspect_ratio, cam_near_plane, cam_far_plane);
        egl_cam_set_view_to_proj(&s_cam, &view2proj, cam_near_plane, cam_far_plane);
        identity = egl_tf3_identity();
        egl_cam_set_view_to_world(&s_cam, &identity);
    }

    while (1) {
        static float s_rot_x = -1.2f, s_rot_y = -0.5f;
        egl_vec3f    obj_pos = EGL_V3(0.0f, 0.0f, 12.0f);
        egl_mat33f   obj_rot;
        egl_tform3f  obj_to_world;

        egl_m33_set_rotation_xyz(&obj_rot, s_rot_x, s_rot_y, 0.0f);
        s_rot_x += 0.0246f;
        s_rot_y += 0.0642f;
        obj_to_world = egl_tf3_make(&obj_rot, obj_pos);

        egl_psc_p3g_mesh_init(&pso, vs_simple_ndotl_exec, ps_simple_ndotl_exec);
        egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_torus_t), (uint16_t)sizeof(ps_simple_ndotl_psin), egl_ptvpos_vec4);
        pso.psc.rt0_fmt      = (uint8_t)pixfmt_r8;
        pso.psc.depth_format = (uint8_t)depthfmt_uint8;
        pso.psc.bci_mode     = (uint8_t)rstate_bcimode_noperspective;
        pso.psc.vertex_cache = 0;
        egl_psc_set_shaders(&pso.psc, 0, 0, 0, 0);

        egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_torus, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &s_cam, &obj_to_world);

        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
        egl_graphics_device_commit_tshader(&s_gfx_device, &s_tshader_gray);
    }
}
//----------------------------------------------------------------------------
