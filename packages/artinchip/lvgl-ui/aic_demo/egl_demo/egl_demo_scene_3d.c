//============================================================================
// EGL demos: 3D mesh ports
//
//   02 RotoMonkey    - rotating monkey with simple n.l lighting
//   03 MultiDispatch - monkey with two material segments + a torus (different
//                      vertex format and pixel shader) in one frame
//   04 TexCube       - rotating textured cube (perspective correct uv)
//
// Ports of the matching apps in egl_demo/egl_demo/. The camera comes from the
// render parameters (orbit around the world origin), so the objects are placed
// around the origin instead of in front of a fixed camera as in the originals.
//============================================================================

#include "egl_demo_render.h"
#include "egl_demo_assets.h"
//----------------------------------------------------------------------------

#if EGL_DEMO_ENABLE_ROTO_MONKEY || EGL_DEMO_ENABLE_MULTI_DISPATCH || EGL_DEMO_ENABLE_TEX_CUBE
// the reference examples advance their rotation once per rendered frame; at the
// 60fps they were tuned for that is the same as these per-second rates
#define EGL_DEMO_RATE_X 0.738f  /* 0.0123 per frame */
#define EGL_DEMO_RATE_Y 1.926f  /* 0.0321 per frame */

// spin multiplier of the demo parameter (50 = the rate of the reference demo)
static float spin_rate(const egl_demo_ctx* ctx_)
{
    return egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) / 50.0f;
}

// transform the world space light direction into object space
static egl_vec3f light_obj_dir(const egl_demo_ctx* ctx_, const egl_mat33f* rot_)
{
    return egl_v3_unit(egl_m33_mul_v3(rot_, ctx_->light_dir));
}
#endif

#if EGL_DEMO_ENABLE_ROTO_MONKEY
//============================================================================
// 02 RotoMonkey
//============================================================================
typedef struct roto_vs {
    egl_vec3f light_obj_dir;
} roto_vs;

typedef struct roto_psin {
    egl_vec4f pos;
    float     ndotl;
} roto_psin;

static void roto_vs_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                         const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const roto_vs*                    vs = (const roto_vs*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    roto_psin*                        out = (roto_psin*)out_ptv_;
    egl_vec3f                         pos;
    (void)vidx_;

    pos      = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    out->ndotl = egl_v3_dot(egl_vtx_p48n32_get_normal(vin_, tstate_), vs->light_obj_dir);
}

typedef struct roto_ps {
    egl_color_rgbaf color;
} roto_ps;

static void roto_ps_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                         const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const roto_ps* ps = (const roto_ps*)ps_state_;
    const roto_psin* p0 = (const roto_psin*)v0_;
    const roto_psin* p1 = (const roto_psin*)v1_;
    const roto_psin* p2 = (const roto_psin*)v2_;
    float          ndotl, k;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    k     = egl_abs_f(ndotl);
    // alpha 1: the canvas has an alpha channel and has to stay opaque
    egl_psout_export_rt0(out_, EGL_RGBA(ps->color.r * k, ps->color.g * k, ps->color.b * k, 1.0f));
}

static egl_p3g_mesh s_roto_monkey;

static int roto_monkey_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    return egl_demo_asset_mesh_monkey(&s_roto_monkey);
}

static void roto_monkey_render(egl_demo_ctx* ctx_)
{
    egl_psc_p3g_mesh pso;
    roto_vs          vs;
    roto_ps          ps;
    egl_mat33f       obj_rot;
    egl_tform3f      obj_to_world;
    egl_vec3f        obj_pos = EGL_V3(0.0f, 0.0f, 0.0f);

    egl_m33_set_rotation_xyz(&obj_rot, -1.2f + ctx_->frame_time * EGL_DEMO_RATE_X * spin_rate(ctx_),
                             -0.5f + ctx_->frame_time * EGL_DEMO_RATE_Y * spin_rate(ctx_), 0.0f);
    obj_to_world = egl_tf3_make(&obj_rot, obj_pos);

    vs.light_obj_dir = light_obj_dir(ctx_, &obj_rot);
    ps.color         = EGL_RGBA(0.5f, 1.0f, 1.0f, 1.0f);

    egl_psc_p3g_mesh_init(&pso, roto_vs_exec, roto_ps_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(roto_psin),
                            egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso.psc.depth_format = (uint8_t)depthfmt_uint16;
    egl_psc_set_shaders(&pso.psc, &vs, sizeof(vs), &ps, sizeof(ps));
    egl_psc_p3g_mesh_set_geometry(&pso, &s_roto_monkey, 0);
    egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &obj_to_world);

    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);
    egl_demo_commit(ctx_, EGL_DEMO_FB_FORMAT);
}

static void roto_monkey_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_roto_monkey = {
    .name          = "02 RotoMonkey",
    .param_name    = "Spin rate",
    .param_default = 50.0f,
    .uses_camera   = 1,
    .uses_light    = 1,
    .default_dist  = 4.5f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = roto_monkey_init,
    .render        = roto_monkey_render,
    .deinit        = roto_monkey_deinit
};
#endif  // EGL_DEMO_ENABLE_ROTO_MONKEY

#if EGL_DEMO_ENABLE_MULTI_DISPATCH
//============================================================================
// 03 MultiDispatch
//============================================================================
typedef struct multi_vs {
    egl_vec3f light_obj_dir;
} multi_vs;

typedef struct multi_psin {
    egl_vec4f pos;
    float     ndotl;
} multi_psin;

static void multi_vs_p48n32(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                            const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const multi_vs*                   vs = (const multi_vs*)vs_state_;
    const egl_psc_p3g_mesh_pso_state* ps = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    multi_psin*                       out = (multi_psin*)out_ptv_;
    egl_vec3f                         pos;
    (void)vidx_;

    pos        = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos   = egl_v4_mul_m44(egl_v4_from_v3(pos, 1.0f), &ps->obj_to_proj);
    out->ndotl = egl_v3_dot(egl_vtx_p48n32_get_normal(vin_, tstate_), vs->light_obj_dir);
}

/* NOTE: the reference example used the "pn" (float position+normal, 24 byte)
   vertex format for the torus asset. All P3G files shipped in egl_demo/ are
   p48n32 (10 byte: 3x int16 position + 3x int8 normal), so reading them as pn
   walks out of the vertex buffer and feeds garbage into the rasterizer. The
   torus therefore uses the p48n32 accessors as well. */

typedef struct multi_ps_ndotl {
    egl_color_rgbaf color;
} multi_ps_ndotl;

static void multi_ps_ndotl_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const multi_ps_ndotl* ps = (const multi_ps_ndotl*)ps_state_;
    const multi_psin*     p0 = (const multi_psin*)v0_;
    const multi_psin*     p1 = (const multi_psin*)v1_;
    const multi_psin*     p2 = (const multi_psin*)v2_;
    float                 ndotl, k;
    (void)pso_state_;
    (void)prim_idx_;

    ndotl = p0->ndotl * bc_.x + p1->ndotl * bc_.y + p2->ndotl * bc_.z;
    k     = egl_abs_f(ndotl);
    egl_psout_export_rt0(out_, EGL_RGBA(ps->color.r * k, ps->color.g * k, ps->color.b * k, 1.0f));
}

static egl_p3g_mesh s_multi_monkey;
static egl_p3g_mesh s_multi_torus;

static int multi_dispatch_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_mesh_monkey_2mat(&s_multi_monkey) != 0)
        return -1;
    if (egl_demo_asset_mesh_torus(&s_multi_torus) != 0)
        return -1;
    return 0;
}

static void multi_dispatch_render(egl_demo_ctx* ctx_)
{
    egl_psc_p3g_mesh pso_monkey_0, pso_monkey_1, pso_torus;
    multi_vs         vs;
    multi_ps_ndotl   ps_nd;
    egl_ps_color     ps_col;
    egl_mat33f       monkey_rot = EGL_M33(1.0f, 0.0f, 0.0f,
                                          0.0f, 0.0f, -1.0f,
                                          0.0f, 1.0f, 0.0f);
    egl_vec3f        monkey_pos = EGL_V3(0.0f, 0.0f, 0.0f);
    egl_tform3f      monkey_xform;
    float            s_t = 0.2f + ctx_->frame_time;
    // orbit radius of the torus (demo parameter, 50 = 2.0 units)
    float            s_rad = egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) * 0.04f;
    float            s_torus_scale = 0.5f;
    egl_mat33f       torus_rot;
    egl_mat33f       torus_rot_scaled;
    egl_tform3f      torus_xform;
    egl_vec3f        torus_pos;

    monkey_xform = egl_tf3_make(&monkey_rot, monkey_pos);

    // --- monkey segment 0: n.l shaded, green
    egl_psc_p3g_mesh_init(&pso_monkey_0, multi_vs_p48n32, multi_ps_ndotl_exec);
    egl_psc_set_vertex_info(&pso_monkey_0.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(multi_psin),
                            egl_ptvpos_vec4);
    pso_monkey_0.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso_monkey_0.psc.depth_format = (uint8_t)depthfmt_uint16;
    vs.light_obj_dir = light_obj_dir(ctx_, &monkey_rot);
    ps_nd.color      = EGL_RGBA(0.0f, 1.0f, 0.0f, 1.0f);
    egl_psc_set_shaders(&pso_monkey_0.psc, &vs, sizeof(vs), &ps_nd, sizeof(ps_nd));
    egl_psc_p3g_mesh_set_geometry(&pso_monkey_0, &s_multi_monkey, 0);
    egl_psc_p3g_mesh_set_transform(&pso_monkey_0, &ctx_->cam, &monkey_xform);
    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso_monkey_0.psc);

    // --- monkey segment 1 (eyes): constant red
    egl_psc_p3g_mesh_init(&pso_monkey_1, multi_vs_p48n32, egl_ps_color_exec);
    egl_psc_set_vertex_info(&pso_monkey_1.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(multi_psin),
                            egl_ptvpos_vec4);
    pso_monkey_1.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso_monkey_1.psc.depth_format = (uint8_t)depthfmt_uint16;
    ps_col.color = EGL_RGBA(1.0f, 0.0f, 0.0f, 1.0f);
    egl_psc_set_shaders(&pso_monkey_1.psc, &vs, sizeof(vs), &ps_col, sizeof(ps_col));
    egl_psc_p3g_mesh_set_geometry(&pso_monkey_1, &s_multi_monkey, 1);
    egl_psc_p3g_mesh_set_transform(&pso_monkey_1, &ctx_->cam, &monkey_xform);
    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso_monkey_1.psc);

    // --- torus: same vertex format (p48n32), blue
    egl_m33_set_rotation_xyz(&torus_rot, s_t * 2.2f, s_t * 3.7f, 0.0f);
    torus_rot_scaled = egl_m33_muls(&torus_rot, s_torus_scale);
    torus_pos        = egl_v3_add(monkey_pos, EGL_V3(cosf(s_t) * s_rad, 0.0f, sinf(s_t) * s_rad));
    torus_xform      = egl_tf3_make(&torus_rot_scaled, torus_pos);

    egl_psc_p3g_mesh_init(&pso_torus, multi_vs_p48n32, multi_ps_ndotl_exec);
    egl_psc_set_vertex_info(&pso_torus.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(multi_psin),
                            egl_ptvpos_vec4);
    pso_torus.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso_torus.psc.depth_format = (uint8_t)depthfmt_uint16;
    vs.light_obj_dir = light_obj_dir(ctx_, &torus_rot);
    ps_nd.color      = EGL_RGBA(0.0f, 0.0f, 1.0f, 1.0f);
    egl_psc_set_shaders(&pso_torus.psc, &vs, sizeof(vs), &ps_nd, sizeof(ps_nd));
    egl_psc_p3g_mesh_set_geometry(&pso_torus, &s_multi_torus, 0);
    egl_psc_p3g_mesh_set_transform(&pso_torus, &ctx_->cam, &torus_xform);
    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso_torus.psc);

    egl_demo_commit(ctx_, EGL_DEMO_FB_FORMAT);
}

static void multi_dispatch_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_multi_dispatch = {
    .name          = "03 MultiDispatch",
    .param_name    = "Orbit radius",
    .param_default = 50.0f,
    .uses_camera   = 1,
    .uses_light    = 1,
    .default_dist  = 6.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = multi_dispatch_init,
    .render        = multi_dispatch_render,
    .deinit        = multi_dispatch_deinit
};
#endif  // EGL_DEMO_ENABLE_MULTI_DISPATCH

#if EGL_DEMO_ENABLE_TEX_CUBE
//============================================================================
// 04 TexCube
//
// Renders a rotating textured cube. The P3G cube asset shipped in egl_demo/ has
// no texture coordinates (all P3G files there are p48n32: position + normal
// only), so the reference example's p48n32uv32 reads walked past the vertex
// buffer and the texture came out scrambled. This port builds the UV cube
// explicitly and feeds it through the generic geometry-cluster PSC, which is
// exactly the "application provided vertices + indices" path of EmberGL.
//============================================================================
typedef struct texcube_vtx {
    egl_vec3f pos;
    egl_vec2f uv;
} texcube_vtx;

typedef struct texcube_psin {
    egl_vec4f pos;
    egl_vec2f uv;
} texcube_psin;

/* 6 faces x 4 corners, positions in [-1, 1] (same size as the P3G cube) */
static const texcube_vtx s_cube_vertices[24] = {
    /* +Z */ {{-1.0f, -1.0f, 1.0f}, {0.0f, 1.0f}}, {{1.0f, -1.0f, 1.0f}, {1.0f, 1.0f}},
             {{1.0f, 1.0f, 1.0f}, {1.0f, 0.0f}},  {{-1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},
    /* -Z */ {{1.0f, -1.0f, -1.0f}, {0.0f, 1.0f}}, {{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f}},
             {{-1.0f, 1.0f, -1.0f}, {1.0f, 0.0f}}, {{1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}},
    /* +X */ {{1.0f, -1.0f, 1.0f}, {0.0f, 1.0f}},  {{1.0f, -1.0f, -1.0f}, {1.0f, 1.0f}},
             {{1.0f, 1.0f, -1.0f}, {1.0f, 0.0f}},  {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},
    /* -X */ {{-1.0f, -1.0f, -1.0f}, {0.0f, 1.0f}}, {{-1.0f, -1.0f, 1.0f}, {1.0f, 1.0f}},
             {{-1.0f, 1.0f, 1.0f}, {1.0f, 0.0f}},  {{-1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}},
    /* +Y */ {{-1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}},  {{1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}},
             {{1.0f, 1.0f, -1.0f}, {1.0f, 0.0f}},  {{-1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}},
    /* -Y */ {{-1.0f, -1.0f, -1.0f}, {0.0f, 1.0f}}, {{1.0f, -1.0f, -1.0f}, {1.0f, 1.0f}},
             {{1.0f, -1.0f, 1.0f}, {1.0f, 0.0f}},  {{-1.0f, -1.0f, 1.0f}, {0.0f, 0.0f}}
};

static const uint8_t s_cube_indices[36] = {
    0,  1,  2,  0,  2,  3,   /* +Z */
    4,  5,  6,  4,  6,  7,   /* -Z */
    8,  9,  10, 8,  10, 11,  /* +X */
    12, 13, 14, 12, 14, 15,  /* -X */
    16, 17, 18, 16, 18, 19,  /* +Y */
    20, 21, 22, 20, 22, 23   /* -Y */
};

/* the geometry cluster PSO does not pass a transform to the vertex shader (its
   pso state carries no matrix), so the model-view-projection is published here
   right before the dispatch */
static egl_mat44f s_cube_mvp;

static void texcube_vs_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                            const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const texcube_vtx* v   = (const texcube_vtx*)vin_;
    texcube_psin*      out = (texcube_psin*)out_ptv_;
    (void)vs_state_;
    (void)pso_state_;
    (void)tstate_;
    (void)vidx_;

    out->pos = egl_v4_mul_m44(egl_v4_from_v3(v->pos, 1.0f), &s_cube_mvp);
    out->uv  = v->uv;
}

typedef struct texcube_ps {
    const egl_texture* tex;
    egl_sampler2d      sampler;
} texcube_ps;

static void texcube_ps_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                            const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const texcube_ps*    ps = (const texcube_ps*)ps_state_;
    const texcube_psin*  p0 = (const texcube_psin*)v0_;
    const texcube_psin*  p1 = (const texcube_psin*)v1_;
    const texcube_psin*  p2 = (const texcube_psin*)v2_;
    egl_vec2f            uv;
    egl_px_r32g32b32a32f res;
    (void)pso_state_;
    (void)prim_idx_;

    uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
    uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;

    egl_sampler2d_sample_px(&ps->sampler, &res, pixfmt_r32g32b32a32f, ps->tex, uv);
    egl_psout_export_rt0(out_, EGL_RGBA(res.r, res.g, res.b, 1.0f));
}

static egl_texture s_texcube_tex;

static int tex_cube_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_tex_smiley(&s_texcube_tex, 0) != 0)
        return -1;
    return 0;
}

static void tex_cube_render(egl_demo_ctx* ctx_)
{
    egl_psc_geometry_cluster pso;
    texcube_ps               ps;
    egl_mat33f               obj_rot;
    egl_tform3f              obj_to_world;

    egl_m33_set_rotation_xyz(&obj_rot, -0.8f + ctx_->frame_time * EGL_DEMO_RATE_X * spin_rate(ctx_),
                             -0.7f + ctx_->frame_time * EGL_DEMO_RATE_Y * spin_rate(ctx_), 0.0f);
    obj_to_world = egl_tf3_make(&obj_rot, EGL_V3(0.0f, 0.0f, 0.0f));
    egl_tf3_mul_m44(&s_cube_mvp, &obj_to_world, &ctx_->cam.world_to_proj);

    ps.tex = &s_texcube_tex;
    egl_sampler2d_init(&ps.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_wrap);

    egl_psc_geometry_cluster_init(&pso, texcube_vs_exec, texcube_ps_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(texcube_vtx), (uint16_t)sizeof(texcube_psin),
                            egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso.psc.depth_format = (uint8_t)depthfmt_uint16;
    pso.psc.bci_mode     = (uint8_t)rstate_bcimode_perspective;
    /* the cube is drawn with both windings so the hand written index buffer
       doesn't have to match the culling convention */
    pso.psc.tbfc_mode    = (uint8_t)rstate_tbfc_none;
    egl_psc_set_shaders(&pso.psc, 0, 0, &ps, sizeof(ps));
    egl_psc_geometry_cluster_set_geometry(&pso, s_cube_vertices, 24, s_cube_indices, 12);

    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);
    egl_demo_commit(ctx_, EGL_DEMO_FB_FORMAT);
}

static void tex_cube_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_tex_cube = {
    .name          = "04 TexCube",
    .param_name    = "Spin rate",
    .param_default = 50.0f,
    .uses_camera   = 1,
    .uses_light    = 0,
    .default_dist  = 8.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = tex_cube_init,
    .render        = tex_cube_render,
    .deinit        = tex_cube_deinit
};
#endif  // EGL_DEMO_ENABLE_TEX_CUBE
//----------------------------------------------------------------------------
