//============================================================================
// EGL demos: 2D ports (immediate mode rasterizer demos)
//
//   00 Hello Rect     - two animated rectangles drawn with draw_rect()
//   01 Textured Rects - a textured quad with different scales / filters / modes
//   05 Speedometer    - gauge background + needle geometry cluster
//
// These are ports of the matching apps in egl_demo/egl_demo/ (the reference
// sources are not compiled), adapted to a canvas of arbitrary size and driven
// by the shared egl_demo_ctx.
//============================================================================

#include "egl_demo_render.h"
#include "egl_demo_assets.h"
//----------------------------------------------------------------------------

//============================================================================
// shared helpers
//============================================================================
// animate a ramp that starts at frame 0 so that switching demos doesn't jump
static uint8_t anim_frame8(const egl_demo_ctx* ctx_, float rate_)
{
    return (uint8_t)((uint32_t)(ctx_->frame_time * rate_) & 0xffu);
}
//----------------------------------------------------------------------------

#if EGL_DEMO_ENABLE_HELLO_RECT
//============================================================================
// 00 Hello Rect
//
// Pixel shader of the original example: the red/green channels encode the
// position inside the rectangle, the blue channel is the animation frame.
//============================================================================
typedef struct hello_rect_shader {
    int16_t x, y;
    uint8_t frame;
} hello_rect_shader;

static void hello_rect_ps(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const hello_rect_shader* s = (const hello_rect_shader*)state_;
    uint8_t                  r = (uint8_t)((uint8_t)(x_ - (uint16_t)s->x) * 3);
    uint8_t                  g = (uint8_t)((uint8_t)(y_ - (uint16_t)s->y) * 3);

    // alpha is 1: the canvas is opaque
    egl_px_set_rgba8(dst_px_, dst_fmt_, r, g, s->frame, 255);
}
//----

static int hello_rect_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    return 0;
}

static void hello_rect_render(egl_demo_ctx* ctx_)
{
    int             w = ctx_->fb_width, h = ctx_->fb_height;
    int             size;
    int16_t         x1, x2, y;
    uint8_t         frame = anim_frame8(ctx_, 60.0f);
    hello_rect_shader sh1, sh2;
    egl_ips         ips1, ips2;

    // the demo parameter scales the rectangles (0..100 -> 0..50% of the height)
    size = (int)((float)egl_min_i32(w, h) * egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f) / 200.0f);
    if (size < 16)
        size = 16;
    if (size > egl_min_i32(w, h))
        size = egl_min_i32(w, h);

    x1 = (int16_t)(w / 2);
    x2 = (int16_t)(w / 2 - size);
    y  = (int16_t)(h / 2 - size / 2);

    egl_demo_draw_background(ctx_);

    sh1.x     = x1;
    sh1.y     = y;
    sh1.frame = frame;
    ips1.exec  = hello_rect_ps;
    ips1.state = &sh1;
    egl_graphics_device_draw_rect(&ctx_->dev.base, x1, y, (uint16_t)size, (uint16_t)size, &ips1);

    sh2.x     = x2;
    sh2.y     = y;
    sh2.frame = (uint8_t)(255 - frame);
    ips2.exec  = hello_rect_ps;
    ips2.state = &sh2;
    egl_graphics_device_draw_rect(&ctx_->dev.base, x2, y, (uint16_t)size, (uint16_t)size, &ips2);
}

static void hello_rect_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_hello_rect = {
    .name          = "00 Hello Rect",
    .param_name    = "Rect size",
    .param_default = 50.0f,
    .uses_camera   = 0,
    .uses_light    = 0,
    .default_dist  = 4.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = hello_rect_init,
    .render        = hello_rect_render,
    .deinit        = hello_rect_deinit
};
#endif  // EGL_DEMO_ENABLE_HELLO_RECT

#if EGL_DEMO_ENABLE_TEXTURED_RECTS
//============================================================================
// 01 Textured Rects
//
// Cycles through five variants of a textured quad: downscale, upscale, flipped
// and tinted, wrap address mode, and non-uniform scaling.
//============================================================================
typedef struct textured_rect_shader {
    const egl_texture* tex;
    int16_t            x, y;
    float              scale_x, scale_y;
    egl_color_rgbaf    tint;
    egl_sampler2d      sampler;
} textured_rect_shader;

static void textured_rect_ps(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const textured_rect_shader* s = (const textured_rect_shader*)state_;
    egl_color_rgbaf             col;
    float                       u = ((float)((int32_t)x_ - s->x) + 0.5f) * s->scale_x;
    float                       v = ((float)((int32_t)y_ - s->y) + 0.5f) * s->scale_y;

    egl_sampler2d_sample_rgbaf(&s->sampler, &col, s->tex, EGL_V2(u, v));
    col = egl_crgba_mul(col, s->tint);
    // the sampled texture has no alpha: the canvas is opaque
    egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, 1.0f);
}
//----

static egl_texture s_tex_rects;

static int textured_rects_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_tex_smiley(&s_tex_rects, 0) != 0)
        return -1;
    return 0;
}

static void textured_rects_render(egl_demo_ctx* ctx_)
{
    int                 w = ctx_->fb_width, h = ctx_->fb_height;
    int                 variant = (int)((uint32_t)(ctx_->frame_time * 2.0f) % 5u);
    float               sc;
    int                 qw, qh;
    int16_t             x, y;
    textured_rect_shader sh;
    egl_ips             ips;

    // keep the quad proportional on every display size; the demo parameter
    // scales it (50 = original size)
    sc = (float)egl_min_i32(w, h) / 320.0f;
    sc *= egl_clamp_f(ctx_->prm.custom, 1.0f, 100.0f) / 50.0f;
    sc = egl_clamp_f(sc, 0.2f, 6.0f);

    qw = (int)(64.0f * sc);
    qh = (int)(64.0f * sc);
    if (variant == 1) {
        // upscale: a bigger quad than the 64x64 texture
        qw *= 2;
        qh *= 2;
    } else if (variant == 4) {
        // non-uniform scaling squeezes the texture
        qw *= 2;
    }

    x = (int16_t)(w / 2 - qw / 2);
    y = (int16_t)(h / 2 - qh / 2);

    egl_demo_draw_background(ctx_);

    sh.tex     = &s_tex_rects;
    sh.tint    = EGL_RGBA_ONE();
    sh.scale_x = 1.0f / (float)qw;
    sh.scale_y = 1.0f / (float)qh;
    sh.x       = x;
    sh.y       = y;
    ips.exec   = textured_rect_ps;
    ips.state  = &sh;

    if (variant == 2) {
        // vertically flipped and tinted
        sh.tint    = EGL_RGBA(1.0f, 0.5f, 0.5f, 1.0f);
        sh.scale_y = -1.0f / (float)qh;
        sh.y       = (int16_t)(y + qh);
    } else if (variant == 3) {
        // wrap address mode: tile the texture twice in both directions
        sh.scale_x = 2.0f / (float)qw;
        sh.scale_y = 2.0f / (float)qh;
    }

    egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear,
                       variant == 3 ? texaddr_wrap : texaddr_clamp);
    egl_graphics_device_draw_rect(&ctx_->dev.base, x, y, (uint16_t)qw, (uint16_t)qh, &ips);
}

static void textured_rects_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
}

const egl_demo_scene egl_demo_scene_textured_rects = {
    .name          = "01 Textured Rects",
    .param_name    = "Quad size",
    .param_default = 50.0f,
    .uses_camera   = 0,
    .uses_light    = 0,
    .default_dist  = 4.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &egl_demo_mem_shared,
    .init          = textured_rects_init,
    .render        = textured_rects_render,
    .deinit        = textured_rects_deinit
};
#endif  // EGL_DEMO_ENABLE_TEXTURED_RECTS

#if EGL_DEMO_ENABLE_SPEEDOMETER
//============================================================================
// 05 Speedometer
//
// The background is an immediate mode textured quad covering the whole canvas.
// The needle is a small geometry cluster rendered into an r5g5b5a1 render
// target, and a custom tile shader composites it over the background texture.
//
// The needle needs an alpha channel, so this demo brings its own rasterizer
// memory whose render target is r5g5b5a1 (the tile buffers of the other demos
// are 32bpp). That keeps the tile layout and the tile shader format consistent.
//============================================================================
enum {
    GAUGE_TILE_W         = 64,
    GAUGE_TILE_H         = 64,
    GAUGE_NUM_TILES      = ((EGL_DEMO_CANVAS_MAX_W + GAUGE_TILE_W - 1) / GAUGE_TILE_W) *
                           ((EGL_DEMO_CANVAS_MAX_H + GAUGE_TILE_H - 1) / GAUGE_TILE_H),
    GAUGE_NUM_CLUSTERS   = 16,
    /* the needle is a single whole-screen cluster, so it gets binned into every
       tile: one cluster strip per tile is needed (the reference example used 16,
       which overflows -- and asserts -- on anything bigger than a 256x256 area) */
    GAUGE_NUM_STRIPS     = GAUGE_NUM_TILES,
    GAUGE_STRIP_CLUSTERS = 8,
    GAUGE_PSOSTORE_SIZE  = 1024,
    GAUGE_PTV_SIZE       = 256
};

typedef struct gauge_vertex {
    egl_vec2f pos;
} gauge_vertex;

typedef struct gauge_psin {
    egl_vec2f pos;
    egl_vec2f uv;
} gauge_psin;

static egl_px_r5g5b5a1         s_gauge_rt[GAUGE_TILE_W * GAUGE_TILE_H];
static egl_rasterizer_dispatch s_gauge_dispatches[2];
static uint32_t                s_gauge_pso_store[GAUGE_PSOSTORE_SIZE / 4];
static egl_rasterizer_tile     s_gauge_tiles[GAUGE_NUM_TILES];
static uint16_t                s_gauge_tile_map[GAUGE_NUM_TILES];
static egl_rasterizer_cluster  s_gauge_clusters[GAUGE_NUM_CLUSTERS];
static EGL_ALIGN(4) uint8_t    s_gauge_strips[EGL_CLUSTER_STRIP_SIZE(GAUGE_STRIP_CLUSTERS) * GAUGE_NUM_STRIPS];
static uint32_t                s_gauge_ptv[GAUGE_PTV_SIZE / 4];

static egl_rasterizer_memory s_gauge_mem = {
    .tile_width          = GAUGE_TILE_W,
    .tile_height         = GAUGE_TILE_H,
    .tile_order          = tileorder_morton,
    .num_tile_buffers    = 1,
    .rt0_fmt             = pixfmt_r5g5b5a1,
    .rt1_fmt             = pixfmt_none,
    .rt2_fmt             = pixfmt_none,
    .rt3_fmt             = pixfmt_none,
    .depth_format        = depthfmt_none, /* the gauge needs no depth buffer */
    .depth_hiz           = 0,
    .max_dispatches      = 2,
    .pso_store_size      = GAUGE_PSOSTORE_SIZE,
    .max_pso_state_size  = 128,
    .max_clusters        = GAUGE_NUM_CLUSTERS,
    .max_cluster_strips  = GAUGE_NUM_STRIPS,
    .num_strip_clusters  = GAUGE_STRIP_CLUSTERS,
    .max_ptv_buffer_size = GAUGE_PTV_SIZE,
    .vcache_size         = 0,
    .max_dma_transfers   = 0,
    .dma_buffer_px       = 0,
    .rt                  = { s_gauge_rt, 0, 0, 0 },
    .depth               = 0,
    .hiz                 = 0,
    .dispatches          = s_gauge_dispatches,
    .pso_store           = s_gauge_pso_store,
    .tiles               = s_gauge_tiles,
    .tile_map            = s_gauge_tile_map,
    .clusters            = s_gauge_clusters,
    .cluster_strips      = s_gauge_strips,
    .ptv_buffer          = s_gauge_ptv,
    .vcache_buf          = 0,
    .vcache_offs         = 0,
    .dma_buf             = 0,
    .dma_transfers       = 0
};

static gauge_vertex s_needle_vertices[4];
static const uint8_t s_needle_indices[6] = {0, 1, 2, 1, 3, 2};

static egl_texture s_tex_gauge_bg;
static egl_texture s_tex_gauge_needle;
static egl_sampler2d s_smp_gauge_bg;
static egl_sampler2d s_smp_gauge_needle;
static int           s_gauge_w, s_gauge_h;
static int           s_gauge_drawn_w = -1, s_gauge_drawn_h = -1;

//------------------------------------------------------------------------------
// background quad
//------------------------------------------------------------------------------
typedef struct gauge_bg_ips {
    const egl_texture* tex;
    egl_sampler2d      sampler;
    int                width, height;
} gauge_bg_ips;

static void gauge_bg_ips_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const gauge_bg_ips* s = (const gauge_bg_ips*)state_;
    egl_color_rgbaf     col;

    egl_sampler2d_sample_rgbaf(&s->sampler, &col, s->tex,
                               EGL_V2(((float)x_ + 0.5f) / (float)s->width, ((float)y_ + 0.5f) / (float)s->height));
    egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, 1.0f);
}

//------------------------------------------------------------------------------
// needle shaders
//------------------------------------------------------------------------------
static void gauge_vs(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                     const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_)
{
    const gauge_vertex* vin = (const gauge_vertex*)vin_;
    gauge_psin*         out = (gauge_psin*)out_ptv_;
    (void)vs_state_;
    (void)pso_state_;
    (void)tstate_;

    out->pos = vin->pos;
    out->uv  = EGL_V2((float)(vidx_ & 1), (float)(vidx_ >> 1));
}

static void gauge_ps(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                     const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_)
{
    const gauge_psin* p0 = (const gauge_psin*)v0_;
    const gauge_psin* p1 = (const gauge_psin*)v1_;
    const gauge_psin* p2 = (const gauge_psin*)v2_;
    egl_vec2f         uv;
    egl_px_r5g5b5a1   smp;
    (void)ps_state_;
    (void)pso_state_;
    (void)prim_idx_;

    uv.x = p0->uv.x * bc_.x + p1->uv.x * bc_.y + p2->uv.x * bc_.z;
    uv.y = p0->uv.y * bc_.x + p1->uv.y * bc_.y + p2->uv.y * bc_.z;
    egl_sampler2d_sample_px(&s_smp_gauge_needle, &smp, pixfmt_r5g5b5a1, &s_tex_gauge_needle, uv);
    if (smp & 0x8000u) /* alpha bit of r5g5b5a1 */
        egl_psout_export_rt0_px(out_, &smp, pixfmt_r5g5b5a1);
}

//------------------------------------------------------------------------------
// compositing tile shader: needle over the gauge background
//------------------------------------------------------------------------------
static void gauge_tshader_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                               const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                               size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    const egl_px_r5g5b5a1 smp = ((const egl_px_r5g5b5a1*)rts_[0])[src_px_offs_];
    egl_color_rgbaf       col;
    (void)state_;
    (void)dt_;

    if (smp & 0x8000u) {
        egl_px_set_rgbaf(dst_px_, dst_fmt_, ((smp >> 0) & 31u) * (1.0f / 31.0f), ((smp >> 5) & 31u) * (1.0f / 31.0f),
                         ((smp >> 10) & 31u) * (1.0f / 31.0f), 1.0f);
        return;
    }
    // transparent needle pixel: show the background texture
    egl_sampler2d_sample_rgbaf(&s_smp_gauge_bg, &col, &s_tex_gauge_bg,
                               EGL_V2(((float)x_ + 0.5f) / (float)s_gauge_w, ((float)y_ + 0.5f) / (float)s_gauge_h));
    egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, 1.0f);
}

static egl_tile_shader s_gauge_tshader = {
    gauge_tshader_exec,
    0
};
//----

static void draw_gauge_background(egl_demo_ctx* ctx_)
{
    gauge_bg_ips bg;
    egl_ips      ips;

    bg.tex    = &s_tex_gauge_bg;
    bg.sampler = s_smp_gauge_bg;
    bg.width  = ctx_->fb_width;
    bg.height = ctx_->fb_height;
    ips.exec  = gauge_bg_ips_exec;
    ips.state = &bg;
    egl_graphics_device_fast_draw_rect(&ctx_->dev.base, 0, 0, (uint16_t)ctx_->fb_width,
                                       (uint16_t)ctx_->fb_height, &ips);
}

static void update_gauge_needle(float speed_)
{
    float      rcp_aspect_ratio = (float)egl_texture_height(&s_tex_gauge_bg) / (float)egl_texture_width(&s_tex_gauge_bg);
    egl_vec2f  needle_center_pos = EGL_V2(0.0f, -0.3f);
    const float needle_base_offset = -0.233f;
    const float angle_speed_0      = 3.6f;
    const float angle_speed_max    = -0.46f;

    float needle_half_width = (float)egl_texture_width(&s_tex_gauge_needle) / (float)egl_texture_width(&s_tex_gauge_bg);
    float needle_length     = 2.0f * (float)egl_texture_height(&s_tex_gauge_needle) / (float)egl_texture_height(&s_tex_gauge_bg);
    float angle             = egl_lerp(angle_speed_0, angle_speed_max, speed_);
    float cos_angle         = cosf(angle), sin_angle = sinf(angle);
    egl_vec2f needle_base, needle_tip, needle_right;

    needle_base.x  = needle_center_pos.x + cos_angle * needle_base_offset;
    needle_base.y  = needle_center_pos.y + sin_angle * needle_base_offset;
    needle_tip.x   = needle_base.x + cos_angle * needle_length;
    needle_tip.y   = needle_base.y + sin_angle * needle_length;
    needle_right.x = sin_angle * needle_half_width;
    needle_right.y = -cos_angle * needle_half_width;

    s_needle_vertices[0].pos = EGL_V2((needle_tip.x - needle_right.x) * rcp_aspect_ratio, needle_tip.y - needle_right.y);
    s_needle_vertices[1].pos = EGL_V2((needle_tip.x + needle_right.x) * rcp_aspect_ratio, needle_tip.y + needle_right.y);
    s_needle_vertices[2].pos = EGL_V2((needle_base.x - needle_right.x) * rcp_aspect_ratio, needle_base.y - needle_right.y);
    s_needle_vertices[3].pos = EGL_V2((needle_base.x + needle_right.x) * rcp_aspect_ratio, needle_base.y + needle_right.y);
}

//----
static int speedometer_init(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    if (egl_demo_asset_tex_gauge_bg(&s_tex_gauge_bg, 0) != 0)
        return -1;
    if (egl_demo_asset_tex_gauge_needle(&s_tex_gauge_needle, 0) != 0)
        return -1;

    egl_sampler2d_init(&s_smp_gauge_bg, pixfmt_r5g6b5, texfilter_linear, texaddr_wrap);
    egl_sampler2d_init(&s_smp_gauge_needle, pixfmt_r5g5b5a1, texfilter_point, texaddr_wrap);
    egl_mem_zero(s_needle_vertices, sizeof(s_needle_vertices));
    s_gauge_drawn_w = -1;
    s_gauge_drawn_h = -1;
    return 0;
}

static void speedometer_render(egl_demo_ctx* ctx_)
{
    egl_psc_geometry_cluster needle_pso;
    // the demo parameter sets how fast the needle sweeps (50 = original speed)
    float                        t = 9.7f + (0.05f + 0.005f * egl_clamp_f(ctx_->prm.custom, 0.0f, 100.0f)) *
                                              ctx_->frame_time;
    float                        speed;

    s_gauge_w = ctx_->fb_width;
    s_gauge_h = ctx_->fb_height;

    // the background only has to be redrawn when it was lost (first frame or
    // after a resize of the canvas)
    if (s_gauge_w != s_gauge_drawn_w || s_gauge_h != s_gauge_drawn_h) {
        draw_gauge_background(ctx_);
        s_gauge_drawn_w = s_gauge_w;
        s_gauge_drawn_h = s_gauge_h;
    }

    speed = egl_clamp_f(0.2f + 0.15f * sinf(t) + 0.075f * sinf(t * 2.27f), 0.0f, 1.0f);
    update_gauge_needle(speed);

    egl_psc_geometry_cluster_init(&needle_pso, gauge_vs, gauge_ps);
    egl_psc_set_vertex_info(&needle_pso.psc, (uint16_t)sizeof(gauge_vertex), (uint16_t)sizeof(gauge_psin),
                            egl_ptvpos_vec2);
    needle_pso.psc.rt0_fmt      = (uint8_t)pixfmt_r5g5b5a1;
    needle_pso.psc.depth_format = (uint8_t)depthfmt_none;
    needle_pso.psc.tbfc_mode    = (uint8_t)rstate_tbfc_none;
    egl_psc_geometry_cluster_set_geometry(&needle_pso, s_needle_vertices, 4, s_needle_indices, 2);

    egl_graphics_device_dispatch_pso(&ctx_->dev.base, &needle_pso.psc);
    egl_graphics_device_commit_tshader(&ctx_->dev.base, &s_gauge_tshader);
}

static void speedometer_deinit(egl_demo_ctx* ctx_)
{
    (void)ctx_;
    s_gauge_drawn_w = -1;
    s_gauge_drawn_h = -1;
}

const egl_demo_scene egl_demo_scene_speedometer = {
    .name          = "05 Speedometer",
    .param_name    = "Needle speed",
    .param_default = 50.0f,
    .uses_camera   = 0,
    .uses_light    = 0,
    .default_dist  = 4.0f,
    .near_plane    = 0.1f,
    .far_plane     = 100.0f,
    .mem           = &s_gauge_mem,
    .init          = speedometer_init,
    .render        = speedometer_render,
    .deinit        = speedometer_deinit
};
#endif  // EGL_DEMO_ENABLE_SPEEDOMETER
//----------------------------------------------------------------------------
