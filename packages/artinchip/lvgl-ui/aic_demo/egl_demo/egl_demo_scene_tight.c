//============================================================================
// EGL demo 08: TightMem
//
// Renders a torus with the smallest possible rasterizer memory footprint:
//   * 8bpp depth buffer (fits the tuned near/far planes)
//   * Hi-Z disabled
//   * 8bpp single channel intermediate render target (pixfmt_r8)
//   * 32x32px tiles and linear tile order (no tile map)
//   * no v-cache / no DMA
// A tile shader converts the red channel image to grayscale on transfer.
//
// This demo brings its own egl_rasterizer_memory: that is the whole point of
// the example, so it can't share the (much bigger) configuration of the other
// 3D demos.
//============================================================================

#include "egl_demo_render.h"
#include "egl_demo_assets.h"
//----------------------------------------------------------------------------

#if EGL_DEMO_ENABLE_TIGHT_MEM
//============================================================================
// rasterizer memory
//============================================================================
enum {
    TIGHT_TILE_W         = 32,
    TIGHT_TILE_H         = 32,
    TIGHT_NUM_TILES      = ((EGL_DEMO_CANVAS_MAX_W + TIGHT_TILE_W - 1) / TIGHT_TILE_W) *
                           ((EGL_DEMO_CANVAS_MAX_H + TIGHT_TILE_H - 1) / TIGHT_TILE_H),
    TIGHT_NUM_CLUSTERS   = 32,
    /* the torus has 9 meshlets; a zoomed-in view bins them into many of the
       32x32 tiles, so the strip budget has to follow the tile count */
    TIGHT_NUM_STRIPS     = TIGHT_NUM_TILES,
    TIGHT_STRIP_CLUSTERS = 8,
    TIGHT_PSOSTORE_SIZE  = 512,
    TIGHT_PTV_SIZE       = 2048
};

static egl_px_r8               s_tight_rt[TIGHT_TILE_W * TIGHT_TILE_H];
static uint8_t                 s_tight_depth[TIGHT_TILE_W * TIGHT_TILE_H];
static egl_rasterizer_dispatch s_tight_dispatches[1];
static uint32_t                s_tight_pso_store[TIGHT_PSOSTORE_SIZE / 4];
static egl_rasterizer_tile     s_tight_tiles[TIGHT_NUM_TILES];
static egl_rasterizer_cluster  s_tight_clusters[TIGHT_NUM_CLUSTERS];
static EGL_ALIGN(4) uint8_t    s_tight_strips[EGL_CLUSTER_STRIP_SIZE(TIGHT_STRIP_CLUSTERS) * TIGHT_NUM_STRIPS];
static uint32_t                s_tight_ptv[TIGHT_PTV_SIZE / 4];

static egl_rasterizer_memory s_tight_mem = {
    .tile_width          = TIGHT_TILE_W,
    .tile_height         = TIGHT_TILE_H,
    .tile_order          = tileorder_linear, /* linear order saves the tile map */
    .num_tile_buffers    = 1,
    .rt0_fmt             = pixfmt_r8,  /* 8bpp intermediate color */
    .rt1_fmt             = pixfmt_none,
    .rt2_fmt             = pixfmt_none,
    .rt3_fmt             = pixfmt_none,
    .depth_format        = depthfmt_uint8, /* 8bpp depth */
    .depth_hiz           = 0,              /* Hi-Z disabled */
    .max_dispatches      = 1,
    .pso_store_size      = TIGHT_PSOSTORE_SIZE,
    .max_pso_state_size  = 128,
    .max_clusters        = TIGHT_NUM_CLUSTERS,
    .max_cluster_strips  = TIGHT_NUM_STRIPS,
    .num_strip_clusters  = TIGHT_STRIP_CLUSTERS,
    .max_ptv_buffer_size = TIGHT_PTV_SIZE,
    .vcache_size         = 0, /* no v-cache */
    .max_dma_transfers   = 0,
    .dma_buffer_px       = 0,
    .rt                  = { s_tight_rt, 0, 0, 0 },
    .depth               = s_tight_depth,
    .hiz                 = 0, /* no Hi-Z */
    .dispatches          = s_tight_dispatches,
    .pso_store           = s_tight_pso_store,
    .tiles               = s_tight_tiles,
    .tile_map            = 0, /* no tile map (linear order) */
    .clusters            = s_tight_clusters,
    .cluster_strips      = s_tight_strips,
    .ptv_buffer          = s_tight_ptv,
    .vcache_buf          = 0,
    .vcache_offs         = 0,
    .dma_buf             = 0,
    .dma_transfers       = 0
};

//============================================================================
// shaders
//============================================================================
typedef struct tight_psin {
    egl_vec4f pos;
    float     ndotl;
} tight_psin;

static void tight_vs_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                          const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_psc_p3g_mesh_pso_state* ps  = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    tight_psin*                       out = (tight_psin*)out_ptv_;
    egl_vec3f                         pos;
    const egl_vec3f*                  light = (const egl_vec3f*)vs_state_;
    (void)vidx_;

    pos        = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos   = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    out->ndotl = egl_v3_dot(egl_vtx_p48n32_get_normal(vin_, tstate_), *light);
}

static void tight_ps_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                          const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const tight_psin* p0 = (const tight_psin*)v0_;
    const tight_psin* p1 = (const tight_psin*)v1_;
    const tight_psin* p2 = (const tight_psin*)v2_;
    float             ndotl;
    (void)ps_state_;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    // only the red channel is stored in the 8bpp render target
    egl_psout_export_rt0(out_, EGL_RGBA(egl_abs_f(ndotl), 0.0f, 0.0f, 0.0f));
}

//------------------------------------------------------------------------------
// tile shader: 8bpp red channel -> grayscale, composited over the demo
// background so that "nothing drawn" (v == 0) shows the gradient
//------------------------------------------------------------------------------
typedef struct tight_tshader_state {
    int height;
} tight_tshader_state;

static tight_tshader_state s_tight_tshader_state;

static void tight_tshader_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                               const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                               size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    const tight_tshader_state* s = (const tight_tshader_state*)state_;
    float                      v = (float)(((const uint8_t*)rts_[0])[src_px_offs_]) * (1.0f / 255.0f);
    float                      bg_r, bg_g, bg_b;
    (void)dt_;
    (void)x_;

    egl_demo_bg_color(&bg_r, &bg_g, &bg_b, y_, s->height);
    egl_px_set_rgbaf(dst_px_, dst_fmt_,
                     egl_lerp(bg_r, v, v), egl_lerp(bg_g, v, v), egl_lerp(bg_b, v, v), 1.0f);
}

static egl_tile_shader s_tight_tshader = {
    tight_tshader_exec,
    &s_tight_tshader_state
};

//============================================================================
// scene
//============================================================================
static egl_p3g_mesh s_tight_torus;

static int tight_mem_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    return egl_demo_asset_mesh_torus(&s_tight_torus);
}

static void tight_mem_render(egl_demo_ctx* ctx_)
{
    egl_psc_p3g_mesh pso;
    egl_mat33f       obj_rot;
    egl_tform3f      obj_to_world;
    egl_vec3f        light_obj_dir;

    float            spin = egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) / 50.0f;

    egl_m33_set_rotation_xyz(&obj_rot, -1.2f + ctx_->frame_time * 1.476f * spin,
                             -0.5f + ctx_->frame_time * 3.852f * spin, 0.0f);
    obj_to_world = egl_tf3_make(&obj_rot, EGL_V3(0.0f, 0.0f, 0.0f));

    light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&obj_rot, ctx_->light_dir));

    egl_psc_p3g_mesh_init(&pso, tight_vs_exec, tight_ps_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(tight_psin),
                            egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)pixfmt_r8;
    pso.psc.depth_format = (uint8_t)depthfmt_uint8;
    pso.psc.bci_mode     = (uint8_t)rstate_bcimode_noperspective;
    pso.psc.vertex_cache = 0;
    egl_psc_set_shaders(&pso.psc, &light_obj_dir, sizeof(light_obj_dir), 0, 0);
    egl_psc_p3g_mesh_set_geometry(&pso, &s_tight_torus, 0);
    egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &obj_to_world);

    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);

    s_tight_tshader_state.height = ctx_->fb_height;
    egl_graphics_device_commit_tshader(&ctx_->dev.base, &s_tight_tshader);
}

static void tight_mem_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_tight_mem = {
    .name          = "08 TightMem",
    .param_name    = "Spin rate",
    .param_default = 50.0f,
    .uses_camera   = 1,
    .uses_light    = 1,
    .default_dist  = 12.0f,
    .near_plane    = 5.0f,
    .far_plane     = 20.0f,
    .mem           = &s_tight_mem,
    .init          = tight_mem_init,
    .render        = tight_mem_render,
    .deinit        = tight_mem_deinit
};
#endif  // EGL_DEMO_ENABLE_TIGHT_MEM
//----------------------------------------------------------------------------
