//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Tile based deferred rasterizer.
//
// Pipeline (identical to the C++ original):
//   1. dispatch_pso() bins the clusters of the PSO to the screen tiles.
//   2. commit() rasterizes the tiles: for every tile the clusters are
//      transformed (with the v-cache) and their triangles are rasterized into
//      the tile buffers, then the tile is handed to the device.
//
// The triangle rasterizer uses integer edge functions with 4 bits of sub-pixel
// precision, an integer DDA for the scanlines and integer depth comparison.
//============================================================================

#ifndef EGL_RASTERIZER_H
#define EGL_RASTERIZER_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer_tiling.h"
#include "egl_rasterizer_target.h"
#include "egl_rasterizer_cache.h"
#include "egl_rasterizer_psc.h"
#include "egl_fast_math.h"
#include "egl_pixel.h"

//============================================================================
// types
//============================================================================
typedef struct egl_rasterizer_dispatch {
    const egl_psc* psc;
} egl_rasterizer_dispatch;

typedef struct egl_rasterizer_data_transfer {
    size_t   data_offset;
    uint16_t x, y;
    uint16_t width, height;
} egl_rasterizer_data_transfer;

//============================================================================
// rasterizer_cfg
//============================================================================
typedef struct egl_rasterizer_cfg {
    egl_rasterizer_dispatch*     dispatches;
    uint16_t                     max_dispatches;
    void*                        pso_store;
    size_t                       pso_store_size;
    egl_rasterizer_depth_target  depth;
    uint8_t                      rt_pixel_sizes[rasterizer_max_rts];
    void* const*                 rts;
    uint16_t                     num_tile_buffers;
    uint16_t                     max_pso_state_size;
} egl_rasterizer_cfg;

void egl_rasterizer_cfg_init(egl_rasterizer_cfg* cfg_);
void egl_rasterizer_cfg_set_dispatches(egl_rasterizer_cfg* cfg_, egl_rasterizer_dispatch* dispatches_, uint16_t max_dispatches_);
void egl_rasterizer_cfg_set_pso_store(egl_rasterizer_cfg* cfg_, void* pso_store_, size_t pso_store_size_, uint16_t max_pso_state_size_);
void egl_rasterizer_cfg_set_tile_buffers(egl_rasterizer_cfg* cfg_, void* const* rts_, void* depth_buf_, uint16_t* hiz_buf_,
                                         egl_depth_format depth_fmt_, uint16_t num_tile_buffers_);

//============================================================================
// render_target_cfg
//============================================================================
typedef struct egl_render_target_cfg {
    uint16_t                    rt_width, rt_height;
    egl_vec2f                   rt_coord_scale;
    uint16_t                    tile_pitch;
    egl_rasterizer_depth_target depth;
    void* const*                rts;
} egl_render_target_cfg;

//============================================================================
// rasterizer_stats
//============================================================================
typedef struct egl_rasterizer_stats {
    size_t num_dispatches;
    size_t pso_store_size;
    size_t max_pso_state_size;
    size_t num_cluster_strips;
    size_t tmp_ptv_buffer_size;
    size_t num_clusters;
    size_t max_tile_clusters;
} egl_rasterizer_stats;

void egl_rasterizer_stats_reset(egl_rasterizer_stats* s_);
void egl_rasterizer_stats_log(const egl_rasterizer_stats* s_);

//============================================================================
// rasterizer callback (implemented by the graphics device)
//============================================================================
typedef struct egl_rasterizer_callback {
    void (*submit_tile)(void* user_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_, egl_vec2u16 reg_end_, uint16_t thread_idx_);
    void* user;
} egl_rasterizer_callback;

//============================================================================
// rasterizer
//============================================================================
typedef struct egl_rasterizer {
    const egl_rasterizer_callback* m_callback;
    egl_rasterizer_cfg             m_cfg;
    egl_rasterizer_tiling          m_tiling;
    egl_rasterizer_vertex_cache    m_vcache;
    egl_rasterizer_dispatch_index_t m_num_dispatches;
    egl_rasterizer_global_cluster_index_t m_num_clusters;
    size_t                         m_pso_write_pos;
    uint8_t                        m_clear_depth;
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    egl_rasterizer_stats m_stats;
#endif
} egl_rasterizer;

void egl_rasterizer_init(egl_rasterizer* r_, const egl_rasterizer_cfg* cfg_, const egl_rasterizer_tiling_cfg* tcfg_,
                         const egl_rasterizer_vertex_cache_cfg* vccfg_);
void egl_rasterizer_set_callback(egl_rasterizer* r_, const egl_rasterizer_callback* cb_);

EGL_FINLINE void* const* egl_rasterizer_render_targets(const egl_rasterizer* r_) { return r_->m_cfg.rts; }
EGL_FINLINE const egl_rasterizer_depth_target* egl_rasterizer_depth_target_get(const egl_rasterizer* r_) { return &r_->m_cfg.depth; }

void egl_rasterizer_clear_depth(egl_rasterizer* r_, egl_clear_depth clear_depth_);
void egl_rasterizer_dispatch_pso(egl_rasterizer* r_, const egl_psc* psc_);
void egl_rasterizer_commit(egl_rasterizer* r_);
void egl_rasterizer_rasterize_tile(egl_rasterizer* r_, const egl_render_target_cfg* rt_cfg_, egl_rasterizer_tile* tile_);

void egl_rasterizer_reset_stats(egl_rasterizer* r_);
void egl_rasterizer_log_stats(const egl_rasterizer* r_);
egl_rasterizer_stats egl_rasterizer_get_stats(const egl_rasterizer* r_);
//----------------------------------------------------------------------------

#endif  // EGL_RASTERIZER_H
