//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_rasterizer_cache.h"
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_vertex_cache_cfg
//============================================================================
void egl_rasterizer_vertex_cache_cfg_init(egl_rasterizer_vertex_cache_cfg* cfg_)
{
    cfg_->cache                  = 0;
    cfg_->tmp_cluster_ptv_buffer = 0;
    cfg_->cluster_vcache_offs    = 0;
    cfg_->cache_size             = 0;
    cfg_->tmp_ptv_buffer_size    = 0;
    cfg_->max_clusters           = 0;
}
//----

void egl_rasterizer_vertex_cache_cfg_set_cache(egl_rasterizer_vertex_cache_cfg* cfg_, void* cache_, size_t cache_size_)
{
    cfg_->cache      = cache_;
    cfg_->cache_size = cache_size_;
}
//----

void egl_rasterizer_vertex_cache_cfg_set_cluster_ptv_buffer(egl_rasterizer_vertex_cache_cfg* cfg_, void* ptv_buffer_, size_t ptv_buffer_size_)
{
    cfg_->tmp_cluster_ptv_buffer = ptv_buffer_;
    cfg_->tmp_ptv_buffer_size    = ptv_buffer_size_;
}
//----

void egl_rasterizer_vertex_cache_cfg_set_cache_clusters(egl_rasterizer_vertex_cache_cfg* cfg_, egl_rasterizer_vertex_cache_offset_t* vcache_offs_, size_t max_clusters_)
{
    cfg_->cluster_vcache_offs = vcache_offs_;
    cfg_->max_clusters        = max_clusters_;
}
//----------------------------------------------------------------------------

//============================================================================
// block header (allocation granularity of the cache)
//============================================================================
typedef struct egl_vcache_block_header {
    egl_rasterizer_global_cluster_index_t cluster_idx;
    egl_rasterizer_vertex_cache_offset_t  num_items;
} egl_vcache_block_header;

EGL_STATIC_ASSERT(sizeof(egl_vcache_block_header) <= rasterizer_tform_cache_block_size);

//============================================================================
// rasterizer_vertex_cache
//============================================================================
void egl_rasterizer_vertex_cache_init(egl_rasterizer_vertex_cache* vc_, const egl_rasterizer_vertex_cache_cfg* cfg_)
{
    EGL_ASSERT(!cfg_->cache_size || cfg_->cache);
    EGL_ASSERT(((size_t)cfg_->cache & 0x3u) == 0);
    EGL_ASSERT(cfg_->cache_size < (size_t)rasterizer_tform_cache_block_size * 0xffffu);
    vc_->m_cfg = *cfg_;
    egl_rasterizer_vertex_cache_clear(vc_);
}
//----

void egl_rasterizer_vertex_cache_clear(egl_rasterizer_vertex_cache* vc_)
{
    egl_vcache_block_header* bh;
    if (!vc_->m_cfg.cache)
        return;
    vc_->m_cache_alloc_pos = 0;
    bh                     = (egl_vcache_block_header*)(vc_->m_cfg.cache);
    bh->cluster_idx        = (egl_rasterizer_global_cluster_index_t)-1;
    bh->num_items          = (egl_rasterizer_vertex_cache_offset_t)(vc_->m_cfg.cache_size / rasterizer_tform_cache_block_size);
    egl_mem_set(vc_->m_cfg.cluster_vcache_offs, 0xff, vc_->m_cfg.max_clusters * sizeof(egl_rasterizer_vertex_cache_offset_t));
}
//----

static void* vcache_cluster_cache(egl_rasterizer_vertex_cache* vc_, egl_rasterizer_global_cluster_index_t cluster_idx_)
{
    egl_rasterizer_vertex_cache_offset_t offs;
    EGL_ASSERT_PEDANTIC(vc_->m_cfg.cluster_vcache_offs);
    if (cluster_idx_ >= vc_->m_cfg.max_clusters)
        return 0;
    offs = vc_->m_cfg.cluster_vcache_offs[cluster_idx_];
    return offs == (egl_rasterizer_vertex_cache_offset_t)-1
               ? 0
               : (uint8_t*)vc_->m_cfg.cache + (size_t)offs * rasterizer_tform_cache_block_size;
}
//----

static void* vcache_alloc_cluster_cache(egl_rasterizer_vertex_cache* vc_, egl_rasterizer_global_cluster_index_t cluster_idx_, size_t num_bytes_)
{
    egl_rasterizer_vertex_cache_offset_t num_items;
    egl_vcache_block_header*            alloc_bh;
    egl_vcache_block_header*            free_bh;
    egl_rasterizer_vertex_cache_offset_t num_freed_items = 0;

    EGL_ASSERT(vc_->m_cfg.cache);
    num_items = (egl_rasterizer_vertex_cache_offset_t)(1 + (num_bytes_ + rasterizer_tform_cache_block_size - 1) / rasterizer_tform_cache_block_size);
    if (cluster_idx_ >= vc_->m_cfg.max_clusters || (size_t)num_items * rasterizer_tform_cache_block_size > vc_->m_cfg.cache_size)
        return vc_->m_cfg.tmp_cluster_ptv_buffer;
    if ((vc_->m_cache_alloc_pos + num_items) * rasterizer_tform_cache_block_size > vc_->m_cfg.cache_size)
        vc_->m_cache_alloc_pos = 0;
    alloc_bh = (egl_vcache_block_header*)((uint8_t*)vc_->m_cfg.cache + vc_->m_cache_alloc_pos * rasterizer_tform_cache_block_size);

    // free enough items for the new allocation
    free_bh = alloc_bh;
    while (num_freed_items < num_items) {
        egl_rasterizer_vertex_cache_offset_t  num_block_items = free_bh->num_items;
        egl_rasterizer_global_cluster_index_t cidx            = free_bh->cluster_idx;
        num_freed_items += num_block_items;
        if (cidx != (egl_rasterizer_global_cluster_index_t)-1)
            vc_->m_cfg.cluster_vcache_offs[cidx] = (egl_rasterizer_vertex_cache_offset_t)-1;
        free_bh = (egl_vcache_block_header*)((uint8_t*)free_bh + (size_t)num_block_items * rasterizer_tform_cache_block_size);
    }

    // allocate the items
    alloc_bh->cluster_idx                   = cluster_idx_;
    alloc_bh->num_items                     = num_items;
    vc_->m_cfg.cluster_vcache_offs[cluster_idx_] = (egl_rasterizer_vertex_cache_offset_t)(vc_->m_cache_alloc_pos + 1);
    vc_->m_cache_alloc_pos += num_items;
    if (num_freed_items > num_items) {
        // add a block header for the remaining items
        egl_vcache_block_header* extra_bh;
        extra_bh              = (egl_vcache_block_header*)((uint8_t*)alloc_bh + (size_t)num_items * rasterizer_tform_cache_block_size);
        extra_bh->cluster_idx = (egl_rasterizer_global_cluster_index_t)-1;
        extra_bh->num_items   = (egl_rasterizer_vertex_cache_offset_t)(num_freed_items - num_items);
    }
    return (uint8_t*)alloc_bh + rasterizer_tform_cache_block_size;
}
//----------------------------------------------------------------------------

//============================================================================
// get_cluster_ptv_buffer
//============================================================================
const void* egl_rasterizer_vertex_cache_get_cluster_ptv_buffer(egl_rasterizer_vertex_cache* vc_,
                                                               const egl_psc* psc_, const void* pso_state_,
                                                               const void* cluster_,
                                                               egl_rasterizer_local_cluster_index_t cluster_idx_,
                                                               egl_rasterizer_global_cluster_index_t global_cluster_idx_,
                                                               uint16_t thread_idx_)
{
    uint8_t num_cluster_vertices;
    void*   ptv_buffer;
    size_t  ptv_buffer_size;

    (void)thread_idx_;
    num_cluster_vertices = psc_->vtbl->num_cluster_vertices(psc_, cluster_);
    ptv_buffer_size      = (size_t)num_cluster_vertices * psc_->ptv_size;

    if (!psc_->vertex_cache || (cluster_idx_ & rasterizer_max_local_clusters) || !vc_->m_cfg.cache_size) {
        // use the temporal store for post-transform vertices
        EGL_ASSERT(ptv_buffer_size <= vc_->m_cfg.tmp_ptv_buffer_size);
        ptv_buffer = vc_->m_cfg.tmp_cluster_ptv_buffer;
    } else {
        // allocate from the v-cache if the result isn't cached yet
        ptv_buffer = vcache_cluster_cache(vc_, global_cluster_idx_);
        if (ptv_buffer)
            return ptv_buffer;
        ptv_buffer = vcache_alloc_cluster_cache(vc_, global_cluster_idx_, ptv_buffer_size);
    }

    // apply the vertex transform and convert clip space positions to NDC
    psc_->vtbl->tform_cluster(psc_, ptv_buffer, pso_state_, cluster_);
    egl_ndc_transform(ptv_buffer, psc_->ptv_size, psc_->ptv_pos_type, num_cluster_vertices);
    return ptv_buffer;
}
//----------------------------------------------------------------------------
