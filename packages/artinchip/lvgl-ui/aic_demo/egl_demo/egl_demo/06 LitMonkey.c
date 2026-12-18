//============================================================================
// EmberGL-C example 06: LitMonkey
//
// C port of the original 06_LitMonkey/src/app.cpp
//
// Physically based shading (Lambert + GGX) of a monkey with colour/metalness and
// normal/roughness textures. This is the most complex pixel shader of the
// examples and shows interpolated tangent frames (TBN) and multiple light
// sources stored in the PSO state.
//============================================================================

#include "egl_device_lib.h"
#include "egl_mesh.h"
#include "egl_vertex.h"
#include "egl_texture.h"

#define ENABLE_ROUGHNESS 1

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_p3g_monkey_data[] = {
#include "p3g_monkey.h"
};
static egl_p3g_mesh s_p3g_monkey;
typedef egl_vertex_p48tbn32uv32 vtx_monkey_t;

static const EGL_ALIGN(4) uint32_t s_ptx_color_metalness[] = {
#include "ptx_color_metalness.h"
};
static egl_texture s_tex_color_metalness;

#if ENABLE_ROUGHNESS
static const EGL_ALIGN(4) uint32_t s_ptx_normal_roughness[] = {
#include "ptx_normal_roughness.h"
};
static egl_texture s_tex_normal_roughness;
#endif

static egl_sampler2d s_smp_linear_wrap;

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
    PTV_SIZE       = 64 * 18 * 4
};

static egl_px_b5g6r5           s_rtile0[TILE_W * TILE_H];
static uint16_t                s_depth_tile[TILE_W * TILE_H];
static uint16_t                s_hiz_tile[TILE_W * TILE_H / rasterizer_hiz_tile_pixels];
static egl_rasterizer_dispatch s_dispatches[2];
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
    2,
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
// vs_static_brdf
//------------------------------------------------------------------------------
typedef struct ps_brdf_psin {
    egl_vec4f  pos;
    egl_vec3f  opos;
    egl_mat33f tbn;
    egl_vec2f  uv;
} ps_brdf_psin;

typedef struct vs_static_brdf_vsout {
    egl_vec3f  opos;
    egl_mat33f tbn;
    egl_vec2f  uv;
} vs_static_brdf_vsout;

static void vs_static_brdf_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                                const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const egl_psc_p3g_mesh_pso_state* ps  = (const egl_psc_p3g_mesh_pso_state*)pso_state_;
    ps_brdf_psin*                     out = (ps_brdf_psin*)out_ptv_;
    vs_static_brdf_vsout              vo;
    (void)vs_state_;
    (void)vidx_;

    vo.opos  = egl_vtx_p48tbn32uv32_get_pos(vin_, tstate_);
    out->pos = egl_v4_mul_m44(egl_v4_from_v3(vo.opos, 1.0f), &ps->obj_to_proj);
    vo.tbn   = egl_vtx_p48tbn32uv32_get_tbn(vin_, tstate_);
    vo.uv    = egl_vtx_p48tbn32uv32_get_uv(vin_, tstate_);

    out->opos = vo.opos;
    out->tbn  = vo.tbn;
    out->uv   = vo.uv;
}

//------------------------------------------------------------------------------
// BRDF helpers
//------------------------------------------------------------------------------
static egl_color_rgbf fresnel_schlick(egl_color_rgbf r0_, float n_dot_wi_)
{
    float f = powf(1.0f - n_dot_wi_, 5.0f);
    return egl_crgb_add(r0_, egl_crgb_muls(egl_crgb_sub(EGL_RGB_ONE(), r0_), f));
}

static float rcp_smith_gterm(float n_dot_v_, float alpha2_)
{
    return n_dot_v_ + sqrtf(alpha2_ + n_dot_v_ * n_dot_v_ * (1.0f - alpha2_));
}

static egl_color_rgbf brdf_ggx(egl_vec3f wo_, egl_vec3f wi_, egl_vec3f n_, egl_color_rgbf r0_,
                               float alpha2_, float rcp_smith_gwo_, float n_dot_wi_)
{
    float n_dot_h       = egl_sat(egl_v3_dot(n_, egl_v3_unit(egl_v3_add(wo_, wi_))));
    float ndf_denom     = n_dot_h * n_dot_h * (alpha2_ - 1.0f) + 1.0f;
    float rcp_smith_gwi = rcp_smith_gterm(n_dot_wi_, alpha2_);
    float k             = n_dot_wi_ * alpha2_;
    float denom         = EGL_PI * ndf_denom * ndf_denom * rcp_smith_gwo_ * rcp_smith_gwi;
    return egl_crgb_muls(fresnel_schlick(r0_, n_dot_wi_), k * egl_rcp_z(denom));
}

//------------------------------------------------------------------------------
// ps_lambert_ggx
//------------------------------------------------------------------------------
typedef struct directional_light {
    egl_vec3f      dir;
    egl_color_rgbf illuminance;
} directional_light;

#define NUM_LIGHTS 2

typedef struct ps_lambert_ggx {
    egl_vec3f         view_opos;
    directional_light lights[NUM_LIGHTS];
} ps_lambert_ggx;

static egl_mat33f mat33_weighted(const egl_mat33f* a_, const egl_mat33f* b_, const egl_mat33f* c_, egl_vec3f bc_)
{
    egl_mat33f r;
    r.x = egl_v3_add(egl_v3_add(egl_v3_muls(a_->x, bc_.x), egl_v3_muls(b_->x, bc_.y)), egl_v3_muls(c_->x, bc_.z));
    r.y = egl_v3_add(egl_v3_add(egl_v3_muls(a_->y, bc_.x), egl_v3_muls(b_->y, bc_.y)), egl_v3_muls(c_->y, bc_.z));
    r.z = egl_v3_add(egl_v3_add(egl_v3_muls(a_->z, bc_.x), egl_v3_muls(b_->z, bc_.y)), egl_v3_muls(c_->z, bc_.z));
    return r;
}

static void ps_lambert_ggx_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_lambert_ggx* ps = (const ps_lambert_ggx*)ps_state_;
    const ps_brdf_psin*   p0 = (const ps_brdf_psin*)v0_;
    const ps_brdf_psin*   p1 = (const ps_brdf_psin*)v1_;
    const ps_brdf_psin*   p2 = (const ps_brdf_psin*)v2_;
    egl_vec3f             opos, v, normal;
    egl_mat33f            tbn;
    egl_vec2f             uv;
    egl_color_rgbaf       color_metalness, normal_roughness;
    egl_color_rgbf        color, r0, albedo, res;
    float                 metalness, roughness, alpha, alpha2, rcp_smith_gwo;
    unsigned              li;

    (void)pso_state_;
    (void)prim_idx_;

    opos = egl_v3_add(egl_v3_add(egl_v3_muls(p0->opos, bc_.x), egl_v3_muls(p1->opos, bc_.y)), egl_v3_muls(p2->opos, bc_.z));
    tbn  = mat33_weighted(&p0->tbn, &p1->tbn, &p2->tbn, bc_);
    uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
    uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;

    egl_sampler2d_sample_rgbaf(&s_smp_linear_wrap, &color_metalness, &s_tex_color_metalness, uv);
#if ENABLE_ROUGHNESS
    egl_sampler2d_sample_rgbaf(&s_smp_linear_wrap, &normal_roughness, &s_tex_normal_roughness, uv);
#else
    normal_roughness = EGL_RGBA(0.1f, 0.2f, 0.3f, 0.0f);
#endif
    color             = egl_crgba_to_rgb(color_metalness);
    metalness         = color_metalness.a;
    r0                = egl_crgb_lerp(EGL_RGB(0.04f, 0.04f, 0.04f), color, metalness);
    albedo            = egl_crgb_muls(color, 1.0f - metalness);
    normal            = egl_v3_mul_m33(egl_v3_madd(EGL_V3(normal_roughness.r, normal_roughness.g, normal_roughness.b), 2.0f, -1.0f), &tbn);
    roughness         = normal_roughness.a;
    alpha             = roughness * roughness;
    alpha2            = alpha * alpha;

    v             = egl_v3_unit(egl_v3_sub(ps->view_opos, opos));
    rcp_smith_gwo = rcp_smith_gterm(egl_sat(egl_v3_dot(normal, v)), alpha2);
    res           = EGL_RGB_ZERO();
    for (li = 0; li < NUM_LIGHTS; ++li) {
        float        n_dot_l = egl_sat(egl_v3_dot(ps->lights[li].dir, normal));
        egl_color_rgbf brdf  = egl_crgb_muls(albedo, n_dot_l);
        brdf                 = egl_crgb_add(brdf, brdf_ggx(v, ps->lights[li].dir, normal, r0, alpha2, rcp_smith_gwo, n_dot_l));
        res                  = egl_crgb_add(res, egl_crgb_mul(ps->lights[li].illuminance, brdf));
    }
    res = egl_crgb_sat(res);
    egl_psout_export_rt0(out_, EGL_RGBA(res.r, res.g, res.b, 0.0f));
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    egl_psc_p3g_mesh pso;
    ps_lambert_ggx   ps;
    egl_mat44f       view2proj;
    egl_tform3f      identity;
    float            s_rot_x = -1.7f, s_rot_y = -0.5f;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_p3g_mesh_init(&s_p3g_monkey, s_p3g_monkey_data);
    egl_texture_init(&s_tex_color_metalness, s_ptx_color_metalness);
#if ENABLE_ROUGHNESS
    egl_texture_init(&s_tex_normal_roughness, s_ptx_normal_roughness);
#endif
    egl_sampler2d_init(&s_smp_linear_wrap, pixfmt_r8g8b8a8, texfilter_linear, texaddr_wrap);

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

    while (1) {
        egl_vec3f   obj_pos = EGL_V3(0.0f, 0.0f, 3.0f);
        egl_mat33f  obj_rot;
        egl_tform3f object_to_world, world_to_object;

        egl_m33_set_rotation_xyz(&obj_rot, s_rot_x, s_rot_y, 0.0f);
        s_rot_x += 0.0123f;
        s_rot_y += 0.0321f;

        object_to_world = egl_tf3_make(&obj_rot, obj_pos);
        egl_tf3_inv(&world_to_object, &object_to_world);

        ps.view_opos     = egl_v3_mul_tf3(egl_cam_world_pos(&s_camera), &world_to_object);
        ps.lights[0].dir = egl_v3_unit(egl_m33_mul_v3(&obj_rot, EGL_V3(-1.0f, -1.0f, -1.0f)));
        ps.lights[0].illuminance = EGL_RGB(10.0f, 5.0f, 2.0f);
        ps.lights[1].dir = egl_m33_mul_v3(&obj_rot, EGL_V3(1.0f, 1.0f, -2.0f));
        ps.lights[1].illuminance = EGL_RGB(2.0f, 2.0f, 2.0f);

        egl_psc_p3g_mesh_init(&pso, vs_static_brdf_exec, ps_lambert_ggx_exec);
        egl_psc_set_vertex_info(&pso.psc, (uint16_t)sizeof(vtx_monkey_t), (uint16_t)sizeof(ps_brdf_psin), egl_ptvpos_vec4);
        pso.psc.rt0_fmt      = (uint8_t)EGL_FB_FORMAT;
        pso.psc.depth_format = (uint8_t)depthfmt_uint16;
        egl_psc_set_shaders(&pso.psc, 0, 0, &ps, sizeof(ps));

        egl_psc_p3g_mesh_set_geometry(&pso, &s_p3g_monkey, 0);
        egl_psc_p3g_mesh_set_transform(&pso, &s_camera, &object_to_world);

        egl_graphics_device_dispatch_pso(&s_gfx_device, &pso.psc);
        egl_graphics_device_commit(&s_gfx_device);
    }
}
//----------------------------------------------------------------------------
