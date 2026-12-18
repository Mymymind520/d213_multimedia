//============================================================================
// EGL demos: lit / PBR ports
//
//   06 LitMonkey      - physically based shading (Lambert + GGX) with
//                       color/metalness and normal/roughness textures
//   07 ClusterCulling - cup + dragon, with Hi-Z cluster culling; every 5
//                       seconds the demo switches to an additive "overdraw"
//                       visualization that disables the depth test
//
// Ports of the matching apps in egl_demo/egl_demo/.
//============================================================================

#include "egl_demo_render.h"
#include "egl_demo_assets.h"
//----------------------------------------------------------------------------

#if EGL_DEMO_ENABLE_LIT_MONKEY
//============================================================================
// 06 LitMonkey
//============================================================================
#define LIT_MONKEY_RATE_X 0.738f /* 0.0123 per frame */
#define LIT_MONKEY_RATE_Y 1.926f /* 0.0321 per frame */
/* the P3G monkey has no texture coordinates, so the color/metalness and
   normal/roughness textures are projected in object space (box mapping) */
#define LIT_MONKEY_UV_SCALE 0.6f

typedef struct lit_psin {
    egl_vec4f pos;
    egl_vec3f opos;
    egl_vec3f normal;
} lit_psin;

/* NOTE: the reference example used the p48tbn32uv32 vertex format (14 byte,
   tangent frame + uv) for the monkey. All P3G assets in egl_demo/ are p48n32
   (10 byte: quantized position + snorm8 normal), so the tangent frame and the
   uv coordinates are reconstructed here instead of being read from the vertex. */
static void lit_vs_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                        const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_psc_p3g_mesh_pso_state* ps  = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    lit_psin*                         out = (lit_psin*)out_ptv_;
    egl_vec3f                         opos;
    (void)vs_state_;
    (void)vidx_;

    opos        = egl_vtx_p48n32_get_pos(vin_, tstate_);
    out->pos    = egl_v4_mul_m44(egl_v4_from_v3(opos, 1.0f), &ps->obj_to_proj);
    out->opos   = opos;
    out->normal = egl_vtx_p48n32_get_normal(vin_, tstate_);
}

//------------------------------------------------------------------------------
// BRDF helpers
//------------------------------------------------------------------------------
static egl_color_rgbf lit_fresnel_schlick(egl_color_rgbf r0_, float n_dot_wi_)
{
    float f = powf(1.0f - n_dot_wi_, 5.0f);
    return egl_crgb_add(r0_, egl_crgb_muls(egl_crgb_sub(EGL_RGB_ONE(), r0_), f));
}

static float lit_rcp_smith_gterm(float n_dot_v_, float alpha2_)
{
    return n_dot_v_ + sqrtf(alpha2_ + n_dot_v_ * n_dot_v_ * (1.0f - alpha2_));
}

static egl_color_rgbf lit_brdf_ggx(egl_vec3f wo_, egl_vec3f wi_, egl_vec3f n_, egl_color_rgbf r0_,
                                   float alpha2_, float rcp_smith_gwo_, float n_dot_wi_)
{
    float n_dot_h       = egl_sat(egl_v3_dot(n_, egl_v3_unit(egl_v3_add(wo_, wi_))));
    float ndf_denom     = n_dot_h * n_dot_h * (alpha2_ - 1.0f) + 1.0f;
    float rcp_smith_gwi = lit_rcp_smith_gterm(n_dot_wi_, alpha2_);
    float k             = n_dot_wi_ * alpha2_;
    float denom         = EGL_PI * ndf_denom * ndf_denom * rcp_smith_gwo_ * rcp_smith_gwi;
    return egl_crgb_muls(lit_fresnel_schlick(r0_, n_dot_wi_), k * egl_rcp_z(denom));
}

typedef struct lit_directional_light {
    egl_vec3f      dir;
    egl_color_rgbf illuminance;
} lit_directional_light;

#define LIT_NUM_LIGHTS 2

typedef struct lit_ps {
    egl_vec3f           view_opos;
    lit_directional_light lights[LIT_NUM_LIGHTS];
} lit_ps;

static egl_texture s_lit_color_metalness;
static egl_texture s_lit_normal_roughness;
static egl_sampler2d s_lit_smp;

// object space box mapping: pick the projection plane from the dominant normal
// axis. Much cheaper than a spherical mapping (no atan2 per pixel) and stable
// for a closed mesh.
static egl_vec2f lit_box_uv(egl_vec3f opos_, egl_vec3f normal_)
{
    egl_vec3f an = egl_v3_abs(normal_);
    egl_vec2f uv;

    if (an.x >= an.y && an.x >= an.z) {
        uv.x = opos_.z;
        uv.y = opos_.y;
    } else if (an.y >= an.z) {
        uv.x = opos_.x;
        uv.y = opos_.z;
    } else {
        uv.x = opos_.x;
        uv.y = opos_.y;
    }
    uv.x = uv.x * LIT_MONKEY_UV_SCALE + 0.5f;
    uv.y = uv.y * LIT_MONKEY_UV_SCALE + 0.5f;
    return uv;
}

static void lit_ps_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                        const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const lit_ps*    ps = (const lit_ps*)ps_state_;
    const lit_psin*  p0 = (const lit_psin*)v0_;
    const lit_psin*  p1 = (const lit_psin*)v1_;
    const lit_psin*  p2 = (const lit_psin*)v2_;
    egl_vec3f        opos, v, normal, nrm, tangent, bitangent, nmap;
    egl_vec2f        uv;
    egl_color_rgbaf  color_metalness, normal_roughness;
    egl_color_rgbf   color, r0, albedo, res;
    float            metalness, roughness, alpha, alpha2, rcp_smith_gwo;
    unsigned         li;

    (void)pso_state_;
    (void)prim_idx_;

    opos = egl_v3_add(egl_v3_add(egl_v3_muls(p0->opos, bc_.x), egl_v3_muls(p1->opos, bc_.y)), egl_v3_muls(p2->opos, bc_.z));
    nrm  = egl_v3_unit(egl_v3_add(egl_v3_add(egl_v3_muls(p0->normal, bc_.x), egl_v3_muls(p1->normal, bc_.y)),
                                  egl_v3_muls(p2->normal, bc_.z)));
    uv   = lit_box_uv(opos, nrm);

    egl_sampler2d_sample_rgbaf(&s_lit_smp, &color_metalness, &s_lit_color_metalness, uv);
#if EGL_DEMO_ENABLE_PBR_TEXTURES
    egl_sampler2d_sample_rgbaf(&s_lit_smp, &normal_roughness, &s_lit_normal_roughness, uv);
#else
    normal_roughness = EGL_RGBA(0.5f, 0.5f, 1.0f, 0.35f);
#endif
    color     = egl_crgba_to_rgb(color_metalness);
    metalness = color_metalness.a;
    r0        = egl_crgb_lerp(EGL_RGB(0.04f, 0.04f, 0.04f), color, metalness);
    albedo    = egl_crgb_muls(color, 1.0f - metalness);
    roughness = normal_roughness.a;
    alpha     = roughness * roughness;
    alpha2    = alpha * alpha;

    // tangent frame built from the interpolated vertex normal, then the
    // normal/roughness texture perturbs it
    {
        egl_vec3f up = (egl_abs_f(nrm.y) < 0.99f) ? EGL_V3(0.0f, 1.0f, 0.0f) : EGL_V3(1.0f, 0.0f, 0.0f);
        tangent      = egl_v3_unit(egl_v3_cross(up, nrm));
        bitangent    = egl_v3_cross(nrm, tangent);
    }
    nmap = egl_v3_madd(EGL_V3(normal_roughness.r, normal_roughness.g, normal_roughness.b), 2.0f, -1.0f);
    normal = egl_v3_unit(egl_v3_add(egl_v3_add(egl_v3_muls(tangent, nmap.x), egl_v3_muls(bitangent, nmap.y)),
                                    egl_v3_muls(nrm, nmap.z)));

    v             = egl_v3_unit(egl_v3_sub(ps->view_opos, opos));
    rcp_smith_gwo = lit_rcp_smith_gterm(egl_sat(egl_v3_dot(normal, v)), alpha2);
    res           = EGL_RGB_ZERO();
    for (li = 0; li < LIT_NUM_LIGHTS; ++li) {
        float          n_dot_l = egl_sat(egl_v3_dot(ps->lights[li].dir, normal));
        egl_color_rgbf brdf    = egl_crgb_muls(albedo, n_dot_l);
        brdf = egl_crgb_add(brdf, lit_brdf_ggx(v, ps->lights[li].dir, normal, r0, alpha2, rcp_smith_gwo, n_dot_l));
        res  = egl_crgb_add(res, egl_crgb_mul(ps->lights[li].illuminance, brdf));
    }
    res = egl_crgb_sat(res);
    egl_psout_export_rt0(out_, EGL_RGBA(res.r, res.g, res.b, 1.0f));
}

static egl_p3g_mesh s_lit_monkey;

static int lit_monkey_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_mesh_monkey(&s_lit_monkey) != 0)
        return -1;
    if (egl_demo_asset_tex_color_metalness(&s_lit_color_metalness, 0) != 0)
        return -1;
#if EGL_DEMO_ENABLE_PBR_TEXTURES
    if (egl_demo_asset_tex_normal_roughness(&s_lit_normal_roughness, 0) != 0)
        return -1;
#endif
    egl_sampler2d_init(&s_lit_smp, pixfmt_r8g8b8a8, texfilter_linear, texaddr_wrap);
    return 0;
}

static void lit_monkey_render(egl_demo_ctx* ctx_)
{
    egl_psc_p3g_mesh pso;
    lit_ps           ps;
    egl_mat33f       obj_rot;
    egl_tform3f      object_to_world, world_to_object;
    // exposure of the demo parameter (50 = the light levels of the reference)
    float            exposure = egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) / 50.0f;

    egl_m33_set_rotation_xyz(&obj_rot, -1.7f + ctx_->frame_time * LIT_MONKEY_RATE_X,
                             -0.5f + ctx_->frame_time * LIT_MONKEY_RATE_Y, 0.0f);
    object_to_world = egl_tf3_make(&obj_rot, EGL_V3(0.0f, 0.0f, 0.0f));
    egl_tf3_inv(&world_to_object, &object_to_world);

    ps.view_opos = egl_v3_mul_tf3(egl_cam_world_pos(&ctx_->cam), &world_to_object);
    // light 0 follows the light controls, light 1 is a fixed fill light
    ps.lights[0].dir         = egl_v3_unit(egl_m33_mul_v3(&obj_rot, ctx_->light_dir));
    ps.lights[0].illuminance = EGL_RGB(10.0f * exposure, 5.0f * exposure, 2.0f * exposure);
    ps.lights[1].dir         = egl_m33_mul_v3(&obj_rot, EGL_V3(1.0f, 1.0f, -2.0f));
    ps.lights[1].illuminance = EGL_RGB(2.0f * exposure, 2.0f * exposure, 2.0f * exposure);

    egl_psc_p3g_mesh_init(&pso, lit_vs_exec, lit_ps_exec);
    egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(lit_psin),
                            egl_ptvpos_vec4);
    pso.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
    pso.psc.depth_format = (uint8_t)depthfmt_uint16;
    egl_psc_set_shaders(&pso.psc, 0, 0, &ps, sizeof(ps));
    egl_psc_p3g_mesh_set_geometry(&pso, &s_lit_monkey, 0);
    egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &object_to_world);

    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);
    egl_demo_commit(ctx_, EGL_DEMO_FB_FORMAT);
}

static void lit_monkey_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_lit_monkey = {
    .name          = "06 LitMonkey",
    .param_name    = "Exposure",
    .param_default = 50.0f,
    .uses_camera   = 1,
    .uses_light    = 1,
    .default_dist  = 5.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = lit_monkey_init,
    .render        = lit_monkey_render,
    .deinit        = lit_monkey_deinit
};
#endif  // EGL_DEMO_ENABLE_LIT_MONKEY

#if EGL_DEMO_ENABLE_CLUSTER_CULLING
//============================================================================
// 07 ClusterCulling
//============================================================================
typedef struct cull_psin {
    egl_vec4f pos;
    egl_vec3f normal;
} cull_psin;

typedef struct cull_ps {
    egl_vec3f light_obj_dir;
} cull_ps;

static void cull_ps_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                         const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const cull_ps* ps = (const cull_ps*)ps_state_;
    const cull_psin* p0 = (const cull_psin*)v0_;
    const cull_psin* p1 = (const cull_psin*)v1_;
    const cull_psin* p2 = (const cull_psin*)v2_;
    egl_vec3f      normal;
    float          v;
    (void)pso_state_;
    (void)prim_idx_;

    // simple double sided n.l lighting
    normal = egl_v3_add(egl_v3_add(egl_v3_muls(p0->normal, bc_.x), egl_v3_muls(p1->normal, bc_.y)),
                        egl_v3_muls(p2->normal, bc_.z));
    v      = egl_abs_f(egl_v3_dot(normal, ps->light_obj_dir));
    egl_psout_export_rt0(out_, EGL_RGBA(v, v, v, 1.0f));
}

static egl_p3g_mesh s_cull_cup;
static egl_p3g_mesh s_cull_dragon;

static int cluster_culling_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_mesh_cup(&s_cull_cup) != 0)
        return -1;
    if (egl_demo_asset_mesh_dragon(&s_cull_dragon) != 0)
        return -1;
    return 0;
}

static void cluster_culling_render(egl_demo_ctx* ctx_)
{
    egl_vs_static_state vss;
    egl_psc_p3g_mesh    pso;
    egl_ps_color        ps_col;
    cull_ps             ps_light;
    float               time = ctx_->frame_time;
    egl_mat33f          cup_rot, dragon_rot;
    egl_vec3f           cup_pos = EGL_V3(0.0f, -7.0f, 0.0f);
    egl_vec3f           dragon_pos;
    egl_tform3f         cup_xform, dragon_xform;
    int                 use_debug_rendering;

    egl_m33_set_rotation_xyz(&cup_rot, -EGL_PI * 0.5f, -time * 0.5f, 0.0f);
    egl_m33_set_rotation_xyz(&dragon_rot, time * 0.123f, time * 0.321f, 0.0f);
    dragon_pos = EGL_V3(0.0f, sinf(time) * 4.0f + 2.0f, 0.0f);
    cup_xform    = egl_tf3_make(&cup_rot, cup_pos);
    dragon_xform = egl_tf3_make(&dragon_rot, dragon_pos);

    vss.adapter = &egl_vtx_adapt_p48n32;

    // the demo parameter sets when the overdraw debug view kicks in (0..20s)
    use_debug_rendering = time > (1.0f + egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) * 0.19f);
    if (use_debug_rendering) {
        // additive blending without depth test: the overdraw becomes visible
        egl_psc_p3g_mesh_init(&pso, egl_vs_static_pos, egl_ps_color_exec);
        egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(egl_vs_static_pos_psin),
                                egl_ptvpos_vec4);
        pso.psc.depth_format = (uint8_t)depthfmt_uint16;
        pso.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
        pso.psc.tbfc_mode    = (uint8_t)rstate_tbfc_none;
        pso.psc.debug_disable_pixel_depth_test = 1;
        pso.psc.blend_rt0    = (uint8_t)blendfunc_add;

        ps_col.color = EGL_RGBA(0.1f, 0.3f, 0.1f, 1.0f);
        egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_col, sizeof(ps_col));
        egl_psc_p3g_mesh_set_geometry(&pso, &s_cull_cup, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &cup_xform);
        egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);

        ps_col.color = EGL_RGBA(0.3f, 0.1f, 0.1f, 1.0f);
        egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_col, sizeof(ps_col));
        egl_psc_p3g_mesh_set_geometry(&pso, &s_cull_dragon, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &dragon_xform);
        egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);
    } else {
        // normal rendering of the cup
        egl_psc_p3g_mesh_init(&pso, egl_vs_static_pos_normal, cull_ps_exec);
        egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(egl_vertex_p48n32), (uint16_t)sizeof(cull_psin),
                                egl_ptvpos_vec4);
        pso.psc.rt0_fmt      = (uint8_t)EGL_DEMO_FB_FORMAT;
        pso.psc.depth_format = (uint8_t)depthfmt_uint16;
        ps_light.light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&cup_rot, ctx_->light_dir));
        egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_light, sizeof(ps_light));
        egl_psc_p3g_mesh_set_geometry(&pso, &s_cull_cup, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &cup_xform);
        egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);

        // and of the dragon (same PSO, different geometry/transform)
        ps_light.light_obj_dir = egl_v3_unit(egl_m33_mul_v3(&dragon_rot, ctx_->light_dir));
        egl_psc_set_shaders(&pso.psc, &vss, sizeof(vss), &ps_light, sizeof(ps_light));
        egl_psc_p3g_mesh_set_geometry(&pso, &s_cull_dragon, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &ctx_->cam, &dragon_xform);
        egl_graphics_device_dispatch_pso(&ctx_->dev.base, &pso.psc);
    }

    egl_demo_commit(ctx_, EGL_DEMO_FB_FORMAT);
}

static void cluster_culling_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_cluster_culling = {
    .name          = "07 ClusterCulling",
    .param_name    = "Overdraw after",
    .param_default = 21.0f,
    .uses_camera   = 1,
    .uses_light    = 1,
    .default_dist  = 25.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = cluster_culling_init,
    .render        = cluster_culling_render,
    .deinit        = cluster_culling_deinit
};
#endif  // EGL_DEMO_ENABLE_CLUSTER_CULLING
//----------------------------------------------------------------------------
