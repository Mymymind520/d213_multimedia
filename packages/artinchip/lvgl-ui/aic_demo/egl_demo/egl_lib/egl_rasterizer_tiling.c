//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_rasterizer_tiling.h"
#include "egl_math.h"
//----------------------------------------------------------------------------

//============================================================================
// helpers
//============================================================================
static uint8_t egl_morton_coord2d(uint16_t z_)
{
    z_ &= 0x5555;
    z_ = (z_ ^ (z_ >> 1)) & 0x3333;
    z_ = (z_ ^ (z_ >> 2)) & 0x0f0f;
    z_ = z_ ^ (z_ >> 4);
    return (uint8_t)z_;
}
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_tiling_cfg
//============================================================================
void egl_rasterizer_tiling_cfg_init(egl_rasterizer_tiling_cfg* cfg_)
{
    cfg_->tile_order        = tileorder_morton;
    cfg_->tiles             = 0;
    cfg_->tile_map          = 0;
    cfg_->clusters          = 0;
    cfg_->max_clusters      = 0;
    cfg_->cluster_strips    = 0;
    cfg_->max_cluster_strips = 0;
    cfg_->rt_width          = 0;
    cfg_->rt_height         = 0;
    cfg_->tile_width        = 0;
    cfg_->tile_height       = 0;
    cfg_->cluster_strip_size         = 0;
    cfg_->cluster_strip_cluster_mask = 0;
}
//----

void egl_rasterizer_tiling_cfg_set_render_target_size(egl_rasterizer_tiling_cfg* cfg_, uint16_t width_, uint16_t height_)
{
    cfg_->rt_width  = width_;
    cfg_->rt_height = height_;
}
//----

void egl_rasterizer_tiling_cfg_set_tiles(egl_rasterizer_tiling_cfg* cfg_, egl_rasterizer_tile* tiles_, uint16_t* tile_map_,
                                         uint8_t tile_width_, uint8_t tile_height_)
{
    cfg_->tiles       = tiles_;
    cfg_->tile_map    = tile_map_;
    cfg_->tile_width  = tile_width_;
    cfg_->tile_height = tile_height_;
}
//----

void egl_rasterizer_tiling_cfg_set_tile_order(egl_rasterizer_tiling_cfg* cfg_, e_tile_order order_)
{
    cfg_->tile_order = order_;
}
//----

void egl_rasterizer_tiling_cfg_set_clusters(egl_rasterizer_tiling_cfg* cfg_, egl_rasterizer_cluster* clusters_, uint16_t max_clusters_)
{
    cfg_->clusters     = clusters_;
    cfg_->max_clusters = max_clusters_;
}
//----

void egl_rasterizer_tiling_cfg_set_cluster_strips(egl_rasterizer_tiling_cfg* cfg_, void* cluster_strips_,
                                                  uint16_t max_cluster_strips_, uint16_t num_strip_clusters_)
{
    EGL_ASSERT((num_strip_clusters_ & (num_strip_clusters_ - 1)) == 0);
    cfg_->cluster_strips             = (uint8_t*)cluster_strips_;
    cfg_->max_cluster_strips         = max_cluster_strips_;
    cfg_->cluster_strip_cluster_mask = (uint16_t)(num_strip_clusters_ - 1);
    cfg_->cluster_strip_size         = (uint16_t)EGL_CLUSTER_STRIP_SIZE(num_strip_clusters_);
}
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_tiling
//============================================================================
void egl_rasterizer_tiling_init(egl_rasterizer_tiling* t_, const egl_rasterizer_tiling_cfg* cfg_)
{
    EGL_ASSERT(cfg_->tiles && cfg_->clusters && cfg_->cluster_strips);
    EGL_ASSERT((cfg_->tile_width & (cfg_->tile_width - 1)) == 0 && (cfg_->tile_height & (cfg_->tile_height - 1)) == 0);
    t_->m_cfg = *cfg_;

    // calculate tiling values
    t_->m_tile_width_shift = 0;
    {
        uint16_t v;
        for (v = (uint16_t)(cfg_->tile_width >> 1); v; v >>= 1)
            ++t_->m_tile_width_shift;
    }
    t_->m_tile_height_shift = 0;
    {
        uint16_t v;
        for (v = (uint16_t)(cfg_->tile_height >> 1); v; v >>= 1)
            ++t_->m_tile_height_shift;
    }
    {
        uint16_t tiled_width  = (uint16_t)((cfg_->rt_width + cfg_->tile_width - 1) >> t_->m_tile_width_shift);
        uint16_t tiled_height = (uint16_t)((cfg_->rt_height + cfg_->tile_height - 1) >> t_->m_tile_height_shift);
        EGL_ASSERT(tiled_width < 256 && tiled_height < 256);
        t_->m_tiled_width  = (uint8_t)tiled_width;
        t_->m_tiled_height = (uint8_t)tiled_height;
        t_->m_num_tiles    = (uint16_t)(t_->m_tiled_width * t_->m_tiled_height);
    }

    // setup tiles
    if (cfg_->tile_map)
        egl_mem_zero(cfg_->tile_map, (size_t)t_->m_num_tiles * sizeof(*cfg_->tile_map));
    {
        egl_rasterizer_tile* tile     = cfg_->tiles;
        egl_rasterizer_tile* tile_end = tile + t_->m_num_tiles;
        uint16_t             tile_idx = 0;
        do {
            tile->tile_min.x = cfg_->tile_width;
            tile->tile_min.y = cfg_->tile_height;
            tile->tile_end.x = 0;
            tile->tile_end.y = 0;
            switch (cfg_->tile_order) {
                case tileorder_linear: {
                    tile->x = (uint8_t)(tile_idx % t_->m_tiled_width);
                    tile->y = (uint8_t)(tile_idx / t_->m_tiled_width);
                    ++tile_idx;
                } break;

                case tileorder_morton: {
                    uint8_t x, y;
                    do {
                        x = egl_morton_coord2d(tile_idx);
                        y = egl_morton_coord2d((uint16_t)(tile_idx >> 1));
                        ++tile_idx;
                    } while (x >= t_->m_tiled_width || y >= t_->m_tiled_height);
                    tile->x = x;
                    tile->y = y;
                } break;

                default: EGL_ERROR("Unsupported tiling order.\r\n");
            }
            if (cfg_->tile_map)
                cfg_->tile_map[tile->x + tile->y * t_->m_tiled_width] = (uint16_t)(tile - cfg_->tiles);
        } while (++tile < tile_end);
    }
    egl_rasterizer_tiling_clear(t_);
}
//----

void egl_rasterizer_tiling_clear(egl_rasterizer_tiling* t_)
{
    egl_rasterizer_tile* tile;
    egl_rasterizer_tile* tile_end;
    if (!t_->m_cfg.tiles)
        return;
    tile     = t_->m_cfg.tiles;
    tile_end = tile + (uint16_t)(t_->m_tiled_width * t_->m_tiled_height);
    do {
        tile->num_clusters = 0;
    } while (++tile < tile_end);
    t_->m_num_clusters        = 0;
    t_->m_num_cluster_strips  = 0;
}
//----------------------------------------------------------------------------

//============================================================================
// add_cluster (full screen)
//============================================================================
void egl_rasterizer_tiling_add_cluster(egl_rasterizer_tiling* t_, egl_rasterizer_dispatch_index_t dispatch_idx_,
                                       egl_rasterizer_local_cluster_index_t local_cluster_idx_)
{
    egl_rasterizer_tiling_add_cluster_bbox(t_, EGL_V3(0.0f, 0.0f, 0.0f), EGL_V3(1.0f, 1.0f, 1.0f), dispatch_idx_, local_cluster_idx_);
}
//----------------------------------------------------------------------------

//============================================================================
// add_cluster (sphere)
//============================================================================
void egl_rasterizer_tiling_add_cluster_sphere(egl_rasterizer_tiling* t_, const egl_mat44f* v2p_, egl_vec3f pos_, float rad_,
                                              egl_rasterizer_dispatch_index_t dispatch_idx_,
                                              egl_rasterizer_local_cluster_index_t local_cluster_idx_)
{
    egl_vec4f bbox;
    float     min_z, min_q, max_z, max_q;
    if (pos_.z < -rad_)
        return;
    if (pos_.z < rad_ + 0.1f) {
        egl_rasterizer_tiling_add_cluster(t_, dispatch_idx_, local_cluster_idx_);
        return;
    }
    bbox  = egl_sphere_screen_extents(pos_, rad_, v2p_);
    min_z = pos_.z - rad_;
    min_q = min_z * v2p_->z.z + v2p_->w.z;
    max_z = pos_.z + rad_;
    max_q = max_z * v2p_->z.z + v2p_->w.z;
    egl_rasterizer_tiling_add_cluster_bbox(t_,
                                           EGL_V3(0.5f + 0.5f * bbox.x, 0.5f - 0.5f * bbox.w, min_q > 0.0f ? min_q / min_z : 0.0f),
                                           EGL_V3(0.5f + 0.5f * bbox.z, 0.5f - 0.5f * bbox.y, max_q > 0.0f ? max_q / max_z : 0.0f),
                                           dispatch_idx_, local_cluster_idx_);
}
//----------------------------------------------------------------------------

//============================================================================
// add_cluster (normalized screen bbox)
//============================================================================
void egl_rasterizer_tiling_add_cluster_bbox(egl_rasterizer_tiling* t_, egl_vec3f bbox_min_, egl_vec3f bbox_max_,
                                            egl_rasterizer_dispatch_index_t dispatch_idx_,
                                            egl_rasterizer_local_cluster_index_t local_cluster_idx_)
{
    uint16_t bbox_min_x, bbox_end_x, bbox_min_y, bbox_end_y;
    uint16_t bbox_tile_min_x, bbox_tile_end_x, bbox_tile_min_y, bbox_tile_end_y;
    uint8_t  twidth, theight;
    egl_rasterizer_global_cluster_index_t global_cluster_idx;
    egl_rasterizer_cluster*               cluster;

    EGL_ASSERT(t_->m_cfg.tiles);
    EGL_ASSERT(local_cluster_idx_ < rasterizer_max_local_clusters);

    bbox_min_x = (uint16_t)egl_max_i32(0, (int32_t)(bbox_min_.x * t_->m_cfg.rt_width));
    bbox_end_x = (uint16_t)egl_clamp_i32((int32_t)(bbox_max_.x * t_->m_cfg.rt_width) + 1, 0, t_->m_cfg.rt_width);
    bbox_min_y = (uint16_t)egl_max_i32(0, (int32_t)(bbox_min_.y * t_->m_cfg.rt_height));
    bbox_end_y = (uint16_t)egl_clamp_i32((int32_t)(bbox_max_.y * t_->m_cfg.rt_height) + 1, 0, t_->m_cfg.rt_height);

    bbox_tile_min_x = (uint16_t)(bbox_min_x >> t_->m_tile_width_shift);
    bbox_tile_end_x = (uint16_t)((bbox_end_x + t_->m_cfg.tile_width - 1) >> t_->m_tile_width_shift);
    bbox_tile_min_y = (uint16_t)(bbox_min_y >> t_->m_tile_height_shift);
    bbox_tile_end_y = (uint16_t)((bbox_end_y + t_->m_cfg.tile_height - 1) >> t_->m_tile_height_shift);

    twidth  = (uint8_t)egl_max_i32(0, (int32_t)bbox_tile_end_x - (int32_t)bbox_tile_min_x);
    theight = (uint8_t)egl_max_i32(0, (int32_t)bbox_tile_end_y - (int32_t)bbox_tile_min_y);
    if (!twidth || !theight)
        return;

    // setup cluster
    global_cluster_idx = t_->m_num_clusters++;
    cluster            = &t_->m_cfg.clusters[global_cluster_idx];
    cluster->dispatch_idx = dispatch_idx_;
    if (twidth == 1 && theight == 1)
        local_cluster_idx_ |= rasterizer_max_local_clusters;
    cluster->local_cluster_idx = local_cluster_idx_;
#if EGL_BUILDOP_RASTERIZER_HIZ == 1
    cluster->hiz_x      = (uint8_t)(bbox_min_x / rasterizer_hiz_tile_width);
    cluster->hiz_width  = (uint8_t)((bbox_end_x + rasterizer_hiz_tile_width - 1) / rasterizer_hiz_tile_width - cluster->hiz_x);
    cluster->hiz_y      = (uint8_t)(bbox_min_y / rasterizer_hiz_tile_width);
    cluster->hiz_height = (uint8_t)((bbox_end_y + rasterizer_hiz_tile_width - 1) / rasterizer_hiz_tile_width - cluster->hiz_y);
    cluster->hiz_minz   = (uint16_t)(65535.0f * bbox_min_.z);
    cluster->hiz_maxz   = (uint16_t)(65535.0f * bbox_max_.z);
#else
    (void)bbox_min_;
    (void)bbox_max_;
#endif

    // bin the cluster to tiles
    {
        uint16_t tmap_idx = (uint16_t)(bbox_tile_min_x + bbox_tile_min_y * t_->m_tiled_width);
        uint8_t  ty;
        for (ty = 0; ty < theight; ++ty) {
            uint8_t tx;
            for (tx = 0; tx < twidth; ++tx, ++tmap_idx) {
                uint16_t             tile_linear = t_->m_cfg.tile_map ? t_->m_cfg.tile_map[tmap_idx] : tmap_idx;
                egl_rasterizer_tile* tile        = &t_->m_cfg.tiles[tile_linear];
                egl_rasterizer_tile_cluster_strip* cstrip;
                uint16_t             cis_offs = (uint16_t)((tile->num_clusters++) & t_->m_cfg.cluster_strip_cluster_mask);
                if (!cis_offs) {
                    // allocate a new cluster strip for the tile
                    egl_rasterizer_cluster_strip_index_t cstrip_idx;
                    EGL_ASSERT(t_->m_num_cluster_strips < t_->m_cfg.max_cluster_strips);
                    cstrip_idx = t_->m_num_cluster_strips++;
                    cstrip     = (egl_rasterizer_tile_cluster_strip*)(t_->m_cfg.cluster_strips + (size_t)cstrip_idx * t_->m_cfg.cluster_strip_size);
                    cstrip->next = (egl_rasterizer_cluster_strip_index_t)-1;
                    if (tile->num_clusters == 1) {
                        tile->cluster_strip_first = cstrip_idx;
                        tile->cluster_strip_last  = cstrip_idx;
                    } else {
                        ((egl_rasterizer_tile_cluster_strip*)(t_->m_cfg.cluster_strips + (size_t)tile->cluster_strip_last * t_->m_cfg.cluster_strip_size))->next = cstrip_idx;
                        tile->cluster_strip_last = cstrip_idx;
                    }
                } else {
                    cstrip = (egl_rasterizer_tile_cluster_strip*)(t_->m_cfg.cluster_strips + (size_t)tile->cluster_strip_last * t_->m_cfg.cluster_strip_size);
                }

                // assign the cluster to the tile
                cstrip->global_cluster_idx[cis_offs] = global_cluster_idx;
            }
            tmap_idx = (uint16_t)(tmap_idx + t_->m_tiled_width - twidth);
        }
    }
}
//----------------------------------------------------------------------------
