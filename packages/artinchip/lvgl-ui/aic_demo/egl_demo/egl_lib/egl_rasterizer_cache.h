//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Post-transform vertex cache (v-cache). Clusters that are binned to several
// tiles only need to be vertex transformed once: the result is stored in this
// cache and reused for the following tiles.
//============================================================================

#ifndef EGL_RASTERIZER_CACHE_H
#define EGL_RASTERIZER_CACHE_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer_psc.h"

//============================================================================
// rasterizer_vertex_cache_cfg
//============================================================================
typedef struct egl_rasterizer_vertex_cache_cfg {
    void*                                cache;
    void*                                tmp_cluster_ptv_buffer;
    egl_rasterizer_vertex_cache_offset_t* cluster_vcache_offs;
    size_t                               cache_size;
    size_t                               tmp_ptv_buffer_size;
    size_t                               max_clusters;
} egl_rasterizer_vertex_cache_cfg;

void egl_rasterizer_vertex_cache_cfg_init(egl_rasterizer_vertex_cache_cfg* cfg_);
void egl_rasterizer_vertex_cache_cfg_set_cache(egl_rasterizer_vertex_cache_cfg* cfg_, void* cache_, size_t cache_size_);
void egl_rasterizer_vertex_cache_cfg_set_cluster_ptv_buffer(egl_rasterizer_vertex_cache_cfg* cfg_, void* ptv_buffer_, size_t ptv_buffer_size_);
void egl_rasterizer_vertex_cache_cfg_set_cache_clusters(egl_rasterizer_vertex_cache_cfg* cfg_, egl_rasterizer_vertex_cache_offset_t* vcache_offs_, size_t max_clusters_);

//============================================================================
// rasterizer_vertex_cache
//============================================================================
typedef struct egl_rasterizer_vertex_cache {
    egl_rasterizer_vertex_cache_cfg m_cfg;
    size_t                          m_cache_alloc_pos;
} egl_rasterizer_vertex_cache;

void egl_rasterizer_vertex_cache_init(egl_rasterizer_vertex_cache* vc_, const egl_rasterizer_vertex_cache_cfg* cfg_);
void egl_rasterizer_vertex_cache_clear(egl_rasterizer_vertex_cache* vc_);

// returns the post-transform vertex buffer for the given cluster, transforming
// the cluster first if it isn't in the cache yet
const void* egl_rasterizer_vertex_cache_get_cluster_ptv_buffer(egl_rasterizer_vertex_cache* vc_,
                                                               const egl_psc* psc_, const void* pso_state_,
                                                               const void* cluster_,
                                                               egl_rasterizer_local_cluster_index_t cluster_idx_,
                                                               egl_rasterizer_global_cluster_index_t global_cluster_idx_,
                                                               uint16_t thread_idx_);
//----------------------------------------------------------------------------

#endif  // EGL_RASTERIZER_CACHE_H
