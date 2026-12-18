//============================================================================
// EmberGL-C example 05: Speedometer
//
// C port of the original 05_Speedometer/src/app.cpp
//
// A 2D gauge: the background is drawn with the immediate mode fast_draw_rect()
// and the needle is a small geometry cluster rasterized by the deferred
// rasterizer. A custom tile shader composites the needle over the background
// when the tile is transferred to the panel.
//============================================================================

#include "egl_device_lib.h"
#include "egl_shaders.h"
#include "at32f435_437.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_ptx_gauge_bg[] = {
#include "ptx_gauge_bg.h"
};
static egl_texture   s_tex_gauge_bg;
static egl_sampler2d s_smp_gauge_bg;

static const EGL_ALIGN(4) uint32_t s_ptx_gauge_needle[] = {
#include "ptx_gauge_needle.h"
};
static egl_texture   s_tex_gauge_needle;
static egl_sampler2d s_smp_gauge_needle;

//------------------------------------------------------------------------------
// needle geometry
//------------------------------------------------------------------------------
typedef struct vertex_needle {
    egl_vec2f pos;
} vertex_needle;

static vertex_needle s_needle_vertices[8];
static const uint8_t s_needle_indices[12] = {0, 1, 2, 1, 3, 2, 4, 5, 6, 5, 7, 6};

typedef struct ps_needle_psin {
    egl_vec2f pos;
    egl_vec2f uv;
} ps_needle_psin;

//------------------------------------------------------------------------------
// rasterizer memory
//
// The render target format is r5g5b5a1 (the alpha channel is needed to
// composite the needle over the background), so a custom tile shader
// (tshader_gauge) replaces the default frame buffer conversion.
//------------------------------------------------------------------------------
enum {
    TILE_W         = 64,
    TILE_H         = 64,
    NUM_TILES      = (EGL_FB_WIDTH + TILE_W - 1) / TILE_W * ((EGL_FB_HEIGHT + TILE_H - 1) / TILE_H),
    NUM_CLUSTERS   = 16,
    NUM_STRIPS     = 16,
    STRIP_CLUSTERS = 32,
    PSOSTORE_SIZE  = 2048,
    VCACHE_SIZE    = 2048,
    PTV_SIZE       = 128
};

static egl_px_r5g5b5a1         s_rtile0[TILE_W * TILE_H];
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
    pixfmt_r5g5b5a1,
    pixfmt_none,
    pixfmt_none,
    pixfmt_none,
    depthfmt_none,     /* no depth buffer needed for the gauge */
    0,                 /* depth_hiz */
    2,
    PSOSTORE_SIZE,
    256,
    NUM_CLUSTERS,
    NUM_STRIPS,
    STRIP_CLUSTERS,
    PTV_SIZE,
    VCACHE_SIZE,
    0, 0,
    { s_rtile0, 0, 0, 0 },
    0,                 /* depth */
    0,                 /* hiz */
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

//------------------------------------------------------------------------------
// vs_gauge_needle
//------------------------------------------------------------------------------
static void vs_gauge_needle_exec(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                                 const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const vertex_needle* vin = (const vertex_needle*)vin_;
    ps_needle_psin*      out = (ps_needle_psin*)out_ptv_;
    (void)vs_state_;
    (void)pso_state_;
    (void)tstate_;

    out->pos = vin->pos;
    out->uv  = EGL_V2((float)(vidx_ & 1), (float)(vidx_ >> 1));
}

//------------------------------------------------------------------------------
// ps_gauge_needle
//------------------------------------------------------------------------------
static void ps_gauge_needle_exec(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                                 const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const ps_needle_psin* p0 = (const ps_needle_psin*)v0_;
    const ps_needle_psin* p1 = (const ps_needle_psin*)v1_;
    const ps_needle_psin* p2 = (const ps_needle_psin*)v2_;
    (void)ps_state_;
    (void)pso_state_;

    if (prim_idx_ < 2) {
        egl_vec2f      uv;
        egl_px_r5g5b5a1 smp;
        uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
        uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;
        egl_sampler2d_sample_px(&s_smp_gauge_needle, &smp, pixfmt_r5g5b5a1, &s_tex_gauge_needle, uv);
        if (smp & 0x8000u)  /* alpha bit of r5g5b5a1 */
            egl_psout_export_rt0_px(out_, &smp, pixfmt_r5g5b5a1);
    }
}

//------------------------------------------------------------------------------
// tshader_gauge
//
// Composites the rendered needle (with alpha) over the gauge background. When
// the intermediate pixel is transparent the background texture is sampled at
// the absolute screen position instead.
//------------------------------------------------------------------------------
static void tshader_gauge_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                               const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                               size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    const egl_px_r5g5b5a1 smp = ((const egl_px_r5g5b5a1*)rts_[0])[src_px_offs_];
    (void)state_;
    (void)dt_;
    if (smp & 0x8000u) {
        egl_px_copy(dst_px_, dst_fmt_, &smp, pixfmt_r5g5b5a1);
        return;
    }
    {
        egl_color_rgbaf col;
        egl_sampler2d_sample_rgbaf(&s_smp_gauge_bg, &col, &s_tex_gauge_bg,
                                   EGL_V2(((float)x_ + 0.5f) / (float)EGL_FB_WIDTH,
                                          ((float)y_ + 0.5f) / (float)EGL_FB_HEIGHT));
        egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, col.a);
    }
}

static egl_tile_shader s_tshader_gauge = {
    tshader_gauge_exec,
    0
};
//----------------------------------------------------------------------------

//============================================================================
// update_gauge_needle
//============================================================================
static void update_gauge_needle(float normalized_speed_)
{
    float      rcp_aspect_ratio = (float)egl_texture_height(&s_tex_gauge_bg) / (float)egl_texture_width(&s_tex_gauge_bg);
    egl_vec2f  needle_center_pos = EGL_V2(0.0f, -0.3f);
    const float needle_base_offset = -0.233f;
    const float angle_speed_0      = 3.6f;
    const float angle_speed_max    = -0.46f;

    float needle_half_width = (float)egl_texture_width(&s_tex_gauge_needle) / (float)egl_texture_width(&s_tex_gauge_bg);
    float needle_length     = 2.0f * (float)egl_texture_height(&s_tex_gauge_needle) / (float)egl_texture_height(&s_tex_gauge_bg);
    float angle             = egl_lerp(angle_speed_0, angle_speed_max, normalized_speed_);
    float cos_angle         = cosf(angle), sin_angle = sinf(angle);
    egl_vec2f needle_base, needle_tip, needle_right;

    needle_base.x  = needle_center_pos.x + cos_angle * needle_base_offset;
    needle_base.y  = needle_center_pos.y + sin_angle * needle_base_offset;
    needle_tip.x   = needle_base.x + cos_angle * needle_length;
    needle_tip.y   = needle_base.y + sin_angle * needle_length;
    needle_right.x = sin_angle * needle_half_width;
    needle_right.y = -cos_angle * needle_half_width;

    egl_mem_copy(s_needle_vertices + 4, s_needle_vertices, sizeof(s_needle_vertices) / 2);

    s_needle_vertices[0].pos = EGL_V2((needle_tip.x - needle_right.x) * rcp_aspect_ratio, needle_tip.y - needle_right.y);
    s_needle_vertices[1].pos = EGL_V2((needle_tip.x + needle_right.x) * rcp_aspect_ratio, needle_tip.y + needle_right.y);
    s_needle_vertices[2].pos = EGL_V2((needle_base.x - needle_right.x) * rcp_aspect_ratio, needle_base.y - needle_right.y);
    s_needle_vertices[3].pos = EGL_V2((needle_base.x + needle_right.x) * rcp_aspect_ratio, needle_base.y + needle_right.y);

    {
        egl_psc_geometry_cluster needle_pso;
        egl_psc_geometry_cluster_init(&needle_pso, vs_gauge_needle_exec, ps_gauge_needle_exec);
        egl_psc_set_vertex_info(&needle_pso.psc, (uint16_t)sizeof(vertex_needle), (uint16_t)sizeof(ps_needle_psin), egl_ptvpos_vec2);
        needle_pso.psc.rt0_fmt    = (uint8_t)pixfmt_r5g5b5a1;
        needle_pso.psc.depth_format = (uint8_t)depthfmt_none;
        needle_pso.psc.tbfc_mode  = (uint8_t)rstate_tbfc_none;
        egl_psc_geometry_cluster_set_geometry(&needle_pso, s_needle_vertices, 8, s_needle_indices, 4);
        egl_graphics_device_dispatch_pso(&s_gfx_device, &needle_pso.psc);
        egl_graphics_device_commit_tshader(&s_gfx_device, &s_tshader_gauge);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_rasterizer_memory_init(&s_gfx_device_mem, &s_gfx_device);
    egl_graphics_device_clear_depth(&s_gfx_device, cleardepth_max);

    egl_texture_init(&s_tex_gauge_bg, s_ptx_gauge_bg);
    egl_texture_init(&s_tex_gauge_needle, s_ptx_gauge_needle);
    egl_sampler2d_init(&s_smp_gauge_bg, pixfmt_r5g6b5, texfilter_linear, texaddr_wrap);
    egl_sampler2d_init(&s_smp_gauge_needle, pixfmt_r5g5b5a1, texfilter_point, texaddr_wrap);
    egl_mem_zero(s_needle_vertices, sizeof(s_needle_vertices));

    // draw the gauge background over the whole display
    {
        egl_ips_texture bg;
        egl_ips         ips;
        egl_ips_texture_set(&bg, &s_tex_gauge_bg, 0, 0,
                            1.0f / (float)EGL_FB_WIDTH, 1.0f / (float)EGL_FB_HEIGHT, 0, 0);
        bg.sampler = s_smp_gauge_bg;
        ips.exec   = egl_ips_texture_exec;
        ips.state  = &bg;
        egl_graphics_device_fast_draw_rect(&s_gfx_device, 0, 0, EGL_FB_WIDTH, EGL_FB_HEIGHT, &ips);
    }

    while (1) {
        // speedometer animation
        float t     = 0.3f * (float)TMR1->cval / 1000.0f + 9.7f;
        float speed = egl_clamp_f(0.2f + 0.15f * sinf(t) + 0.075f * sinf(t * 2.27f), 0.0f, 1.0f);

        update_gauge_needle(speed);

        {
            egl_psc_geometry_cluster needle_pso;
            egl_psc_geometry_cluster_init(&needle_pso, vs_gauge_needle_exec, ps_gauge_needle_exec);
            egl_psc_set_vertex_info(&needle_pso.psc, (uint16_t)sizeof(vertex_needle), (uint16_t)sizeof(ps_needle_psin), egl_ptvpos_vec2);
            needle_pso.psc.rt0_fmt      = (uint8_t)pixfmt_r5g5b5a1;
            needle_pso.psc.depth_format = (uint8_t)depthfmt_none;
            needle_pso.psc.tbfc_mode    = (uint8_t)rstate_tbfc_none;
            egl_psc_geometry_cluster_set_geometry(&needle_pso, s_needle_vertices, 8, s_needle_indices, 4);
            egl_graphics_device_dispatch_pso(&s_gfx_device, &needle_pso.psc);
            egl_graphics_device_commit_tshader(&s_gfx_device, &s_tshader_gauge);
        }
    }
}
//----------------------------------------------------------------------------
