//============================================================================
// EmberGL-C <-> LVGL canvas adapter
//============================================================================

#include "egl_device_canvas.h"
//----------------------------------------------------------------------------

//============================================================================
// ops: init_rasterizer
//============================================================================
static void canvas_op_init_rasterizer(void* dev_, const egl_rasterizer_cfg* rcfg_,
                                      const egl_rasterizer_tiling_cfg* tcfg_,
                                      const egl_rasterizer_vertex_cache_cfg* vccfg_)
{
    egl_graphics_device_canvas* dev = (egl_graphics_device_canvas*)dev_;
    dev->tile_rt0             = rcfg_->rts[0];
    dev->tile_width           = (uint8_t)tcfg_->tile_width;
    dev->tile_height          = (uint8_t)tcfg_->tile_height;
    dev->depth_pixel_size     = egl_depth_format_pixel_size(rcfg_->depth.format);
    egl_mem_copy(dev->rt_pixel_sizes, rcfg_->rt_pixel_sizes, sizeof(dev->rt_pixel_sizes));
    egl_graphics_device_init_rasterizer_common(&dev->base, rcfg_, tcfg_, vccfg_);
}
//----------------------------------------------------------------------------

//============================================================================
// ops: submit_tile
//
// Called by the rasterizer for every tile that received geometry. The tile is
// either converted by the active tile shader, or copied as-is when the tile
// format already matches the canvas format.
//============================================================================
static void canvas_op_submit_tile(void* dev_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_,
                                  egl_vec2u16 reg_end_, uint16_t thread_idx_)
{
    egl_graphics_device_canvas* dev           = (egl_graphics_device_canvas*)dev_;
    uint16_t                    x             = (uint16_t)(tx_ * dev->tile_width + reg_min_.x);
    uint16_t                    y             = (uint16_t)(ty_ * dev->tile_height + reg_min_.y);
    uint16_t                    update_width  = (uint16_t)(reg_end_.x - reg_min_.x);
    uint16_t                    update_height = (uint16_t)(reg_end_.y - reg_min_.y);
    size_t                      tile_offs     = (size_t)reg_min_.x + (size_t)reg_min_.y * dev->tile_width +
                                                (size_t)thread_idx_ * dev->tile_width * dev->tile_height;
    egl_pixel_format            fb_fmt        = dev->ops.fb_format;
    uint8_t                     fb_px_size    = egl_pixfmt_size(fb_fmt);

    if (!dev->fb || !update_width || !update_height)
        return;
    // clips an out-of-range tile (can happen when the frame buffer size isn't a
    // multiple of the tile size)
    if (x >= dev->width || y >= dev->height)
        return;
    if ((uint32_t)x + update_width > dev->width)
        update_width = (uint16_t)(dev->width - x);
    if ((uint32_t)y + update_height > dev->height)
        update_height = (uint16_t)(dev->height - y);

    if (dev->base.tile_shader) {
        // run the tile shader per pixel and write the result to the canvas
        //
        // NOTE: a tile shader indexes its render targets with the *absolute*
        // tile local pixel index (src_px_offs_ = x + y*tile_width, see
        // egl_tshader_rt0_convert_exec() and the demo tile shaders), so the
        // tile base handed to the shader must NOT include reg_min_ -- only the
        // tile buffer (thread) offset may be applied. Adding reg_min_ here as
        // well double-counts it and makes every partially covered tile read
        // pixels from the wrong place (or past the end of the tile buffer).
        const void* const*         rts = (const void* const*)egl_graphics_device_render_targets(&dev->base);
        const void*                tile_rts[rasterizer_max_rts];
        egl_rasterizer_depth_target dt = *egl_graphics_device_depth_target(&dev->base);
        size_t                     thread_offs = (size_t)thread_idx_ * dev->tile_width * dev->tile_height;
        uint8_t                    i;
        uint16_t                   row;

        for (i = 0; i < rasterizer_max_rts; ++i)
            tile_rts[i] = rts[i] ? (const uint8_t*)rts[i] + thread_offs * dev->rt_pixel_sizes[i] : 0;
        if (dt.data)
            dt.data = (uint8_t*)dt.data + thread_offs * dev->depth_pixel_size;
        if (dt.hiz_data)
            dt.hiz_data += thread_offs / rasterizer_hiz_tile_pixels;

        for (row = 0; row < update_height; ++row) {
            uint8_t* dst_row = dev->fb + (size_t)(y + row) * dev->stride + (size_t)x * fb_px_size;
            uint16_t col;
            for (col = 0; col < update_width; ++col) {
                size_t src = (size_t)(reg_min_.x + col) + (size_t)(reg_min_.y + row) * dev->tile_width;
                dev->base.tile_shader->exec_px(dev->base.tile_shader->state, dst_row + (size_t)col * fb_px_size,
                                               fb_fmt, tile_rts, &dt, src, (uint16_t)(x + col), (uint16_t)(y + row));
            }
        }
    } else if (dev->rt_pixel_sizes[0] == fb_px_size) {
        // no tile shader: the tile pixels are already in the canvas format.
        // egl_graphics_device_init_default_tile_shader() installs a converting
        // shader whenever the render target format differs from the frame
        // buffer format, so a memcpy is enough here.
        const uint8_t* src_data  = (const uint8_t*)dev->tile_rt0 + tile_offs * dev->rt_pixel_sizes[0];
        size_t         src_pitch = (size_t)dev->tile_width * dev->rt_pixel_sizes[0];
        uint32_t       copy_size = (uint32_t)update_width * dev->rt_pixel_sizes[0];
        uint16_t       row;

        for (row = 0; row < update_height; ++row) {
            uint8_t* dst_row = dev->fb + (size_t)(y + row) * dev->stride + (size_t)x * fb_px_size;
            egl_mem_copy(dst_row, src_data + (size_t)row * src_pitch, copy_size);
        }
    } else {
        // a format conversion without a tile shader: the device has no format
        // information for the render targets itself, so the caller has to
        // install a tile shader (egl_graphics_device_init_default_tile_shader()
        // does that automatically)
        EGL_DEBUG_LOGF("egl_canvas: rt0 pixel size %u doesn't match the canvas (%u bytes)\r\n",
                       (unsigned)dev->rt_pixel_sizes[0], (unsigned)fb_px_size);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// ops: fast_draw_rect
//============================================================================
static void canvas_op_fast_draw_rect(void* dev_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_,
                                     const egl_ips* ips_)
{
    egl_graphics_device_canvas* dev        = (egl_graphics_device_canvas*)dev_;
    uint16_t                    x_end      = (uint16_t)(x_ + width_);
    uint16_t                    y_end      = (uint16_t)(y_ + height_);
    uint16_t                    yy;
    egl_pixel_format            fb_fmt     = dev->ops.fb_format;
    uint8_t                     fb_px_size = egl_pixfmt_size(fb_fmt);

    if (!dev->fb)
        return;
    if (x_end > dev->width)
        x_end = dev->width;
    if (y_end > dev->height)
        y_end = dev->height;

    for (yy = y_; yy < y_end; ++yy) {
        uint8_t* dst_row = dev->fb + (size_t)yy * dev->stride;
        uint16_t xx;
        for (xx = x_; xx < x_end; ++xx)
            ips_->exec(ips_->state, dst_row + (size_t)xx * fb_px_size, fb_fmt, xx, yy);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// graphics_device_canvas
//============================================================================
void egl_graphics_device_canvas_init(egl_graphics_device_canvas* dev_, void* fb_, uint32_t stride_,
                                     uint16_t width_, uint16_t height_, egl_pixel_format fmt_)
{
    egl_mem_zero(dev_, sizeof(*dev_));

    dev_->ops.fb_width        = width_;
    dev_->ops.fb_height       = height_;
    dev_->ops.fb_format       = fmt_;
    dev_->ops.supports_dma    = 0;
    dev_->ops.max_concurrency = 1;
    dev_->ops.init_rasterizer = canvas_op_init_rasterizer;
    dev_->ops.submit_tile     = canvas_op_submit_tile;
    dev_->ops.fast_draw_rect  = canvas_op_fast_draw_rect;

    // egl_graphics_device_init() must be called first: it clears the device and
    // installs the rasterizer callback, which points at dev_->base
    egl_graphics_device_init(&dev_->base, &dev_->ops);
    egl_graphics_device_canvas_set_target(dev_, fb_, stride_, width_, height_);
}
//----

void egl_graphics_device_canvas_set_target(egl_graphics_device_canvas* dev_, void* fb_, uint32_t stride_,
                                           uint16_t width_, uint16_t height_)
{
    dev_->fb     = (uint8_t*)fb_;
    dev_->width  = width_;
    dev_->height = height_;

    // the ops table carries the size the rasterizer is configured for
    dev_->ops.fb_width  = width_;
    dev_->ops.fb_height = height_;

    if (!stride_)
        stride_ = (uint32_t)width_ * egl_pixfmt_size((egl_pixel_format)dev_->ops.fb_format);
    dev_->stride = stride_;

    // the rasterizer (and the render target bounds it derives from the ops) is
    // set up by egl_rasterizer_memory_init(), which has to be called by the
    // application after the target changed
    dev_->base.ops = &dev_->ops;
}
//----

void egl_graphics_device_canvas_clear(egl_graphics_device_canvas* dev_, uint8_t r_, uint8_t g_, uint8_t b_)
{
    egl_pixel_format fb_fmt     = dev_->ops.fb_format;
    uint8_t          fb_px_size = egl_pixfmt_size(fb_fmt);
    uint16_t         y;

    if (!dev_->fb)
        return;
    for (y = 0; y < dev_->height; ++y) {
        uint8_t* p = dev_->fb + (size_t)y * dev_->stride;
        uint16_t x;
        for (x = 0; x < dev_->width; ++x, p += fb_px_size)
            egl_px_set_rgba8(p, fb_fmt, r_, g_, b_, 255);
    }
}
//----------------------------------------------------------------------------
