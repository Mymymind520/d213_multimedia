//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Generic graphics device (render target presentation), immediate mode drawing,
// tile shaders and the rasterizer memory helper.
//
// In C++ the device is a CRTP template (graphics_device<HWDevice>) and a
// "rasterizer_memory<HWDevice, Cfg>" object allocates all tile/PSO/cluster
// memory as inline arrays of compile-time size. In C the device uses a small
// ops table, and the application provides the memory buffers explicitly via
// egl_rasterizer_memory (see egl_rasterizer_memory_init).
//============================================================================

#ifndef EGL_DEVICE_H
#define EGL_DEVICE_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer.h"

//============================================================================
// immediate mode pixel shader
//============================================================================
typedef struct egl_ips {
    void (*exec)(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_);
    const void* state;
} egl_ips;

//============================================================================
// tile shader
//============================================================================
// Called once per transferred tile pixel. src_px_offs_ is a tile-local pixel
// index into rts_[0], x_/y_ are absolute screen coordinates.
typedef struct egl_tile_shader {
    void (*exec_px)(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                    const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                    size_t src_px_offs_, uint16_t x_, uint16_t y_);
    const void* state;
} egl_tile_shader;

// render target -> frame buffer pixel conversion tile shader
typedef struct egl_tshader_rt0_convert {
    egl_pixel_format src_fmt;
} egl_tshader_rt0_convert;

void egl_tshader_rt0_convert_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_,
                                  const void* const* rts_, const egl_rasterizer_depth_target* dt_,
                                  size_t src_px_offs_, uint16_t x_, uint16_t y_);

//============================================================================
// graphics device ops (implemented by the drivers)
//============================================================================
typedef struct egl_graphics_device_ops {
    uint16_t         fb_width, fb_height;
    egl_pixel_format fb_format;
    uint8_t          supports_dma;
    uint8_t          max_concurrency;
    // called by egl_graphics_device_init_rasterizer(); the driver captures the
    // tile buffers and then calls egl_graphics_device_init_rasterizer_common()
    void (*init_rasterizer)(void* dev_, const egl_rasterizer_cfg* rcfg_,
                            const egl_rasterizer_tiling_cfg* tcfg_,
                            const egl_rasterizer_vertex_cache_cfg* vccfg_);
    void (*submit_tile)(void* dev_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_, egl_vec2u16 reg_end_, uint16_t thread_idx_);
    void (*fast_draw_rect)(void* dev_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_);
} egl_graphics_device_ops;

//============================================================================
// graphics device
//============================================================================
typedef struct egl_graphics_device {
    const egl_graphics_device_ops* ops;
    egl_rasterizer                 rasterizer;
    egl_rasterizer_callback        callback;
    const egl_tile_shader*         tile_shader;
    const egl_tile_shader*         tile_shader_default;
} egl_graphics_device;

void egl_graphics_device_init(void* dev_, const egl_graphics_device_ops* ops_);
void egl_graphics_device_init_rasterizer(void* dev_, const egl_rasterizer_cfg* rcfg_,
                                         const egl_rasterizer_tiling_cfg* tcfg_,
                                         const egl_rasterizer_vertex_cache_cfg* vccfg_);
// device independent rasterizer setup, called by the driver after it captured
// the tile buffers from the config
void egl_graphics_device_init_rasterizer_common(void* dev_, const egl_rasterizer_cfg* rcfg_,
                                                const egl_rasterizer_tiling_cfg* tcfg_,
                                                const egl_rasterizer_vertex_cache_cfg* vccfg_);
void egl_graphics_device_init_default_tile_shader(void* dev_, egl_pixel_format rt0_fmt_);

// rasterization
EGL_INLINE void egl_graphics_device_clear_depth(void* dev_, egl_clear_depth cd_) { egl_rasterizer_clear_depth(&((egl_graphics_device*)dev_)->rasterizer, cd_); }
EGL_INLINE void egl_graphics_device_dispatch_pso(void* dev_, const egl_psc* pso_) { egl_rasterizer_dispatch_pso(&((egl_graphics_device*)dev_)->rasterizer, pso_); }
void egl_graphics_device_commit(void* dev_);
void egl_graphics_device_commit_tshader(void* dev_, const egl_tile_shader* tshader_);

// accessors
EGL_INLINE void* const* egl_graphics_device_render_targets(const egl_graphics_device* dev_) { return egl_rasterizer_render_targets(&dev_->rasterizer); }
EGL_INLINE const egl_rasterizer_depth_target* egl_graphics_device_depth_target(const egl_graphics_device* dev_) { return egl_rasterizer_depth_target_get(&dev_->rasterizer); }

// immediate rendering interface (clipped to the display bounds)
void egl_graphics_device_draw_hline(void* dev_, int16_t x_, int16_t y_, uint16_t width_, const egl_ips* ips_);
void egl_graphics_device_draw_vline(void* dev_, int16_t x_, int16_t y_, uint16_t height_, const egl_ips* ips_);
void egl_graphics_device_draw_rect(void* dev_, int16_t x_, int16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_);
void egl_graphics_device_fast_draw_rect(void* dev_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_);

// stats
EGL_INLINE void egl_graphics_device_log_rasterizer_stats(const void* dev_) { egl_rasterizer_log_stats(&((const egl_graphics_device*)dev_)->rasterizer); }
EGL_INLINE egl_rasterizer_stats egl_graphics_device_get_stats(const void* dev_) { return egl_rasterizer_get_stats(&((const egl_graphics_device*)dev_)->rasterizer); }
EGL_INLINE void egl_graphics_device_reset_stats(void* dev_) { egl_rasterizer_reset_stats(&((egl_graphics_device*)dev_)->rasterizer); }

//============================================================================
// rasterizer_memory
//============================================================================
// Fills a rasterizer configuration from explicit buffers supplied by the
// application. Set the configuration fields and buffer pointers, then call
// egl_rasterizer_memory_init(). This replaces the C++ rasterizer_memory
// template that computed all array sizes from the config type.
typedef struct egl_rasterizer_memory {
    // ---- configuration ----
    uint8_t  tile_width, tile_height;
    uint8_t  tile_order;        // e_tile_order
    uint8_t  num_tile_buffers;  // max_concurrency (1 unless multithreaded)
    uint8_t  rt0_fmt, rt1_fmt, rt2_fmt, rt3_fmt;
    uint8_t  depth_format;      // egl_depth_format
    uint8_t  depth_hiz;
    uint16_t max_dispatches;
    uint16_t pso_store_size;
    uint16_t max_pso_state_size;
    uint16_t max_clusters;
    uint16_t max_cluster_strips;
    uint16_t num_strip_clusters;
    uint16_t max_ptv_buffer_size;
    uint16_t vcache_size;
    uint8_t  max_dma_transfers;
    uint16_t dma_buffer_px;
    // ---- buffers ----
    void*                    rt[rasterizer_max_rts];
    void*                    depth;
    uint16_t*                hiz;
    egl_rasterizer_dispatch* dispatches;
    void*                    pso_store;
    egl_rasterizer_tile*     tiles;
    uint16_t*                tile_map;
    egl_rasterizer_cluster*  clusters;
    uint8_t*                 cluster_strips;
    void*                    ptv_buffer;
    void*                    vcache_buf;
    egl_rasterizer_vertex_cache_offset_t* vcache_offs;
    void*                    dma_buf;
    egl_rasterizer_data_transfer* dma_transfers;
} egl_rasterizer_memory;

void egl_rasterizer_memory_init(egl_rasterizer_memory* mem_, void* dev_);

// number of tiles for the current display/render target size
EGL_INLINE uint16_t egl_rasterizer_memory_num_tiles(uint16_t fb_width_, uint16_t fb_height_, uint8_t tile_width_, uint8_t tile_height_)
{
    return (uint16_t)(((fb_width_ + tile_width_ - 1) / tile_width_) * ((fb_height_ + tile_height_ - 1) / tile_height_));
}
//----------------------------------------------------------------------------

#endif  // EGL_DEVICE_H
