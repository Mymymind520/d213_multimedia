//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_device_panel.h"
//----------------------------------------------------------------------------

//============================================================================
// graphics_device_panel
//============================================================================
void egl_graphics_device_panel_init(egl_graphics_device_panel* dev_, const egl_graphics_device_ops* ops_, const egl_lcd_bus* bus_)
{
    EGL_ASSERT(ops_->fb_format == pixfmt_r5g6b5 || ops_->fb_format == pixfmt_b5g6r5);
    egl_graphics_device_init(&dev_->base, ops_);
    dev_->bus              = *bus_;
    dev_->tile_rt0         = 0;
    dev_->tile_width       = 0;
    dev_->tile_height      = 0;
    dev_->depth_pixel_size = 0;
    egl_mem_zero(dev_->rt_pixel_sizes, sizeof(dev_->rt_pixel_sizes));
}
//----------------------------------------------------------------------------

//============================================================================
// ops: init_rasterizer
//============================================================================
void egl_graphics_device_panel_op_init_rasterizer(void* dev_, const egl_rasterizer_cfg* rcfg_,
                                                  const egl_rasterizer_tiling_cfg* tcfg_,
                                                  const egl_rasterizer_vertex_cache_cfg* vccfg_)
{
    egl_graphics_device_panel* dev = (egl_graphics_device_panel*)dev_;
    dev->tile_rt0                = rcfg_->rts[0];
    dev->tile_width              = (uint8_t)tcfg_->tile_width;
    dev->tile_height             = (uint8_t)tcfg_->tile_height;
    dev->depth_pixel_size        = egl_depth_format_pixel_size(rcfg_->depth.format);
    egl_mem_copy(dev->rt_pixel_sizes, rcfg_->rt_pixel_sizes, sizeof(dev->rt_pixel_sizes));
    egl_graphics_device_init_rasterizer_common(&dev->base, rcfg_, tcfg_, vccfg_);
}
//----------------------------------------------------------------------------

//============================================================================
// ops: submit_tile
//============================================================================
void egl_graphics_device_panel_op_submit_tile(void* dev_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_, egl_vec2u16 reg_end_, uint16_t thread_idx_)
{
    egl_graphics_device_panel* dev           = (egl_graphics_device_panel*)dev_;
    uint16_t                   x             = (uint16_t)(tx_ * dev->tile_width + reg_min_.x);
    uint16_t                   y             = (uint16_t)(ty_ * dev->tile_height + reg_min_.y);
    uint16_t                   update_width  = (uint16_t)(reg_end_.x - reg_min_.x);
    uint16_t                   update_height = (uint16_t)(reg_end_.y - reg_min_.y);
    size_t                     tile_offs     = (size_t)reg_min_.x + (size_t)reg_min_.y * dev->tile_width +
                                               (size_t)thread_idx_ * dev->tile_width * dev->tile_height;

    if (dev->base.tile_shader) {
        // run the tile shader per pixel and push the result to the panel
        const void* const*         rts = (const void* const*)egl_graphics_device_render_targets(&dev->base);
        const void*                tile_rts[rasterizer_max_rts];
        egl_rasterizer_depth_target dt  = *egl_graphics_device_depth_target(&dev->base);
        uint8_t                    i;
        uint16_t                   row;
        egl_pixel_format           fb_fmt = dev->base.ops->fb_format;

        for (i = 0; i < rasterizer_max_rts; ++i)
            tile_rts[i] = rts[i] ? (const uint8_t*)rts[i] + tile_offs * dev->rt_pixel_sizes[i] : 0;
        if (dt.data)
            dt.data = (uint8_t*)dt.data + tile_offs * dev->depth_pixel_size;
        if (dt.hiz_data)
            dt.hiz_data += tile_offs / rasterizer_hiz_tile_pixels;

        dev->bus.set_window(dev->bus.user, x, y, (uint16_t)(x + update_width - 1), (uint16_t)(y + update_height - 1));
        for (row = 0; row < update_height; ++row) {
            uint16_t col;
            for (col = 0; col < update_width; ++col) {
                uint16_t px;
                size_t   src = (size_t)(reg_min_.x + col) + (size_t)(reg_min_.y + row) * dev->tile_width;
                dev->base.tile_shader->exec_px(dev->base.tile_shader->state, &px, fb_fmt, tile_rts, &dt, src,
                                               (uint16_t)(x + col), (uint16_t)(y + row));
                dev->bus.write_px(dev->bus.user, px);
            }
        }
    } else {
        // no tile shader: the tile pixels are already in the native format
        const uint16_t* data = (const uint16_t*)dev->tile_rt0 + tile_offs;
        uint16_t        row;
        dev->bus.set_window(dev->bus.user, x, y, (uint16_t)(x + update_width - 1), (uint16_t)(y + update_height - 1));
        for (row = 0; row < update_height; ++row) {
            const uint16_t* scan = data + (size_t)row * dev->tile_width;
            uint16_t        col;
            for (col = 0; col < update_width; ++col)
                dev->bus.write_px(dev->bus.user, scan[col]);
        }
    }
}
//----------------------------------------------------------------------------

//============================================================================
// ops: fast_draw_rect
//============================================================================
void egl_graphics_device_panel_op_fast_draw_rect(void* dev_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_)
{
    egl_graphics_device_panel* dev    = (egl_graphics_device_panel*)dev_;
    uint16_t                   x_end  = (uint16_t)(x_ + width_);
    uint16_t                   y_end  = (uint16_t)(y_ + height_);
    uint16_t                   yy;
    egl_pixel_format           fb_fmt = dev->base.ops->fb_format;

    dev->bus.set_window(dev->bus.user, x_, y_, (uint16_t)(x_end - 1), (uint16_t)(y_end - 1));
    for (yy = y_; yy < y_end; ++yy) {
        uint16_t xx;
        for (xx = x_; xx < x_end; ++xx) {
            uint16_t px;
            ips_->exec(ips_->state, &px, fb_fmt, xx, yy);
            dev->bus.write_px(dev->bus.user, px);
        }
    }
}
//----------------------------------------------------------------------------
