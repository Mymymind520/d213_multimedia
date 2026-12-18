//============================================================================
// EGL demo render context
//============================================================================

#include "egl_demo_render.h"
//----------------------------------------------------------------------------

//============================================================================
// scene registry
//============================================================================
#if EGL_DEMO_ENABLE_HELLO_RECT
extern const egl_demo_scene egl_demo_scene_hello_rect;
#endif
#if EGL_DEMO_ENABLE_TEXTURED_RECTS
extern const egl_demo_scene egl_demo_scene_textured_rects;
#endif
#if EGL_DEMO_ENABLE_ROTO_MONKEY
extern const egl_demo_scene egl_demo_scene_roto_monkey;
#endif
#if EGL_DEMO_ENABLE_MULTI_DISPATCH
extern const egl_demo_scene egl_demo_scene_multi_dispatch;
#endif
#if EGL_DEMO_ENABLE_TEX_CUBE
extern const egl_demo_scene egl_demo_scene_tex_cube;
#endif
#if EGL_DEMO_ENABLE_SPEEDOMETER
extern const egl_demo_scene egl_demo_scene_speedometer;
#endif
#if EGL_DEMO_ENABLE_LIT_MONKEY
extern const egl_demo_scene egl_demo_scene_lit_monkey;
#endif
#if EGL_DEMO_ENABLE_CLUSTER_CULLING
extern const egl_demo_scene egl_demo_scene_cluster_culling;
#endif
#if EGL_DEMO_ENABLE_TIGHT_MEM
extern const egl_demo_scene egl_demo_scene_tight_mem;
#endif

const egl_demo_scene* const egl_demo_scenes[] = {
#if EGL_DEMO_ENABLE_HELLO_RECT
    &egl_demo_scene_hello_rect,
#endif
#if EGL_DEMO_ENABLE_TEXTURED_RECTS
    &egl_demo_scene_textured_rects,
#endif
#if EGL_DEMO_ENABLE_ROTO_MONKEY
    &egl_demo_scene_roto_monkey,
#endif
#if EGL_DEMO_ENABLE_MULTI_DISPATCH
    &egl_demo_scene_multi_dispatch,
#endif
#if EGL_DEMO_ENABLE_TEX_CUBE
    &egl_demo_scene_tex_cube,
#endif
#if EGL_DEMO_ENABLE_SPEEDOMETER
    &egl_demo_scene_speedometer,
#endif
#if EGL_DEMO_ENABLE_LIT_MONKEY
    &egl_demo_scene_lit_monkey,
#endif
#if EGL_DEMO_ENABLE_CLUSTER_CULLING
    &egl_demo_scene_cluster_culling,
#endif
#if EGL_DEMO_ENABLE_TIGHT_MEM
    &egl_demo_scene_tight_mem,
#endif
    0
};

const int egl_demo_scene_count = (int)(sizeof(egl_demo_scenes) / sizeof(egl_demo_scenes[0])) - 1;

//============================================================================
// shared rasterizer memory
//
// One rasterizer instance serves all demos, so the buffers are sized for the
// biggest canvas and for the most demanding demo (512 clusters, 8 dispatches,
// a 16KB post transform vertex buffer). Demo 08 (TightMem) brings its own
// minimal configuration, because its whole point is a tiny footprint.
//============================================================================
static egl_px_b8g8r8a8           s_rt_tile[EGL_DEMO_TILE_W * EGL_DEMO_TILE_H];
static uint16_t                  s_depth_tile[EGL_DEMO_TILE_W * EGL_DEMO_TILE_H];
static uint16_t                  s_hiz_tile[EGL_DEMO_TILE_W * EGL_DEMO_TILE_H / rasterizer_hiz_tile_pixels];
static egl_rasterizer_dispatch   s_dispatches[EGL_DEMO_MAX_DISPATCHES];
static uint32_t                  s_pso_store[EGL_DEMO_PSO_STORE_SIZE / 4];
static egl_rasterizer_tile       s_tiles[EGL_DEMO_MAX_TILES];
static uint16_t                  s_tile_map[EGL_DEMO_MAX_TILES];
static egl_rasterizer_cluster    s_clusters[EGL_DEMO_MAX_CLUSTERS];
static EGL_ALIGN(4) uint8_t      s_cluster_strips[EGL_CLUSTER_STRIP_SIZE(EGL_DEMO_STRIP_CLUSTERS) * EGL_DEMO_MAX_STRIPS];
static uint32_t                  s_ptv_buffer[EGL_DEMO_PTV_BUFFER / 4];
static uint32_t                  s_vcache[EGL_DEMO_VCACHE_SIZE / 4];
static egl_rasterizer_vertex_cache_offset_t s_vcache_offs[EGL_DEMO_MAX_CLUSTERS];

egl_rasterizer_memory egl_demo_mem_shared = {
    .tile_width           = EGL_DEMO_TILE_W,
    .tile_height          = EGL_DEMO_TILE_H,
    .tile_order           = tileorder_morton,
    .num_tile_buffers     = 1,
    .rt0_fmt              = pixfmt_b8g8r8a8,
    .rt1_fmt              = pixfmt_none,
    .rt2_fmt              = pixfmt_none,
    .rt3_fmt              = pixfmt_none,
    .depth_format         = depthfmt_uint16,
    .depth_hiz            = 1,
    .max_dispatches       = EGL_DEMO_MAX_DISPATCHES,
    .pso_store_size       = EGL_DEMO_PSO_STORE_SIZE,
    .max_pso_state_size   = EGL_DEMO_MAX_PSO_STATE,
    .max_clusters         = EGL_DEMO_MAX_CLUSTERS,
    .max_cluster_strips   = EGL_DEMO_MAX_STRIPS,
    .num_strip_clusters   = EGL_DEMO_STRIP_CLUSTERS,
    .max_ptv_buffer_size  = EGL_DEMO_PTV_BUFFER,
    .vcache_size          = EGL_DEMO_VCACHE_SIZE,
    .max_dma_transfers    = 0,
    .dma_buffer_px        = 0,
    .rt                   = { s_rt_tile, 0, 0, 0 },
    .depth                = s_depth_tile,
    .hiz                  = s_hiz_tile,
    .dispatches           = s_dispatches,
    .pso_store            = s_pso_store,
    .tiles                = s_tiles,
    .tile_map             = s_tile_map,
    .clusters             = s_clusters,
    .cluster_strips       = s_cluster_strips,
    .ptv_buffer           = s_ptv_buffer,
    .vcache_buf           = s_vcache,
    .vcache_offs          = s_vcache_offs,
    .dma_buf              = 0,
    .dma_transfers        = 0
};

//============================================================================
// background
//============================================================================
void egl_demo_bg_color(float* r_, float* g_, float* b_, int y_, int height_)
{
    float t = height_ > 1 ? (float)y_ / (float)(height_ - 1) : 0.0f;
    t       = egl_sat(t);
    // dark blue at the top fading into near black
    *r_ = 0.010f + 0.055f * (1.0f - t);
    *g_ = 0.012f + 0.085f * (1.0f - t);
    *b_ = 0.028f + 0.150f * (1.0f - t);
}

// state of the compositing background tile shader
typedef struct egl_demo_bg_state {
    egl_pixel_format src_fmt;
    uint8_t          has_alpha;
    uint8_t          show_bg;
    int              height;
} egl_demo_bg_state;

static egl_demo_bg_state s_bg_state;

static void bg_tshader_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                            const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                            size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    const egl_demo_bg_state* s = (const egl_demo_bg_state*)state_;
    const uint8_t*           src_px;
    egl_color_rgbaf          src;
    float                    r, g, b;

    (void)dt_;
    (void)x_;

    src_px = (const uint8_t*)rts_[0] + src_px_offs_ * egl_pixfmt_size(s->src_fmt);
    egl_px_get_rgbaf(src_px, s->src_fmt, &src);

    if (s->has_alpha) {
        // the render target keeps an alpha channel: composite the shaded pixel
        // over the background (alpha == 0 means "nothing was drawn here")
        float a = egl_sat(src.a);
        float bg_r = 0.0f, bg_g = 0.0f, bg_b = 0.0f;
        if (s->show_bg)
            egl_demo_bg_color(&bg_r, &bg_g, &bg_b, y_, s->height);
        r = bg_r + (src.r - bg_r) * a;
        g = bg_g + (src.g - bg_g) * a;
        b = bg_b + (src.b - bg_b) * a;
    } else {
        // no alpha in the render target: the pixel is opaque
        r = src.r;
        g = src.g;
        b = src.b;
    }

    // the canvas is opaque, so the alpha channel is always 1
    egl_px_set_rgbaf(dst_px_, dst_fmt_, r, g, b, 1.0f);
}
//----

static egl_tile_shader s_bg_tshader = {
    bg_tshader_exec,
    &s_bg_state
};

void egl_demo_commit(egl_demo_ctx* ctx_, egl_pixel_format src_fmt_)
{
    s_bg_state.src_fmt   = src_fmt_;
    s_bg_state.has_alpha = egl_pixfmt_has_alpha(src_fmt_);
    s_bg_state.show_bg   = ctx_->prm.show_bg;
    s_bg_state.height    = ctx_->fb_height;
    egl_graphics_device_commit_tshader(&ctx_->dev.base, &s_bg_tshader);
}

// immediate mode version of the same background, used by the 2D demos
static void bg_ips_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const egl_demo_bg_state* s = (const egl_demo_bg_state*)state_;
    float                    r, g, b;

    (void)x_;
    if (s->show_bg)
        egl_demo_bg_color(&r, &g, &b, y_, s->height);
    else
        r = g = b = 0.0f;
    egl_px_set_rgbaf(dst_px_, dst_fmt_, r, g, b, 1.0f);
}

void egl_demo_draw_background(egl_demo_ctx* ctx_)
{
    egl_ips ips;

    s_bg_state.show_bg = ctx_->prm.show_bg;
    s_bg_state.height  = ctx_->fb_height;
    ips.exec           = bg_ips_exec;
    ips.state          = &s_bg_state;
    egl_graphics_device_fast_draw_rect(&ctx_->dev.base, 0, 0, (uint16_t)ctx_->fb_width,
                                       (uint16_t)ctx_->fb_height, &ips);
}

//============================================================================
// camera
//============================================================================
void egl_demo_render_update_camera(egl_demo_ctx* ctx_)
{
    egl_demo_params* p = &ctx_->prm;
    float            dist  = egl_max_f(p->cam_dist, 0.05f);
    float            yaw   = p->cam_yaw * EGL_DEG_TO_RAD;
    float            pitch = p->cam_pitch * EGL_DEG_TO_RAD;
    float            cp    = cosf(pitch);
    egl_vec3f        eye;
    egl_vec3f        xaxis, yaxis, zaxis;
    egl_mat33f       rot;
    float            aspect;

    // orbit camera: the eye circles around the origin, the view space z axis
    // points from the eye towards the origin (EGL looks down +z)
    eye.x = dist * cp * sinf(yaw);
    eye.y = dist * sinf(pitch);
    eye.z = -dist * cp * cosf(yaw);

    zaxis = egl_v3_unit(egl_v3_neg(eye));
    xaxis = egl_v3_cross(EGL_V3(0.0f, 1.0f, 0.0f), zaxis);
    if (egl_v3_norm2(xaxis) < 1.0e-8f) /* looking straight up/down */
        xaxis = EGL_V3(1.0f, 0.0f, 0.0f);
    else
        xaxis = egl_v3_unit(xaxis);
    yaxis = egl_v3_cross(zaxis, xaxis);

    rot.x = xaxis;
    rot.y = yaxis;
    rot.z = zaxis;

    ctx_->view2world = egl_tf3_make(&rot, eye);

    aspect = ctx_->fb_height > 0 ? (float)ctx_->fb_width / (float)ctx_->fb_height : 1.0f;
    egl_m44_perspective(&ctx_->view2proj, p->cam_fov * EGL_DEG_TO_RAD, aspect,
                        ctx_->near_plane, ctx_->far_plane);

    egl_cam_init(&ctx_->cam);
    egl_cam_set_view_to_proj(&ctx_->cam, &ctx_->view2proj, ctx_->near_plane, ctx_->far_plane);
    egl_cam_set_view_to_world(&ctx_->cam, &ctx_->view2world);
}

//============================================================================
// parameters
//============================================================================
void egl_demo_render_reset_params(egl_demo_ctx* ctx_)
{
    egl_demo_params* p = &ctx_->prm;
    int32_t          demo = p->demo_index;

    egl_mem_zero(p, sizeof(*p));
    p->demo_index = demo;
    p->cam_dist   = 4.0f;
    p->cam_yaw    = 0.0f;
    p->cam_pitch  = 0.0f;
    p->cam_fov    = 60.0f;
    p->light_az   = 135.0f;
    p->light_el   = 35.0f;
    p->speed      = 1.0f;
    p->custom     = 50.0f;
    p->scale_pct  = 100;
    p->paused     = 0;
    p->show_bg    = 1;

    if (ctx_->scene) {
        p->cam_dist = ctx_->scene->default_dist;
        p->custom   = ctx_->scene->param_default;
        ctx_->near_plane = ctx_->scene->near_plane;
        ctx_->far_plane  = ctx_->scene->far_plane;
    }
    egl_demo_render_update_camera(ctx_);
}

//============================================================================
// renderer
//============================================================================
static void update_light(egl_demo_ctx* ctx_)
{
    float az = ctx_->prm.light_az * EGL_DEG_TO_RAD;
    float el = ctx_->prm.light_el * EGL_DEG_TO_RAD;
    float ce = cosf(el);

    ctx_->light_dir = egl_v3_unit(EGL_V3(ce * sinf(az), sinf(el), ce * cosf(az)));
}

static void configure_rasterizer(egl_demo_ctx* ctx_)
{
    egl_rasterizer_memory_init(ctx_->scene->mem, &ctx_->dev.base);
    egl_graphics_device_clear_depth(&ctx_->dev.base, cleardepth_max);

    // The canvas buffer is either freshly allocated (uninitialized memory) or
    // still shows the previous demo / the previous resolution. The tile
    // rasterizer only submits the tiles that actually receive geometry, so the
    // whole canvas has to be painted once here -- otherwise the untouched tiles
    // keep that garbage (random 64x64 blocks, transparent bands after a resize).
    egl_demo_draw_background(ctx_);
}

int egl_demo_render_select(egl_demo_ctx* ctx_, int index_)
{
    const egl_demo_scene* scene;

    if (index_ < 0 || index_ >= egl_demo_scene_count)
        return -1;
    scene = egl_demo_scenes[index_];
    if (!scene)
        return -1;

    if (ctx_->scene && ctx_->scene->deinit)
        ctx_->scene->deinit(ctx_);

    ctx_->scene         = scene;
    ctx_->prm.demo_index = index_;
    ctx_->prm.cam_dist  = scene->default_dist;
    ctx_->prm.custom    = scene->param_default;
    ctx_->near_plane    = scene->near_plane;
    ctx_->far_plane     = scene->far_plane;
    ctx_->frame_time    = 0.0f;
    ctx_->frame_index   = 0;
    ctx_->ready         = 0;

    configure_rasterizer(ctx_);

    if (scene->init && scene->init(ctx_) != 0) {
        EGL_DEBUG_LOG("egl_demo: failed to initialize the demo\r\n");
        return -1;
    }

    update_light(ctx_);
    egl_demo_render_update_camera(ctx_);
    ctx_->ready = 1;
    return 0;
}

int egl_demo_render_init(egl_demo_ctx* ctx_, void* fb_, uint32_t stride_, int width_, int height_)
{
    egl_mem_zero(ctx_, sizeof(*ctx_));

    egl_graphics_device_canvas_init(&ctx_->dev, fb_, stride_, (uint16_t)width_, (uint16_t)height_,
                                    EGL_DEMO_FB_FORMAT);
    ctx_->fb_width  = width_;
    ctx_->fb_height = height_;
    ctx_->near_plane = 0.1f;
    ctx_->far_plane  = 100.0f;

    egl_demo_render_reset_params(ctx_);

    if (!egl_demo_scene_count)
        return -1;
    return egl_demo_render_select(ctx_, ctx_->prm.demo_index);
}

void egl_demo_render_deinit(egl_demo_ctx* ctx_)
{
    if (ctx_->scene && ctx_->scene->deinit)
        ctx_->scene->deinit(ctx_);
    ctx_->scene = 0;
    ctx_->ready = 0;
}

int egl_demo_render_resize(egl_demo_ctx* ctx_, void* fb_, uint32_t stride_, int width_, int height_)
{
    egl_graphics_device_canvas_set_target(&ctx_->dev, fb_, stride_, (uint16_t)width_, (uint16_t)height_);
    ctx_->fb_width  = width_;
    ctx_->fb_height = height_;

    if (!ctx_->scene)
        return 0;

    configure_rasterizer(ctx_);
    egl_demo_render_update_camera(ctx_);
    return 0;
}

void egl_demo_render_frame(egl_demo_ctx* ctx_, float dt_)
{
    if (!ctx_->ready || !ctx_->scene || !ctx_->scene->render)
        return;

    // clamp the delta so that a stalled frame doesn't make the animation jump
    if (dt_ < 0.0f)
        dt_ = 0.0f;
    if (dt_ > 0.1f)
        dt_ = 0.1f;

    if (!ctx_->prm.paused)
        ctx_->frame_time += dt_ * ctx_->prm.speed;

    update_light(ctx_);
    egl_demo_render_update_camera(ctx_);

    ctx_->scene->render(ctx_);
    ++ctx_->frame_index;
}
//----------------------------------------------------------------------------
