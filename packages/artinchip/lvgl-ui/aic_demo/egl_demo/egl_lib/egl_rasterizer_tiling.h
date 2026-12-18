//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Frame buffer tiling: tile list, per-tile cluster binning and cluster strips.
//============================================================================

#ifndef EGL_RASTERIZER_TILING_H
#define EGL_RASTERIZER_TILING_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer_config.h"
#include "egl_math.h"

//============================================================================
// rasterizer_cluster
//============================================================================
typedef struct egl_rasterizer_cluster {
    egl_rasterizer_dispatch_index_t     dispatch_idx;
    egl_rasterizer_local_cluster_index_t local_cluster_idx;
#if EGL_BUILDOP_RASTERIZER_HIZ == 1
    uint8_t  hiz_x, hiz_y;
    uint8_t  hiz_width, hiz_height;
    uint16_t hiz_minz, hiz_maxz;
#endif
} egl_rasterizer_cluster;

//============================================================================
// rasterizer_tile_cluster_strip
//============================================================================
// Variable length: the allocated stride is
//   sizeof(egl_rasterizer_tile_cluster_strip) + sizeof(uint16_t)*(num_clusters-1)
// which is exactly what the C++ template rasterizer_tile_cluster_strip<N> uses.
typedef struct egl_rasterizer_tile_cluster_strip {
    egl_rasterizer_cluster_strip_index_t next;
    egl_rasterizer_global_cluster_index_t global_cluster_idx[1];
} egl_rasterizer_tile_cluster_strip;

#define EGL_CLUSTER_STRIP_SIZE(num_clusters__) \
    (sizeof(egl_rasterizer_tile_cluster_strip) + sizeof(uint16_t) * ((num_clusters__) - 1))

//============================================================================
// rasterizer_tile
//============================================================================
typedef struct egl_rasterizer_tile {
    egl_rasterizer_cluster_strip_index_t cluster_strip_first, cluster_strip_last;
    egl_rasterizer_global_cluster_index_t num_clusters;
    uint8_t                              x, y;
    egl_vec2u8                           tile_min, tile_end;
} egl_rasterizer_tile;

//============================================================================
// e_tile_order
//============================================================================
typedef enum e_tile_order {
    tileorder_linear,
    tileorder_morton
} e_tile_order;

//============================================================================
// rasterizer_tiling_cfg
//============================================================================
typedef struct egl_rasterizer_tiling_cfg {
    e_tile_order             tile_order;
    egl_rasterizer_tile*     tiles;
    uint16_t*                tile_map;
    egl_rasterizer_cluster*  clusters;
    uint16_t                 max_clusters;
    uint8_t*                 cluster_strips;
    uint16_t                 cluster_strip_size;
    uint16_t                 cluster_strip_cluster_mask;
    uint16_t                 max_cluster_strips;
    uint16_t                 rt_width, rt_height;
    egl_rasterizer_tile_size_t tile_width, tile_height;
} egl_rasterizer_tiling_cfg;

//============================================================================
// rasterizer_tiling
//============================================================================
typedef struct egl_rasterizer_tiling {
    egl_rasterizer_tiling_cfg            m_cfg;
    uint16_t                             m_num_tiles;
    uint8_t                              m_tile_width_shift, m_tile_height_shift;
    uint8_t                              m_tiled_width, m_tiled_height;
    egl_rasterizer_global_cluster_index_t m_num_clusters;
    egl_rasterizer_cluster_strip_index_t  m_num_cluster_strips;
} egl_rasterizer_tiling;

void egl_rasterizer_tiling_cfg_init(egl_rasterizer_tiling_cfg* cfg_);
void egl_rasterizer_tiling_cfg_set_render_target_size(egl_rasterizer_tiling_cfg* cfg_, uint16_t width_, uint16_t height_);
void egl_rasterizer_tiling_cfg_set_tiles(egl_rasterizer_tiling_cfg* cfg_, egl_rasterizer_tile* tiles_, uint16_t* tile_map_,
                                         uint8_t tile_width_, uint8_t tile_height_);
void egl_rasterizer_tiling_cfg_set_tile_order(egl_rasterizer_tiling_cfg* cfg_, e_tile_order order_);
void egl_rasterizer_tiling_cfg_set_clusters(egl_rasterizer_tiling_cfg* cfg_, egl_rasterizer_cluster* clusters_, uint16_t max_clusters_);
void egl_rasterizer_tiling_cfg_set_cluster_strips(egl_rasterizer_tiling_cfg* cfg_, void* cluster_strips_,
                                                  uint16_t max_cluster_strips_, uint16_t num_strip_clusters_);

void egl_rasterizer_tiling_init(egl_rasterizer_tiling* t_, const egl_rasterizer_tiling_cfg* cfg_);
void egl_rasterizer_tiling_clear(egl_rasterizer_tiling* t_);

// bin a whole-screen cluster (used by psc_geometry_cluster)
void egl_rasterizer_tiling_add_cluster(egl_rasterizer_tiling* t_, egl_rasterizer_dispatch_index_t dispatch_idx_,
                                       egl_rasterizer_local_cluster_index_t local_cluster_idx_);
// bin a sphere cluster
void egl_rasterizer_tiling_add_cluster_sphere(egl_rasterizer_tiling* t_, const egl_mat44f* v2p_, egl_vec3f pos_, float rad_,
                                              egl_rasterizer_dispatch_index_t dispatch_idx_,
                                              egl_rasterizer_local_cluster_index_t local_cluster_idx_);
// bin a cluster with normalized screen-space bounds (xy = min, zw = max in [0,1])
void egl_rasterizer_tiling_add_cluster_bbox(egl_rasterizer_tiling* t_, egl_vec3f bbox_min_, egl_vec3f bbox_max_,
                                            egl_rasterizer_dispatch_index_t dispatch_idx_,
                                            egl_rasterizer_local_cluster_index_t local_cluster_idx_);

EGL_FINLINE uint16_t egl_rasterizer_tiling_rt_width(const egl_rasterizer_tiling* t_) { return t_->m_cfg.rt_width; }
EGL_FINLINE uint16_t egl_rasterizer_tiling_rt_height(const egl_rasterizer_tiling* t_) { return t_->m_cfg.rt_height; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tile_width(const egl_rasterizer_tiling* t_) { return t_->m_cfg.tile_width; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tile_height(const egl_rasterizer_tiling* t_) { return t_->m_cfg.tile_height; }
EGL_FINLINE uint16_t egl_rasterizer_tiling_num_tiles(const egl_rasterizer_tiling* t_) { return t_->m_num_tiles; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tile_width_shift(const egl_rasterizer_tiling* t_) { return t_->m_tile_width_shift; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tile_height_shift(const egl_rasterizer_tiling* t_) { return t_->m_tile_height_shift; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tiled_width(const egl_rasterizer_tiling* t_) { return t_->m_tiled_width; }
EGL_FINLINE uint8_t egl_rasterizer_tiling_tiled_height(const egl_rasterizer_tiling* t_) { return t_->m_tiled_height; }
EGL_FINLINE egl_rasterizer_tile* egl_rasterizer_tiling_tiles(const egl_rasterizer_tiling* t_) { return t_->m_cfg.tiles; }
EGL_FINLINE egl_rasterizer_global_cluster_index_t egl_rasterizer_tiling_num_clusters(const egl_rasterizer_tiling* t_) { return t_->m_num_clusters; }
EGL_FINLINE egl_rasterizer_cluster_strip_index_t egl_rasterizer_tiling_num_cluster_strips(const egl_rasterizer_tiling* t_) { return t_->m_num_cluster_strips; }
EGL_FINLINE const egl_rasterizer_cluster* egl_rasterizer_tiling_cluster(const egl_rasterizer_tiling* t_, egl_rasterizer_global_cluster_index_t idx_)
{
    EGL_ASSERT_PEDANTIC(idx_ < t_->m_num_clusters);
    return &t_->m_cfg.clusters[idx_];
}
EGL_FINLINE const egl_rasterizer_tile_cluster_strip* egl_rasterizer_tiling_cluster_strip(const egl_rasterizer_tiling* t_, egl_rasterizer_cluster_strip_index_t strip_idx_)
{
    EGL_ASSERT_PEDANTIC(strip_idx_ < t_->m_num_cluster_strips);
    return (const egl_rasterizer_tile_cluster_strip*)(t_->m_cfg.cluster_strips + (size_t)strip_idx_ * t_->m_cfg.cluster_strip_size);
}
//----------------------------------------------------------------------------

#endif  // EGL_RASTERIZER_TILING_H
