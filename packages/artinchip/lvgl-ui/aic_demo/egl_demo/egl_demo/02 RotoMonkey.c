//============================================================================
// EmberGL-C example 02: RotoMonkey
//
// C port of the original 02_RotoMonkey/src/app.cpp
//
// Renders a rotating P3G monkey with simple n.l lighting using the tiled
// deferred rasterizer. This example shows the whole 3D pipeline:
//   * rasterizer memory configuration
//   * render states (depth format, tile format, ...) of the PSO
//   * a custom vertex shader and a custom pixel shader
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"
#include "egl_rasterizer.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_monkey_data[] = {
#include "p3g_monkey.h"
};
static egl_p3g_mesh s_p3g_monkey;

typedef egl_vertex_p48n32 vtx_monkey_t;

//------------------------------------------------------------------------------
// rasterizer memory
//
// The tiled rasterizer keeps all its working memory in buffers supplied by the
// application. In the C++ original the sizes were computed by the
// rasterizer_memory<HWDevice, Cfg> template; here the same sizing rules are
// applied to explicit arrays (see README_C.md for the sizing formulas).
//------------------------------------------------------------------------------
enum {
    TILE_W         = 64,
    TILE_H         = 64,
    NUM_TILES      = (EGL_FB_WIDTH + TILE_W - 1) / TILE_W * ((EGL_FB_HEIGHT + TILE_H - 1) / TILE_H),
    NUM_CLUSTERS   = 256,
    NUM_STRIPS     = 256,
    STRIP_CLUSTERS = 32
};

static egl_px_b5g6r5           s_rtile0[TILE_W * TILE_H];
static uint16_t                s_depth_tile[TILE_W * TILE_H];
static uint16_t                s_hiz_tile[TILE_W * TILE_H / rasterizer_hiz_tile_pixels];
static egl_rasterizer_dispatch s_dispatches[1];
static uint32_t                s_pso_store[512 / 4];
static egl_rasterizer_tile     s_tiles[NUM_TILES];
static uint16_t                s_tile_map[NUM_TILES];
static egl_rasterizer_cluster  s_clusters[NUM_CLUSTERS];
static EGL_ALIGN(4) uint8_t    s_cluster_strips[EGL_CLUSTER_STRIP_SIZE(STRIP_CLUSTERS) * NUM_STRIPS];
static uint32_t                s_ptv_buffer[64 * 20 / 4];
static uint32_t                s_vcache[1];
static egl_rasterizer_vertex_cache_offset_t s_vcache_offs[1];

static egl_rasterizer_memory s_gfx_device_mem = {
    /* configuration */
    TILE_W, TILE_H,        /* tile_width, tile_height */
    tileorder_morton,      /* tile_order */
    1,                     /* num_tile_buffers */
    pixfmt_b5g6r5,         /* rt0_fmt  (display native format) */
    pixfmt_none,           /* rt1_fmt */
    pixfmt_none,           /* rt2_fmt */
    pixfmt_none,           /* rt3_fmt */
    depthfmt_uint16,       /* depth_format */
    1,                     /* depth_hiz */
    1,                     /* max_dispatches */
    512,                   /* pso_store_size */
    128,                   /* max_pso_state_size */
    NUM_CLUSTERS,          /* max_clusters */
    NUM_STRIPS,            /* max_cluster_strips */
    STRIP_CLUSTERS,        /* num_strip_clusters */
    64 * 20,               /* max_ptv_buffer_size */
    0,                     /* vcache_size */
    0,                     /* max_dma_transfers */
    0,                     /* dma_buffer_px */
    /* buffers */
    { s_rtile0, 0, 0, 0 }, /* rt[4] */
    s_depth_tile,          /* depth */
    s_hiz_tile,            /* hiz */
    s_dispatches,          /* dispatches */
    s_pso_store,           /* pso_store */
    s_tiles,               /* tiles */
    s_tile_map,            /* tile_map */
    s_clusters,            /* clusters */
    s_cluster_strips,      /* cluster_strips */
    s_ptv_buffer,          /* ptv_buffer */
    s_vcache,              /* vcache_buf */
    s_vcache_offs,         /* vcache_offs */
    s_pso_store,           /* dma_buf (unused) */
    0                      /* dma_transfers (unused) */
};

static egl_gfx_device_t s_gfx_device;
static egl_cameraf      s_camera;

//------------------------------------------------------------------------------
// vs_simple_ndotl
//------------------------------------------------------------------------------
typedef struct vs_simple_ndotl {
    egl_vec3f light_obj_dir;
} vs_simple_ndotl;

typedef struct ps_simple_ndotl_psin {
    egl_vec4f pos;
    float     ndotl;
} ps_simple_ndotl_psin;

static void vs_simple_ndotl_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                                 const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const vs_simple_ndotl*            vs = (const vs_simple_ndotl*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_simple_ndotl_psin*             out = (ps_simple_ndotl_psin*)out_ptv_;
    egl_vec3f                         pos, normal;
    (void)vidx_;

    pos      = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    normal   = egl_vtx_p48n32_get_normal(vin_, tstate_);
    out->ndotl = egl_v3_dot(normal, vs->light_obj_dir);
}

//------------------------------------------------------------------------------
// ps_simple_ndotl
//------------------------------------------------------------------------------
typedef struct ps_simple_ndotl {
    egl_color_rgbaf color;
} ps_simple_ndotl;

static void ps_simple_ndotl_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                 const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_simple_ndotl*      ps = (const ps_simple_ndotl*)ps_state_;
    const ps_simple_ndotl_psin* p0 = (const ps_simple_ndotl_psin*)v0_;
    const ps_simple_ndotl_psin* p1 = (const ps_simple_ndotl_psin*)v1_;
    const ps_simple_ndotl_psin* p2 = (const ps_simple_ndotl_psin*)v2_;
    float                       ndotl, k;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    k     = egl_abs_f(ndotl);
    egl_psout_export_rt0(out_, EGL_RGBA(ps->color.r * k, ps->color.g * k, ps->color.b * k, ps->color.a * k));
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh  pso;
    vs_simple_ndotl   vs;
    ps_simple_ndotl   ps;
    egl_mat44f        view2proj;
    egl_mat33f        cam_rot;
    egl_tform3f       view2world;
    egl_vec3f         cam_pos;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);

    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_p3g_mesh_init(&s_p3g_monkey, s_p3g_monkey_data);

    {
        float cam_fov          = 60.0f;
        float cam_aspect_ratio = (float)EGL_FB_WIDTH / (float)EGL_FB_HEIGHT;
        float cam_near_plane   = 0.1f;
        float cam_far_plane    = 100.0f;

        egl_cam_init(&s_camera);
        egl_m44_perspective(&view2proj, cam_fov * EGL_DEG_TO_RAD, cam_aspect_ratio, cam_near_plane, cam_far_plane);
        egl_cam_set_view_to_proj(&s_camera, &view2proj, cam_near_plane, cam_far_plane);

        cam_pos   = EGL_V3(0.0f, 0.0f, -1.5f);
        cam_rot   = egl_m33_identity();
        view2world = egl_tf3_make(&cam_rot, cam_pos);
        egl_cam_set_view_to_world(&s_camera, &view2world);
    }

    // setup the PSO
    egl_psc_p3g_mesh_init(&pso, vs_simple_ndotl_exec, ps_simple_ndotl_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_monkey_t), (uint16_t)sizeof(ps_simple_ndotl_psin), egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
    pso.psc.depth_format = (uint8_t)depthfmt_uint16;

    {
        egl_vec3f light_dir = egl_v3_unit(EGL_V3(1.0f, 1.0f, -1.0f));

        while (1) {
            static float s_rot_x = -1.2f, s_rot_y = -0.5f;
            egl_vec3f    obj_pos = EGL_V3(0.0f, 0.0f, 3.0f);
            egl_mat33f   obj_rot;
            egl_tform3f  obj_to_world;

            egl_m33_set_rotation_xyz(&obj_rot, s_rot_x, s_rot_y, 0.0f);
            s_rot_x += 0.0123f;
            s_rot_y += 0.0321f;

            obj_to_world = egl_tf3_make(&obj_rot, obj_pos);

            // the light direction is transformed into object space and stored as
            // shader state (copied into the PSO by value)
            vs.light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&obj_rot, light_dir));
            ps.color         = EGL_RGBA(0.5f, 1.0f, 1.0f, 0.0f);
            egl_psc_set_shaders(&pso.psc, &vs, sizeof(vs), &ps, sizeof(ps));

            egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_monkey, 0);
            egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &obj_to_world);

            egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
            egl_graphics_device_commit(&s_gfx_device);

            {
                static unsigned s_log_counter = 0;
                if (s_log_counter == 0) {
                    egl_graphics_device_log_rasterizer_stats(&s_gfx_device);
                    s_log_counter = 100;
                }
            }
        }
    }
}
//----------------------------------------------------------------------------
