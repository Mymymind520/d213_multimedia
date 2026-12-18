//============================================================================
// EmberGL-C example 07: ClusterCulling
//
// C port of the original 07_ClusterCulling/src/app.cpp
//
// Renders a cup and a rotating dragon twice: normally (with depth testing and
// Hi-Z cluster occlusion culling) and, after 5 seconds, in "overdraw debug"
// mode where depth testing is disabled and additive blending visualises the
// overdraw. It demonstrates that the Hi-Z test makes the occluded clusters
// cheaper to render.
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"
#include "egl_shaders.h"
#include "at32f435_437.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_cup_data[] = {
#include "p3g_cup.h"
};
static egl_p3g_mesh s_p3g_cup;
typedef egl_vertex_p48n32 vtx_cup_t;

static const EGL_ALIGN(4) uint32_t s_p3g_dragon_data[] = {
#include "p3g_dragon.h"
};
static egl_p3g_mesh s_p3g_dragon;
typedef egl_vertex_p48n32 vtx_dragon_t;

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
    128,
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
// ps_simple_lighting
//------------------------------------------------------------------------------
typedef struct ps_simple_lighting_psin {
    egl_vec4f pos;
    egl_vec3f normal;
} ps_simple_lighting_psin;

static void ps_simple_lighting_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                    const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_simple_lighting_psin* p0 = (const ps_simple_lighting_psin*)v0_;
    const ps_simple_lighting_psin* p1 = (const ps_simple_lighting_psin*)v1_;
    const ps_simple_lighting_psin* p2 = (const ps_simple_lighting_psin*)v2_;
    egl_vec3f                      normal;
    float                          v;
    (void)ps_state_;
    (void)pso_state_;
    (void)prim_idx_;

    // simple double sided n.l lighting with a fixed light direction
    normal = egl_v3_add(egl_v3_add(egl_v3_muls(p0->normal, bc_.x), egl_v3_muls(p1->normal, bc_.y)), egl_v3_muls(p2->normal, bc_.z));
    v      = egl_abs_f(egl_v3_dot(normal, egl_v3_unit(EGL_V3(1.0f, 1.0f, -1.0f))));
    egl_psout_export_rt0(out_, EGL_RGBA(v, v, v, v));
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh pso;
    egl_ps_color     ps_col;
    egl_vs_static_state vss;
    egl_mat44f       view2proj;
    egl_tform3f      identity;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    // init the assets
    egl_p3g_mesh_init(&s_p3g_cup, s_p3g_cup_data);
    egl_p3g_mesh_init(&s_p3g_dragon, s_p3g_dragon_data);

    // camera projection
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

    vss.adapter = &egl_vtx_adapt_p48n32;

    while (1) {
        float      time = (float)TMR1->cval / 1000.0f;
        egl_mat33f cup_rot, dragon_rot;
        egl_vec3f  cup_pos = EGL_V3(0.0f, -7.0f, 25.0f);
        egl_vec3f  dragon_pos;
        egl_tform3f cup_xform, dragon_xform;
        int        use_debug_rendering;

        egl_m33_set_rotation_xyz(&cup_rot, -EGL_PI * 0.5f, -time * 0.5f, 0.0f);
        egl_m33_set_rotation_xyz(&dragon_rot, time * 0.123f, time * 0.321f, 0.0f);
        dragon_pos = EGL_V3(0.0f, sinf(time) * 4.0f + 2.0f, 25.0f);
        cup_xform    = egl_tf3_make(&cup_rot, cup_pos);
        dragon_xform = egl_tf3_make(&dragon_rot, dragon_pos);

        use_debug_rendering = time > 5.0f;
        if (use_debug_rendering) {
            // render the cup, additive blend to visualise the overdraw
            egl_psc_p3g_mesh_init(&pso, egl_vs_static_pos, egl_ps_color_exec);
            egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_cup_t), (uint16_t)sizeof(egl_vs_static_pos_psin), egl_ptvpos_vec4);
            pso.psc.depth_format = (uint8_t)depthfmt_uint16;
            pso.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
            pso.psc.tbfc_mode    = (uint8_t)rstate_tbfc_none;
            pso.psc.debug_disable_pixel_depth_test = 1;
            pso.psc.blend_rt0    = (uint8_t)blendfunc_add;
            ps_col.color         = EGL_RGBA(0.1f, 0.3f, 0.1f, 0.0f);
            egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_col, sizeof(ps_col));
            egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_cup, 0);
            egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &cup_xform);
            egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);

            ps_col.color = EGL_RGBA(0.3f, 0.1f, 0.1f, 0.0f);
            egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_col, sizeof(ps_col));
            egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_dragon, 0);
            egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &dragon_xform);
            egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
        } else {
            // render the cup
            egl_psc_p3g_mesh_init(&pso, egl_vs_static_pos_normal, ps_simple_lighting_exec);
            egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_cup_t), (uint16_t)sizeof(ps_simple_lighting_psin), egl_ptvpos_vec4);
            pso.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
            pso.psc.depth_format = (uint8_t)depthfmt_uint16;
            egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), 0, 0);
            egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_cup, 0);
            egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &cup_xform);
            egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);

            // render the dragon
            egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_dragon, 0);
            egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &dragon_xform);
            egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
        }

        egl_graphics_device_commit(&s_gfx_device);
    }
}
//----------------------------------------------------------------------------
