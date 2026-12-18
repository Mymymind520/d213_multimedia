//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_device.h"
//----------------------------------------------------------------------------

//============================================================================
// default tile shader (render target pixel -> frame buffer pixel conversion)
//============================================================================
void egl_tshader_rt0_convert_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                                  const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                                  size_t src_px_offs_, uint16_t x_, uint16_t y_)
{
    const egl_tshader_rt0_convert* s = (const egl_tshader_rt0_convert*)state_;
    (void)dt_;
    (void)x_;
    (void)y_;
    egl_px_copy(dst_px_, dst_fmt_,
                (const uint8_t*)rts_[0] + src_px_offs_ * egl_pixfmt_size(s->src_fmt), s->src_fmt);
}
//----------------------------------------------------------------------------

//============================================================================
// graphics device
//============================================================================
static void egl_gd_submit_tile(void* user_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_, egl_vec2u16 reg_end_, uint16_t thread_idx_)
{
    egl_graphics_device* dev = (egl_graphics_device*)user_;
    dev->ops->submit_tile(dev, tx_, ty_, reg_min_, reg_end_, thread_idx_);
}
//----------------------------------------------------------------------------

void egl_graphics_device_init(void* devp_, const egl_graphics_device_ops* ops_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    egl_mem_zero(dev_, sizeof(*dev_));
    dev_->ops               = ops_;
    dev_->tile_shader       = 0;
    dev_->tile_shader_default = 0;
    dev_->callback.submit_tile = egl_gd_submit_tile;
    dev_->callback.user        = dev_;
    egl_rasterizer_set_callback(&dev_->rasterizer, &dev_->callback);
}
//----

void egl_graphics_device_init_rasterizer(void* devp_, const egl_rasterizer_cfg* rcfg_,
                                         const egl_rasterizer_tiling_cfg* tcfg_,
                                         const egl_rasterizer_vertex_cache_cfg* vccfg_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    dev_->ops->init_rasterizer(dev_, rcfg_, tcfg_, vccfg_);
}
//----

void egl_graphics_device_init_rasterizer_common(void* devp_, const egl_rasterizer_cfg* rcfg_,
                                                const egl_rasterizer_tiling_cfg* tcfg_,
                                                const egl_rasterizer_vertex_cache_cfg* vccfg_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    egl_rasterizer_init(&dev_->rasterizer, rcfg_, tcfg_, vccfg_);
}
//----

void egl_graphics_device_init_default_tile_shader(void* devp_, egl_pixel_format rt0_fmt_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    static egl_tshader_rt0_convert                s_convert;
    static egl_tile_shader                        s_wrapper;
    if ((egl_pixel_format)dev_->ops->fb_format != rt0_fmt_) {
        s_convert.src_fmt          = rt0_fmt_;
        s_wrapper.exec_px          = egl_tshader_rt0_convert_exec;
        s_wrapper.state            = &s_convert;
        dev_->tile_shader_default  = &s_wrapper;
    } else {
        dev_->tile_shader_default  = 0;
    }
    dev_->tile_shader = dev_->tile_shader_default;
}
//----

void egl_graphics_device_commit(void* devp_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    egl_rasterizer_commit(&dev_->rasterizer);
    egl_rasterizer_vertex_cache_clear(&dev_->rasterizer.m_vcache);
}
//----

void egl_graphics_device_commit_tshader(void* devp_, const egl_tile_shader* tshader_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    dev_->tile_shader = tshader_;
    egl_rasterizer_commit(&dev_->rasterizer);
    dev_->tile_shader = dev_->tile_shader_default;
    egl_rasterizer_vertex_cache_clear(&dev_->rasterizer.m_vcache);
}
//----------------------------------------------------------------------------

//============================================================================
// immediate rendering interface
//============================================================================
void egl_graphics_device_fast_draw_rect(void* devp_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    dev_->ops->fast_draw_rect(dev_, x_, y_, width_, height_, ips_);
}
//----

void egl_graphics_device_draw_hline(void* devp_, int16_t x_, int16_t y_, uint16_t width_, const egl_ips* ips_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    if (x_ < 0) {
        width_ = (uint16_t)(width_ + x_);
        x_     = 0;
    }
    if ((int16_t)width_ <= 0 || x_ >= (int16_t)dev_->ops->fb_width || y_ < 0 || y_ >= (int16_t)dev_->ops->fb_height)
        return;
    width_ = egl_min_u16(width_, (uint16_t)(dev_->ops->fb_width - x_));
    dev_->ops->fast_draw_rect(dev_, (uint16_t)x_, (uint16_t)y_, width_, 1, ips_);
}
//----

void egl_graphics_device_draw_vline(void* devp_, int16_t x_, int16_t y_, uint16_t height_, const egl_ips* ips_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    if (y_ < 0) {
        height_ = (uint16_t)(height_ + y_);
        y_      = 0;
    }
    if ((int16_t)height_ <= 0 || x_ >= (int16_t)dev_->ops->fb_width || x_ < 0 || y_ >= (int16_t)dev_->ops->fb_height)
        return;
    height_ = egl_min_u16(height_, (uint16_t)(dev_->ops->fb_height - y_));
    dev_->ops->fast_draw_rect(dev_, (uint16_t)x_, (uint16_t)y_, 1, height_, ips_);
}
//----

void egl_graphics_device_draw_rect(void* devp_, int16_t x_, int16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_)
{
    egl_graphics_device* dev_ = (egl_graphics_device*)devp_;
    if (x_ < 0) {
        width_ = (uint16_t)(width_ + x_);
        x_     = 0;
    }
    if (y_ < 0) {
        height_ = (uint16_t)(height_ + y_);
        y_      = 0;
    }
    if ((int16_t)width_ <= 0 || (int16_t)height_ <= 0 || x_ >= (int16_t)dev_->ops->fb_width || y_ >= (int16_t)dev_->ops->fb_height)
        return;
    width_  = egl_min_u16(width_, (uint16_t)(dev_->ops->fb_width - x_));
    height_ = egl_min_u16(height_, (uint16_t)(dev_->ops->fb_height - y_));
    dev_->ops->fast_draw_rect(dev_, (uint16_t)x_, (uint16_t)y_, width_, height_, ips_);
}
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_memory_init
//============================================================================
void egl_rasterizer_memory_init(egl_rasterizer_memory* mem_, void* devp_)
{
    egl_graphics_device*           dev_ = (egl_graphics_device*)devp_;
    egl_rasterizer_cfg             rcfg;
    egl_rasterizer_tiling_cfg      tcfg;
    egl_rasterizer_vertex_cache_cfg vccfg;
    uint16_t                       tiled_w, tiled_h;
    uint16_t                       num_tiles;

    EGL_ASSERT(mem_->tile_width && mem_->tile_height);
    EGL_ASSERT(mem_->num_tile_buffers >= 1);
    EGL_ASSERT(mem_->max_dispatches >= 1);
    EGL_ASSERT(mem_->max_clusters >= 1);
    EGL_ASSERT(mem_->max_cluster_strips >= 1);

    tiled_w   = (uint16_t)((dev_->ops->fb_width + mem_->tile_width - 1) / mem_->tile_width);
    tiled_h   = (uint16_t)((dev_->ops->fb_height + mem_->tile_height - 1) / mem_->tile_height);
    num_tiles = (uint16_t)(tiled_w * tiled_h);
    (void)num_tiles;

    // rasterizer config
    egl_rasterizer_cfg_init(&rcfg);
    egl_rasterizer_cfg_set_dispatches(&rcfg, mem_->dispatches, mem_->max_dispatches);
    egl_rasterizer_cfg_set_pso_store(&rcfg, mem_->pso_store, mem_->pso_store_size, mem_->max_pso_state_size);
    rcfg.rt_pixel_sizes[0] = (uint8_t)egl_pixfmt_size((egl_pixel_format)mem_->rt0_fmt);
    rcfg.rt_pixel_sizes[1] = (uint8_t)egl_pixfmt_size((egl_pixel_format)mem_->rt1_fmt);
    rcfg.rt_pixel_sizes[2] = (uint8_t)egl_pixfmt_size((egl_pixel_format)mem_->rt2_fmt);
    rcfg.rt_pixel_sizes[3] = (uint8_t)egl_pixfmt_size((egl_pixel_format)mem_->rt3_fmt);
    /* the render target pointer array has to outlive this call, so the memory
       object's own rt[] array is used as the rasterizer's rts view */
    egl_rasterizer_cfg_set_tile_buffers(&rcfg, mem_->rt, mem_->depth, mem_->depth_hiz ? mem_->hiz : 0,
                                        (egl_depth_format)mem_->depth_format, mem_->num_tile_buffers);

    // tiling config
    egl_rasterizer_tiling_cfg_init(&tcfg);
    egl_rasterizer_tiling_cfg_set_render_target_size(&tcfg, dev_->ops->fb_width, dev_->ops->fb_height);
    egl_rasterizer_tiling_cfg_set_tiles(&tcfg, mem_->tiles,
                                        mem_->tile_order == (uint8_t)tileorder_linear ? 0 : mem_->tile_map,
                                        mem_->tile_width, mem_->tile_height);
    egl_rasterizer_tiling_cfg_set_tile_order(&tcfg, (e_tile_order)mem_->tile_order);
    egl_rasterizer_tiling_cfg_set_clusters(&tcfg, mem_->clusters, mem_->max_clusters);
    egl_rasterizer_tiling_cfg_set_cluster_strips(&tcfg, mem_->cluster_strips, mem_->max_cluster_strips, mem_->num_strip_clusters);

    // vertex cache config
    egl_rasterizer_vertex_cache_cfg_init(&vccfg);
    egl_rasterizer_vertex_cache_cfg_set_cluster_ptv_buffer(&vccfg, mem_->ptv_buffer,
                                                           (size_t)mem_->max_ptv_buffer_size / mem_->num_tile_buffers);
    egl_rasterizer_vertex_cache_cfg_set_cache(&vccfg, mem_->vcache_buf, mem_->vcache_size);
    egl_rasterizer_vertex_cache_cfg_set_cache_clusters(&vccfg, mem_->vcache_offs, mem_->vcache_size ? mem_->max_clusters : 0);

    // initialize the rasterizer and the default tile shader
    egl_graphics_device_init_rasterizer(dev_, &rcfg, &tcfg, &vccfg);
    egl_graphics_device_init_default_tile_shader(dev_, (egl_pixel_format)mem_->rt0_fmt);
    (void)mem_->max_dma_transfers;
    (void)mem_->dma_buffer_px;
    (void)mem_->dma_buf;
    (void)mem_->dma_transfers;
}
//----------------------------------------------------------------------------
