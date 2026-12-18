//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_rasterizer.h"
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_cfg
//============================================================================
void egl_rasterizer_cfg_init(egl_rasterizer_cfg* cfg_)
{
    uint8_t i;
    cfg_->dispatches         = 0;
    cfg_->max_dispatches     = 0;
    cfg_->pso_store          = 0;
    cfg_->pso_store_size     = 0;
    cfg_->max_pso_state_size = 0;
    cfg_->depth.data         = 0;
    cfg_->depth.hiz_data     = 0;
    cfg_->depth.format       = depthfmt_none;
    cfg_->rts                = 0;
    cfg_->num_tile_buffers   = 0;
    for (i = 0; i < rasterizer_max_rts; ++i)
        cfg_->rt_pixel_sizes[i] = 0;
}
//----

void egl_rasterizer_cfg_set_dispatches(egl_rasterizer_cfg* cfg_, egl_rasterizer_dispatch* dispatches_, uint16_t max_dispatches_)
{
    cfg_->dispatches     = dispatches_;
    cfg_->max_dispatches = max_dispatches_;
}
//----

void egl_rasterizer_cfg_set_pso_store(egl_rasterizer_cfg* cfg_, void* pso_store_, size_t pso_store_size_, uint16_t max_pso_state_size_)
{
    cfg_->pso_store          = pso_store_;
    cfg_->pso_store_size     = pso_store_size_;
    cfg_->max_pso_state_size = max_pso_state_size_;
}
//----

void egl_rasterizer_cfg_set_tile_buffers(egl_rasterizer_cfg* cfg_, void* const* rts_, void* depth_buf_, uint16_t* hiz_buf_,
                                         egl_depth_format depth_fmt_, uint16_t num_tile_buffers_)
{
    cfg_->rts              = rts_;
    cfg_->depth.data       = depth_buf_;
    cfg_->depth.hiz_data   = hiz_buf_;
    cfg_->depth.format     = depth_fmt_;
    cfg_->num_tile_buffers = num_tile_buffers_;
}
//----------------------------------------------------------------------------

//============================================================================
// rasterizer_stats
//============================================================================
void egl_rasterizer_stats_reset(egl_rasterizer_stats* s_)
{
    s_->num_dispatches      = 0;
    s_->pso_store_size      = 0;
    s_->max_pso_state_size  = 0;
    s_->num_cluster_strips  = 0;
    s_->tmp_ptv_buffer_size = 0;
    s_->num_clusters        = 0;
    s_->max_tile_clusters   = 0;
}
//----

void egl_rasterizer_stats_log(const egl_rasterizer_stats* s_)
{
    EGL_LOGF("> Max dispatches: %i\r\n", (int)s_->num_dispatches);
    EGL_LOGF("> Max PSO store: %i\r\n", (int)s_->pso_store_size);
    EGL_LOGF("> Max PSO state: %i\r\n", (int)s_->max_pso_state_size);
    EGL_LOGF("> Max cluster strips: %i\r\n", (int)s_->num_cluster_strips);
    EGL_LOGF("> Max PTV buffer size: %i\r\n", (int)s_->tmp_ptv_buffer_size);
    EGL_LOGF("> Max clusters: %i\r\n", (int)s_->num_clusters);
    EGL_LOGF("> Max tile clusters: %i\r\n", (int)s_->max_tile_clusters);
}
//----------------------------------------------------------------------------

//============================================================================
// rasterizer
//============================================================================
void egl_rasterizer_init(egl_rasterizer* r_, const egl_rasterizer_cfg* cfg_, const egl_rasterizer_tiling_cfg* tcfg_,
                         const egl_rasterizer_vertex_cache_cfg* vccfg_)
{
    EGL_ASSERT(cfg_->depth.format == depthfmt_none || cfg_->depth.data);
    egl_rasterizer_tiling_init(&r_->m_tiling, tcfg_);
    egl_rasterizer_vertex_cache_init(&r_->m_vcache, vccfg_);
    r_->m_cfg            = *cfg_;
    r_->m_num_dispatches = 0;
    r_->m_num_clusters   = 0;
    r_->m_pso_write_pos  = 0;
    r_->m_clear_depth    = (uint8_t)cleardepth_max;
    EGL_ASSERT(((size_t)cfg_->pso_store & (sizeof(size_t) - 1)) == 0);

    // clear the render targets
    {
        unsigned num_tile_buffer_pixels = (unsigned)r_->m_tiling.m_cfg.tile_width * r_->m_tiling.m_cfg.tile_height * r_->m_cfg.num_tile_buffers;
        uint8_t  rt_idx;
        for (rt_idx = 0; rt_idx < rasterizer_max_rts; ++rt_idx) {
            size_t rt_tile_size = (size_t)r_->m_cfg.rt_pixel_sizes[rt_idx] * num_tile_buffer_pixels;
            if (r_->m_cfg.rts[rt_idx] && rt_tile_size)
                egl_mem_zero(r_->m_cfg.rts[rt_idx], rt_tile_size);
        }
    }
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    egl_rasterizer_stats_reset(&r_->m_stats);
#endif
}
//----

void egl_rasterizer_set_callback(egl_rasterizer* r_, const egl_rasterizer_callback* cb_)
{
    r_->m_callback = cb_;
}
//----------------------------------------------------------------------------

//============================================================================
// clear_depth
//============================================================================
void egl_rasterizer_clear_depth(egl_rasterizer* r_, egl_clear_depth clear_depth_)
{
    unsigned num_tile_buffer_pixels = (unsigned)r_->m_tiling.m_cfg.tile_width * r_->m_tiling.m_cfg.tile_height * r_->m_cfg.num_tile_buffers;
    uint8_t  clear_value            = clear_depth_ == cleardepth_max ? 0xff : 0x00;
    r_->m_clear_depth               = (uint8_t)clear_depth_;
    switch (r_->m_cfg.depth.format) {
        case depthfmt_none:
            r_->m_cfg.depth.data     = 0;
            r_->m_cfg.depth.hiz_data = 0;
            break;

        case depthfmt_uint8:
            egl_mem_set(r_->m_cfg.depth.data, clear_value, (size_t)num_tile_buffer_pixels);
            break;

        case depthfmt_uint16:
            egl_mem_set(r_->m_cfg.depth.data, clear_value, (size_t)num_tile_buffer_pixels * sizeof(uint16_t));
            break;

        case depthfmt_float32: {
            float* p     = (float*)r_->m_cfg.depth.data;
            float* p_end = p + num_tile_buffer_pixels;
            if (clear_depth_ == cleardepth_max) {
                do {
                    *p = 1.0f;
                } while (++p < p_end);
            } else {
                egl_mem_zero(p, (size_t)num_tile_buffer_pixels * sizeof(float));
            }
        } break;

        default: EGL_ERROR("Unsupported depth format.\r\n");
    }

    // clear hi-z
    if (r_->m_cfg.depth.hiz_data)
        egl_mem_set(r_->m_cfg.depth.hiz_data, clear_value, (size_t)num_tile_buffer_pixels / rasterizer_hiz_tile_pixels * sizeof(uint16_t));
}
//----------------------------------------------------------------------------

//============================================================================
// dispatch_pso
//============================================================================
void egl_rasterizer_dispatch_pso(egl_rasterizer* r_, const egl_psc* psc_)
{
    egl_psc* pso;
    EGL_ALIGN(8) uint8_t pso_state_buf[256];

    EGL_ASSERT(r_->m_cfg.dispatches);
    EGL_ASSERT(r_->m_num_dispatches < r_->m_cfg.max_dispatches);
    EGL_ASSERT(r_->m_pso_write_pos + psc_->total_size <= r_->m_cfg.pso_store_size);
    EGL_ASSERT(psc_->pso_state_size <= sizeof(pso_state_buf));

    // copy the PSO into the PSO store so that the render state is frozen at
    // dispatch time (the application may reuse/modify its PSC afterwards)
    pso = (egl_psc*)((uint8_t*)r_->m_cfg.pso_store + r_->m_pso_write_pos);
    egl_mem_copy(pso, psc_, psc_->total_size);
    r_->m_cfg.dispatches[r_->m_num_dispatches].psc = pso;

    // bin the clusters
    {
        egl_rasterizer_local_cluster_index_t num_clusters = psc_->vtbl->num_clusters(psc_);
        egl_rasterizer_local_cluster_index_t cidx;
        psc_->vtbl->get_pso_state(psc_, pso_state_buf);
        for (cidx = 0; cidx < num_clusters; ++cidx)
            psc_->vtbl->bin_cluster(psc_, &r_->m_tiling, pso_state_buf, r_->m_num_dispatches, cidx);
        r_->m_num_clusters += num_clusters;
    }
    ++r_->m_num_dispatches;
    r_->m_pso_write_pos = (r_->m_pso_write_pos + psc_->total_size + sizeof(size_t) - 1) & ~(sizeof(size_t) - 1);
}
//----------------------------------------------------------------------------

//============================================================================
// commit
//============================================================================
void egl_rasterizer_commit(egl_rasterizer* r_)
{
    egl_render_target_cfg rt_cfg;
    egl_rasterizer_tile*  tiles;
    size_t                num_tiles;
    size_t                i;

    EGL_ASSERT(r_->m_callback);
    rt_cfg.rt_width  = egl_rasterizer_tiling_rt_width(&r_->m_tiling);
    rt_cfg.rt_height = egl_rasterizer_tiling_rt_height(&r_->m_tiling);
    rt_cfg.rt_coord_scale = EGL_V2((float)((rt_cfg.rt_width / 2) << rasterizer_subpixel_bits),
                                   (float)((rt_cfg.rt_height / 2) << rasterizer_subpixel_bits));
    rt_cfg.depth      = r_->m_cfg.depth;
    rt_cfg.rts        = r_->m_cfg.rts;
    rt_cfg.tile_pitch = egl_rasterizer_tiling_tile_width(&r_->m_tiling);

#if EGL_BUILDOP_RASTERIZER_STATS == 1
    r_->m_stats.num_dispatches     = egl_max_size(r_->m_num_dispatches, r_->m_stats.num_dispatches);
    r_->m_stats.pso_store_size     = egl_max_size(r_->m_pso_write_pos, r_->m_stats.pso_store_size);
    r_->m_stats.num_cluster_strips = egl_max_size(egl_rasterizer_tiling_num_cluster_strips(&r_->m_tiling), r_->m_stats.num_cluster_strips);
    r_->m_stats.num_clusters       = egl_max_size(r_->m_num_clusters, r_->m_stats.num_clusters);
#endif

    // rasterize the tiles
    tiles     = egl_rasterizer_tiling_tiles(&r_->m_tiling);
    num_tiles = egl_rasterizer_tiling_num_tiles(&r_->m_tiling);
    for (i = 0; i < num_tiles; ++i)
        egl_rasterizer_rasterize_tile(r_, &rt_cfg, &tiles[i]);

    // clear the rasterizer state
    egl_rasterizer_tiling_clear(&r_->m_tiling);
    r_->m_num_dispatches = 0;
    r_->m_num_clusters   = 0;
    r_->m_pso_write_pos  = 0;
    egl_rasterizer_vertex_cache_clear(&r_->m_vcache);
}
//----------------------------------------------------------------------------

//============================================================================
// helpers
//============================================================================
typedef struct egl_rasterizer_result {
    egl_vec2u16 tile_min, tile_end;
    uint8_t    hiz_update;
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    size_t max_pso_state_size;
    size_t max_ptv_buffer_size;
#endif
} egl_rasterizer_result;

EGL_FINLINE int32_t egl_cross2d_i32(int32_t ax_, int32_t ay_, int32_t bx_, int32_t by_, int32_t cx_, int32_t cy_)
{
    return (bx_ - ax_) * (cy_ - ay_) - (by_ - ay_) * (cx_ - ax_);
}
//----

// hiz value of one depth sample (16-bit representation, as in the C++ original)
EGL_FINLINE uint16_t egl_hiz_sample(const void* dbuf_, uint32_t offs_, egl_depth_format fmt_)
{
    switch (fmt_) {
        case depthfmt_uint8: return (uint16_t)((uint16_t)((const uint8_t*)dbuf_)[offs_] << 8);
        case depthfmt_uint16: return ((const uint16_t*)dbuf_)[offs_];
        case depthfmt_float32: return (uint16_t)(((const float*)dbuf_)[offs_] * 65535.0f);
        default: return 0;
    }
}
//----------------------------------------------------------------------------

//============================================================================
// update_hiz
//============================================================================
static void egl_rasterizer_update_hiz(egl_rasterizer* r_, const egl_rasterizer_result* res_, egl_hiz_mode hiz_mode_, uint16_t thread_idx_)
{
    uint8_t          tile_width  = egl_rasterizer_tiling_tile_width(&r_->m_tiling);
    uint8_t          tile_height = egl_rasterizer_tiling_tile_height(&r_->m_tiling);
    int32_t          hiz_tile_min_x = res_->tile_min.x / rasterizer_hiz_tile_width;
    int32_t          hiz_tile_min_y = res_->tile_min.y / rasterizer_hiz_tile_width;
    int32_t          hiz_tile_end_x = (res_->tile_end.x + rasterizer_hiz_tile_width - 1) / rasterizer_hiz_tile_width;
    int32_t          hiz_tile_end_y = (res_->tile_end.y + rasterizer_hiz_tile_width - 1) / rasterizer_hiz_tile_width;
    uint16_t         hiz_update_width  = (uint16_t)(hiz_tile_end_x - hiz_tile_min_x);
    uint16_t         hiz_update_height = (uint16_t)(hiz_tile_end_y - hiz_tile_min_y);
    uint16_t         hiz_tile_pitch    = (uint16_t)(tile_width / rasterizer_hiz_tile_width);
    unsigned         tile_buffer_pixel_offset = (unsigned)thread_idx_ * tile_width * tile_height;
    egl_depth_format dfmt              = r_->m_cfg.depth.format;
    const void*      zbuf_base         = (const uint8_t*)r_->m_cfg.depth.data + (size_t)tile_buffer_pixel_offset * egl_depth_format_pixel_size(dfmt);
    uint16_t*        hiz_buf_base      = r_->m_cfg.depth.hiz_data + tile_buffer_pixel_offset / rasterizer_hiz_tile_pixels;
    uint16_t*        hiz_buf           = hiz_buf_base + hiz_tile_min_x + hiz_tile_min_y * hiz_tile_pitch;
    uint16_t*        hiz_buf_end       = hiz_buf + (size_t)hiz_update_height * hiz_tile_pitch;
    uint16_t         hiz_y             = (uint16_t)(hiz_tile_min_y * rasterizer_hiz_tile_width);
    int              use_max           = (hiz_mode_ == hizmode_max);

    if (!hiz_update_width || !hiz_update_height)
        return;
    do {
        uint16_t* hiz_buf_scan_end = hiz_buf + hiz_update_width;
        uint16_t  hiz_x            = (uint16_t)(hiz_tile_min_x * rasterizer_hiz_tile_width);
        do {
            uint32_t zbuf_offs = (uint32_t)(hiz_x + hiz_y * tile_width);
            uint16_t tile_z    = 0;
            uint8_t  row;
            for (row = 0; row < rasterizer_hiz_tile_width; ++row) {
                uint8_t col;
                for (col = 0; col < rasterizer_hiz_tile_width; ++col) {
                    uint16_t z = egl_hiz_sample(zbuf_base, zbuf_offs + col, dfmt);
                    tile_z     = use_max ? egl_max_u16(tile_z, z) : egl_min_u16(tile_z, z);
                }
                zbuf_offs += tile_width;
            }
            *hiz_buf = tile_z;
            hiz_x    = (uint16_t)(hiz_x + rasterizer_hiz_tile_width);
        } while (++hiz_buf < hiz_buf_scan_end);

        hiz_y = (uint16_t)(hiz_y + rasterizer_hiz_tile_width);
        hiz_buf += (uint16_t)(hiz_tile_pitch - hiz_update_width);
    } while (hiz_buf < hiz_buf_end);
}
//----------------------------------------------------------------------------

//============================================================================
// rasterize_cluster
//============================================================================
static void egl_rasterizer_rasterize_cluster(egl_rasterizer* r_, const egl_psc* psc_, egl_rasterizer_result* res_,
                                             const egl_render_target_cfg* rt_cfg_,
                                             uint16_t tile_x_, uint16_t tile_y_, uint16_t tile_width_, uint16_t tile_height_,
                                             size_t tile_buffer_pixel_offset_, const void* pso_state_,
                                             uint16_t thread_idx_, egl_rasterizer_local_cluster_index_t cluster_idx_,
                                             egl_rasterizer_global_cluster_index_t global_cluster_idx_)
{
    const void* cluster;
    const void* ptv_buffer;
    uint16_t    tile_xe, tile_ye;
    uint8_t     num_prims, prim_idx;
    egl_psout   psout;
    void*       depth_buf;

    /* render state hoisted into locals */
    uint8_t  rt0_fmt = psc_->rt0_fmt, rt1_fmt = psc_->rt1_fmt, rt2_fmt = psc_->rt2_fmt, rt3_fmt = psc_->rt3_fmt;
    uint8_t  depth_format = psc_->depth_format;
    uint8_t  depth_func   = psc_->depth_func;
    uint8_t  bci_mode     = psc_->bci_mode;
    uint8_t  tbfc_mode    = psc_->tbfc_mode;
    uint8_t  pos_type     = psc_->ptv_pos_type;
    uint16_t ptv_size     = psc_->ptv_size;
    int      depth_has    = (depth_format != (uint8_t)depthfmt_none);
    int      depth_isf    = (depth_format == (uint8_t)depthfmt_float32);
    int      write_depth  = psc_->depth_write && (pos_type != (uint8_t)egl_ptvpos_vec2) && depth_has;
    int      no_px_test   = psc_->debug_disable_pixel_depth_test;
    uint8_t  dfmt         = depth_format;
    void*    ps_state     = egl_psc_ps_state(psc_);
    egl_ps_fn ps_fn       = psc_->ps_fn;

    (void)thread_idx_;

    EGL_ASSERT(psc_->depth_format == (uint8_t)depthfmt_none || psc_->depth_format == (uint8_t)rt_cfg_->depth.format);

    // get the cluster and its post-transform vertices
    cluster    = psc_->vtbl->cluster(psc_, cluster_idx_ & ~rasterizer_max_local_clusters);
    ptv_buffer = egl_rasterizer_vertex_cache_get_cluster_ptv_buffer(&r_->m_vcache, psc_, pso_state_, cluster,
                                                                   cluster_idx_, global_cluster_idx_, thread_idx_);
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    {
        size_t pss = psc_->pso_state_size;
        size_t ptv = (size_t)psc_->vtbl->num_cluster_vertices(psc_, cluster) * ptv_size;
        res_->max_pso_state_size  = egl_max_size(res_->max_pso_state_size, pss);
        res_->max_ptv_buffer_size = egl_max_size(res_->max_ptv_buffer_size, ptv);
    }
#endif

    // setup the render targets for this cluster
    tile_xe       = (uint16_t)(tile_x_ + tile_width_);
    tile_ye       = (uint16_t)(tile_y_ + tile_height_);
    num_prims     = psc_->vtbl->num_cluster_triangles(psc_, cluster);
    psout.rts[0]  = rt0_fmt != (uint8_t)pixfmt_none ? (uint8_t*)rt_cfg_->rts[0] + tile_buffer_pixel_offset_ * egl_pixfmt_size((egl_pixel_format)rt0_fmt) : 0;
    psout.rts[1]  = rt1_fmt != (uint8_t)pixfmt_none ? (uint8_t*)rt_cfg_->rts[1] + tile_buffer_pixel_offset_ * egl_pixfmt_size((egl_pixel_format)rt1_fmt) : 0;
    psout.rts[2]  = rt2_fmt != (uint8_t)pixfmt_none ? (uint8_t*)rt_cfg_->rts[2] + tile_buffer_pixel_offset_ * egl_pixfmt_size((egl_pixel_format)rt2_fmt) : 0;
    psout.rts[3]  = rt3_fmt != (uint8_t)pixfmt_none ? (uint8_t*)rt_cfg_->rts[3] + tile_buffer_pixel_offset_ * egl_pixfmt_size((egl_pixel_format)rt3_fmt) : 0;
    psout.px_offs = 0;
    psout.rt0_fmt = rt0_fmt;
    psout.rt1_fmt = rt1_fmt;
    psout.rt2_fmt = rt2_fmt;
    psout.rt3_fmt = rt3_fmt;
    psout.blend_rt0 = psc_->blend_rt0;
    psout.blend_rt1 = psc_->blend_rt1;
    psout.blend_rt2 = psc_->blend_rt2;
    psout.blend_rt3 = psc_->blend_rt3;
    res_->hiz_update = (uint8_t)(psc_->depth_write && psc_->hiz_update && psc_->depth_func != (uint8_t)rstate_depthfunc_never);
    depth_buf        = (uint8_t*)rt_cfg_->depth.data + tile_buffer_pixel_offset_ * egl_depth_format_pixel_size((egl_depth_format)depth_format);

    for (prim_idx = 0; prim_idx < num_prims; ++prim_idx) {
        uint8_t  vidx[3];
        int32_t  x0, y0, x1, y1, x2, y2;
        int32_t  signed_area, p00x, p00y;
        int32_t  brow_min_x, brow_min_y, brow_max_x, brow_max_y;
        int32_t  bx0, by0, bx1, by1, bw, bh;
        int32_t  wx, wy, wz, dwdx_x, dwdx_y, dwdx_z, dwdy_x, dwdy_y, dwdy_z;
        float    bc_scale;
        float    z0, z1, z2, v0w, v1w, v2w;
        int      is_front_facing;
        uint32_t px_offs_max, px_offs_end;
        const float* p0;
        const float* p1;
        const float* p2;

        psc_->vtbl->setup_primitive(psc_, cluster, prim_idx, vidx);
        p0 = (const float*)((const uint8_t*)ptv_buffer + (size_t)vidx[0] * ptv_size);
        p1 = (const float*)((const uint8_t*)ptv_buffer + (size_t)vidx[1] * ptv_size);
        p2 = (const float*)((const uint8_t*)ptv_buffer + (size_t)vidx[2] * ptv_size);

        x0 = (int32_t)((1.0f + p0[0]) * rt_cfg_->rt_coord_scale.x) - rasterizer_half_subpixel_offsx;
        y0 = (int32_t)((1.0f - p0[1]) * rt_cfg_->rt_coord_scale.y) - rasterizer_half_subpixel_offsy;
        x1 = (int32_t)((1.0f + p1[0]) * rt_cfg_->rt_coord_scale.x) - rasterizer_half_subpixel_offsx;
        y1 = (int32_t)((1.0f - p1[1]) * rt_cfg_->rt_coord_scale.y) - rasterizer_half_subpixel_offsy;
        x2 = (int32_t)((1.0f + p2[0]) * rt_cfg_->rt_coord_scale.x) - rasterizer_half_subpixel_offsx;
        y2 = (int32_t)((1.0f - p2[1]) * rt_cfg_->rt_coord_scale.y) - rasterizer_half_subpixel_offsy;

        // back-face culling
        signed_area = egl_cross2d_i32(x0, y0, x1, y1, x2, y2);
        if (tbfc_mode != (uint8_t)rstate_tbfc_none) {
            if (tbfc_mode == (uint8_t)rstate_tbfc_cw)
                signed_area = -signed_area;
            if (signed_area <= 0)
                continue;
        }
        is_front_facing = (tbfc_mode == (uint8_t)rstate_tbfc_ccw) ||
                          (tbfc_mode == (uint8_t)rstate_tbfc_none && signed_area > 0);

        // triangle bounding rectangle, clamped to the tile
        brow_min_x = egl_min_i32(x0, egl_min_i32(x1, x2));
        brow_max_x = egl_max_i32(x0, egl_max_i32(x1, x2));
        brow_min_y = egl_min_i32(y0, egl_min_i32(y1, y2));
        brow_max_y = egl_max_i32(y0, egl_max_i32(y1, y2));
        bx0        = (brow_min_x + rasterizer_subpixel_bitmask) >> rasterizer_subpixel_bits;
        bx1        = (brow_max_x >> rasterizer_subpixel_bits) + 1;
        by0        = (brow_min_y + rasterizer_subpixel_bitmask) >> rasterizer_subpixel_bits;
        by1        = (brow_max_y >> rasterizer_subpixel_bits) + 1;
        if (bx0 < (int32_t)tile_x_)
            bx0 = (int32_t)tile_x_;
        if (bx1 > (int32_t)tile_xe)
            bx1 = (int32_t)tile_xe;
        if (by0 < (int32_t)tile_y_)
            by0 = (int32_t)tile_y_;
        if (by1 > (int32_t)tile_ye)
            by1 = (int32_t)tile_ye;
        bw = bx1 - bx0;
        bh = by1 - by0;
        if (bw <= 0 || bh <= 0)
            continue;

        // setup triangle edge functions
        p00x = bx0 << rasterizer_subpixel_bits;
        p00y = by0 << rasterizer_subpixel_bits;
        wx   = egl_cross2d_i32(x1, y1, x2, y2, p00x, p00y);
        wy   = egl_cross2d_i32(x2, y2, x0, y0, p00x, p00y);
        wz   = egl_cross2d_i32(x0, y0, x1, y1, p00x, p00y);
        dwdx_x = y1 - y2;
        dwdx_y = y2 - y0;
        dwdx_z = y0 - y1;
        dwdy_x = x2 - x1;
        dwdy_y = x0 - x2;
        dwdy_z = x1 - x0;
        if (!is_front_facing) {
            wx = -wx;
            wy = -wy;
            wz = -wz;
            dwdx_x = -dwdx_x;
            dwdx_y = -dwdx_y;
            dwdx_z = -dwdx_z;
            dwdy_x = -dwdy_x;
            dwdy_y = -dwdy_y;
            dwdy_z = -dwdy_z;
        }
        if (dwdx_x < 0 || (!dwdx_x && dwdy_x > 0))
            --wx;
        if (dwdx_y < 0 || (!dwdx_y && dwdy_y > 0))
            --wy;
        if (dwdx_z < 0 || (!dwdx_z && dwdy_z > 0))
            --wz;
        wx >>= rasterizer_subpixel_bits;
        wy >>= rasterizer_subpixel_bits;
        wz >>= rasterizer_subpixel_bits;

        // track the tile update region (tile local coordinates)
        {
            int32_t lx0 = bx0 - (int32_t)tile_x_, ly0 = by0 - (int32_t)tile_y_;
            int32_t lx1 = bx1 - (int32_t)tile_x_, ly1 = by1 - (int32_t)tile_y_;
            if ((uint16_t)lx0 < res_->tile_min.x)
                res_->tile_min.x = (uint16_t)lx0;
            if ((uint16_t)ly0 < res_->tile_min.y)
                res_->tile_min.y = (uint16_t)ly0;
            if ((uint16_t)lx1 > res_->tile_end.x)
                res_->tile_end.x = (uint16_t)lx1;
            if ((uint16_t)ly1 > res_->tile_end.y)
                res_->tile_end.y = (uint16_t)ly1;
        }

        // depth interpolation setup
        bc_scale = 1.0f / (float)(wx + wy + wz);
        z0 = z1 = z2 = 0.0f;
        v0w = v1w = v2w = 0.0f;
        if (pos_type != (uint8_t)egl_ptvpos_vec2) {
            z0 = p0[2] * bc_scale;
            z1 = p1[2] * bc_scale;
            z2 = p2[2] * bc_scale;
            if (pos_type == (uint8_t)egl_ptvpos_vec4) {
                v0w = p0[3];
                v1w = p1[3];
                v2w = p2[3];
            }
        }

        // rasterize the triangle
        px_offs_max = (uint32_t)(bx0 - tile_x_) + (uint32_t)(by0 - tile_y_) * rt_cfg_->tile_pitch + (uint32_t)bw - 1u;
        px_offs_end = px_offs_max + (uint32_t)bh * rt_cfg_->tile_pitch;
        do {
            int32_t  row_wx = wx, row_wy = wy, row_wz = wz;
            uint32_t x_offs = (uint32_t)(-bw);

            // skip pixels until the triangle is hit
            while ((int32_t)((row_wx | row_wy | row_wz) & (int32_t)x_offs) <= 0) {
                row_wx += dwdx_x;
                row_wy += dwdx_y;
                row_wz += dwdx_z;
                ++x_offs;
            }
            x_offs = ~x_offs;

            // rasterize the scanline span
            while ((int32_t)(row_wx | row_wy | row_wz | (int32_t)x_offs) > 0) {
                uint32_t px_offs = px_offs_max - x_offs;
                int      shade   = 1;

                if (depth_has) {
                    float z = z0 * (float)row_wx + z1 * (float)row_wy + z2 * (float)row_wz;
                    if (depth_isf) {
                        float zb = ((const float*)depth_buf)[px_offs];
                        int   ok = egl_depth_test_f(depth_func, z, zb);
                        if (!ok)
                            shade = 0;
                        else if (write_depth)
                            ((float*)depth_buf)[px_offs] = z;
                    } else {
                        uint16_t zi = (uint16_t)(z * 65535.0f);
                        uint16_t zb = egl_depth_read_u16(depth_buf, px_offs, (egl_depth_format)dfmt);
                        int      ok = egl_depth_test_u16(depth_func, zi, zb);
                        if (!ok)
                            shade = 0;
                        else if (write_depth)
                            egl_depth_write_u16(depth_buf, px_offs, (egl_depth_format)dfmt, zi);
                    }
                }

                if (shade || no_px_test) {
                    egl_vec3f bc;
                    if (bci_mode == (uint8_t)rstate_bcimode_perspective && pos_type == (uint8_t)egl_ptvpos_vec4) {
                        float bx = (float)row_wx * v0w;
                        float by = (float)row_wy * v1w;
                        float bz = (float)row_wz * v2w;
                        float oo = 1.0f / (bx + by + bz);
                        bc.x     = bx * oo;
                        bc.y     = by * oo;
                        bc.z     = bz * oo;
                    } else {
                        bc.x = (float)(row_wx * bc_scale);
                        bc.y = (float)(row_wy * bc_scale);
                        bc.z = (float)(row_wz * bc_scale);
                    }
                    psout.px_offs = px_offs;
                    ps_fn(ps_state, &psout, pso_state_,
                          (const uint8_t*)ptv_buffer + (size_t)vidx[0] * ptv_size,
                          (const uint8_t*)ptv_buffer + (size_t)vidx[1] * ptv_size,
                          (const uint8_t*)ptv_buffer + (size_t)vidx[2] * ptv_size,
                          bc, prim_idx);
                }

                row_wx += dwdx_x;
                row_wy += dwdx_y;
                row_wz += dwdx_z;
                --x_offs;
            }

            // next scanline
            wx += dwdy_x;
            wy += dwdy_y;
            wz += dwdy_z;
            px_offs_max += rt_cfg_->tile_pitch;
        } while (px_offs_max < px_offs_end);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// rasterize_tile
//============================================================================
void egl_rasterizer_rasterize_tile(egl_rasterizer* r_, const egl_render_target_cfg* rt_cfg_, egl_rasterizer_tile* tile_)
{
    uint8_t  tx = tile_->x, ty = tile_->y;
    uint16_t tile_x          = (uint16_t)(tx << egl_rasterizer_tiling_tile_width_shift(&r_->m_tiling));
    uint16_t tile_y          = (uint16_t)(ty << egl_rasterizer_tiling_tile_height_shift(&r_->m_tiling));
    uint16_t tile_hiz_x      = tile_x / rasterizer_hiz_tile_width;
    uint16_t tile_hiz_y      = tile_y / rasterizer_hiz_tile_width;
    uint16_t tile_width      = egl_min_u16((uint16_t)(egl_rasterizer_tiling_rt_width(&r_->m_tiling) - tile_x), egl_rasterizer_tiling_tile_width(&r_->m_tiling));
    uint16_t tile_height     = egl_min_u16((uint16_t)(egl_rasterizer_tiling_rt_height(&r_->m_tiling) - tile_y), egl_rasterizer_tiling_tile_height(&r_->m_tiling));
    unsigned num_tile_pixels = (unsigned)egl_rasterizer_tiling_tile_width(&r_->m_tiling) * egl_rasterizer_tiling_tile_height(&r_->m_tiling);
    egl_rasterizer_global_cluster_index_t num_tile_clusters = tile_->num_clusters;
    egl_rasterizer_cluster_strip_index_t  cstrip_idx        = tile_->cluster_strip_first;
    egl_rasterizer_dispatch_index_t       cur_dispatch_idx  = (egl_rasterizer_dispatch_index_t)-1;
    egl_rasterizer_result                 res;
    egl_vec2u16                           tile_min, tile_end;
    int                                   hiz_test = 0;
    egl_hiz_mode                          current_hiz_mode = (r_->m_clear_depth == (uint8_t)cleardepth_max) ? hizmode_max : hizmode_min;
    const egl_psc*                        psc              = 0;
    EGL_ALIGN(8) uint8_t                  pso_state_buf[256];

    EGL_ASSERT(r_->m_cfg.max_pso_state_size <= sizeof(pso_state_buf));
    res.tile_min.x = tile_width;
    res.tile_min.y = tile_height;
    res.tile_end.x = 0;
    res.tile_end.y = 0;
    res.hiz_update = 0;
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    res.max_pso_state_size  = 0;
    res.max_ptv_buffer_size = 0;
#endif
    tile_min.x = tile_width;
    tile_min.y = tile_height;
    tile_end.x = 0;
    tile_end.y = 0;

    while (num_tile_clusters) {
        const egl_rasterizer_tile_cluster_strip* cstrip   = egl_rasterizer_tiling_cluster_strip(&r_->m_tiling, cstrip_idx);
        uint8_t                                  num_strip_clusters = (uint8_t)egl_min_u16(num_tile_clusters, (uint16_t)(r_->m_tiling.m_cfg.cluster_strip_cluster_mask + 1));
        const egl_rasterizer_global_cluster_index_t* gci     = cstrip->global_cluster_idx;
        const egl_rasterizer_global_cluster_index_t* gci_end = gci + num_strip_clusters;
        num_tile_clusters -= num_strip_clusters;
        do {
            const egl_rasterizer_cluster* cluster = egl_rasterizer_tiling_cluster(&r_->m_tiling, *gci);

            // check for a dispatch change
            if (cur_dispatch_idx != cluster->dispatch_idx) {
                psc = r_->m_cfg.dispatches[cluster->dispatch_idx].psc;
                psc->vtbl->get_pso_state(psc, pso_state_buf);

#if EGL_BUILDOP_RASTERIZER_HIZ == 1
                if (r_->m_cfg.depth.hiz_data) {
                    egl_hiz_mode dispatch_hiz_mode;
                    tile_min.x = egl_min_u16(tile_min.x, res.tile_min.x);
                    tile_min.y = egl_min_u16(tile_min.y, res.tile_min.y);
                    tile_end.x = egl_max_u16(tile_end.x, res.tile_end.x);
                    tile_end.y = egl_max_u16(tile_end.y, res.tile_end.y);

                    dispatch_hiz_mode = (egl_hiz_mode)egl_psc_hiz_mode(psc);
                    hiz_test          = cur_dispatch_idx != (egl_rasterizer_dispatch_index_t)-1 && dispatch_hiz_mode != hizmode_none;
                    if (dispatch_hiz_mode != current_hiz_mode && dispatch_hiz_mode != hizmode_none && dispatch_hiz_mode != hizmode_any) {
                        current_hiz_mode = dispatch_hiz_mode;
                        res.hiz_update   = 1;
                        res.tile_min.x   = 0;
                        res.tile_min.y   = 0;
                        res.tile_end.x   = tile_width;
                        res.tile_end.y   = tile_height;
                    }
                    if (dispatch_hiz_mode != hizmode_none && res.hiz_update && res.tile_end.x && res.tile_end.y) {
                        egl_rasterizer_update_hiz(r_, &res, current_hiz_mode, 0);
                        res.tile_min.x = tile_width;
                        res.tile_min.y = tile_height;
                        res.tile_end.x = 0;
                        res.tile_end.y = 0;
                    }
                }
#endif
                cur_dispatch_idx = cluster->dispatch_idx;
            }

#if EGL_BUILDOP_RASTERIZER_HIZ == 1
            // cluster occlusion test against hi-z
            if (hiz_test) {
                uint16_t        hiz_test_x      = (uint16_t)egl_max_i32(0, (int32_t)cluster->hiz_x - (int32_t)tile_hiz_x);
                uint16_t        hiz_test_y      = (uint16_t)egl_max_i32(0, (int32_t)cluster->hiz_y - (int32_t)tile_hiz_y);
                uint16_t        hiz_test_width  = (uint16_t)egl_min_i32((int32_t)(egl_rasterizer_tiling_tile_width(&r_->m_tiling) / rasterizer_hiz_tile_width) - (int32_t)hiz_test_x,
                                                                  (int32_t)cluster->hiz_x + cluster->hiz_width - (int32_t)tile_hiz_x - (int32_t)hiz_test_x);
                uint16_t        hiz_test_height = (uint16_t)egl_min_i32((int32_t)(egl_rasterizer_tiling_tile_height(&r_->m_tiling) / rasterizer_hiz_tile_width) - (int32_t)hiz_test_y,
                                                                  (int32_t)cluster->hiz_y + cluster->hiz_height - (int32_t)tile_hiz_y - (int32_t)hiz_test_y);
                uint16_t        hiz_pitch       = (uint16_t)(egl_rasterizer_tiling_tile_width(&r_->m_tiling) / rasterizer_hiz_tile_width);
                uint16_t        hiz_scan_pitch  = (uint16_t)(hiz_pitch - hiz_test_width);
                unsigned        hiz_tile_offset = (num_tile_pixels / rasterizer_hiz_tile_pixels) * 0;
                const uint16_t* hiz_buf         = r_->m_cfg.depth.hiz_data + hiz_tile_offset + hiz_test_x + hiz_test_y * hiz_pitch;
                const uint16_t* hiz_buf_end     = hiz_buf + hiz_test_height * hiz_pitch;
                if (!hiz_test_width || !hiz_test_height)
                    continue;
                if (current_hiz_mode == hizmode_max) {
                    uint16_t max_hiz = 0;
                    do {
                        const uint16_t* hiz_scan_end = hiz_buf + hiz_test_width;
                        do {
                            max_hiz = egl_max_u16(max_hiz, *hiz_buf);
                        } while (++hiz_buf < hiz_scan_end);
                        hiz_buf += hiz_scan_pitch;
                    } while (hiz_buf < hiz_buf_end);
                    if (max_hiz < cluster->hiz_minz)
                        continue;
                } else {
                    uint16_t min_hiz = 0;
                    do {
                        const uint16_t* hiz_scan_end = hiz_buf + hiz_test_width;
                        do {
                            min_hiz = egl_min_u16(min_hiz, *hiz_buf);
                        } while (++hiz_buf < hiz_scan_end);
                        hiz_buf += hiz_scan_pitch;
                    } while (hiz_buf < hiz_buf_end);
                    if (min_hiz > cluster->hiz_maxz)
                        continue;
                }
            }
#endif

            // rasterize the cluster for this tile
            egl_rasterizer_rasterize_cluster(r_, psc, &res, rt_cfg_,
                                             tile_x, tile_y, tile_width, tile_height,
                                             (size_t)num_tile_pixels * 0, pso_state_buf, 0,
                                             cluster->local_cluster_idx, *gci);
        } while (++gci < gci_end);
        cstrip_idx = cstrip->next;
    }

    res.tile_min.x = egl_min_u16(res.tile_min.x, tile_min.x);
    res.tile_min.y = egl_min_u16(res.tile_min.y, tile_min.y);
    res.tile_end.x = egl_max_u16(res.tile_end.x, tile_end.x);
    res.tile_end.y = egl_max_u16(res.tile_end.y, tile_end.y);
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    r_->m_stats.max_pso_state_size  = egl_max_size(res.max_pso_state_size, r_->m_stats.max_pso_state_size);
    r_->m_stats.tmp_ptv_buffer_size = egl_max_size(res.max_ptv_buffer_size, r_->m_stats.tmp_ptv_buffer_size);
#endif

    // calculate the tile update region and submit the tile
    {
        egl_vec2u16 update_region_min, update_region_end;
        update_region_min.x = egl_min_u16(res.tile_min.x, tile_->tile_min.x);
        update_region_min.y = egl_min_u16(res.tile_min.y, tile_->tile_min.y);
        update_region_end.x = egl_max_u16(res.tile_end.x, tile_->tile_end.x);
        update_region_end.y = egl_max_u16(res.tile_end.y, tile_->tile_end.y);
        tile_->tile_min.x   = (uint8_t)res.tile_min.x;
        tile_->tile_min.y   = (uint8_t)res.tile_min.y;
        tile_->tile_end.x   = (uint8_t)res.tile_end.x;
        tile_->tile_end.y   = (uint8_t)res.tile_end.y;
        if (update_region_end.x && update_region_end.y) {
            uint8_t clear_subtile;
            r_->m_callback->submit_tile(r_->m_callback->user, tx, ty, update_region_min, update_region_end, 0);
            clear_subtile = (uint8_t)(res.tile_min.x || res.tile_end.x < tile_width || res.tile_min.y || res.tile_end.y < tile_height);
            if (!res.tile_end.x || !res.tile_end.y)
                return;

            // clear depth
            {
                unsigned tile_buffer_pixel_offset = 0;
                switch (r_->m_cfg.depth.format) {
                    case depthfmt_none: break;

                    case depthfmt_uint8: {
                        uint8_t  clear_value = r_->m_clear_depth == (uint8_t)cleardepth_max ? 0xff : 0x00;
                        uint8_t* depth_buf   = (uint8_t*)r_->m_cfg.depth.data + tile_buffer_pixel_offset;
                        if (clear_subtile) {
                            size_t   line_size = (size_t)(res.tile_end.x - res.tile_min.x);
                            size_t   pitch     = egl_rasterizer_tiling_tile_width(&r_->m_tiling);
                            uint8_t* p         = depth_buf + res.tile_min.x + res.tile_min.y * pitch;
                            uint8_t* p_end     = p + pitch * (res.tile_end.y - res.tile_min.y);
                            do {
                                egl_mem_set(p, clear_value, line_size);
                                p += pitch;
                            } while (p < p_end);
                        } else {
                            egl_mem_set(depth_buf, clear_value, num_tile_pixels);
                        }
                    } break;

                    case depthfmt_uint16: {
                        uint16_t* depth_buf   = (uint16_t*)r_->m_cfg.depth.data + tile_buffer_pixel_offset;
                        uint8_t   clear_value = r_->m_clear_depth == (uint8_t)cleardepth_max ? 0xff : 0x00;
                        if (clear_subtile) {
                            size_t    line_size = (size_t)(res.tile_end.x - res.tile_min.x) * sizeof(uint16_t);
                            size_t    pitch     = egl_rasterizer_tiling_tile_width(&r_->m_tiling);
                            uint16_t* p         = depth_buf + res.tile_min.x + res.tile_min.y * pitch;
                            uint16_t* p_end     = p + pitch * (res.tile_end.y - res.tile_min.y);
                            do {
                                egl_mem_set(p, clear_value, line_size);
                                p += pitch;
                            } while (p < p_end);
                        } else {
                            egl_mem_set(depth_buf, clear_value, (size_t)num_tile_pixels * sizeof(uint16_t));
                        }
                    } break;

                    case depthfmt_float32: {
                        float* depth_buf = (float*)r_->m_cfg.depth.data + tile_buffer_pixel_offset;
                        if (clear_subtile) {
                            size_t pitch = egl_rasterizer_tiling_tile_width(&r_->m_tiling);
                            float* p     = depth_buf + res.tile_min.x + res.tile_min.y * pitch;
                            float* p_end = p + pitch * (res.tile_end.y - res.tile_min.y);
                            size_t width = res.tile_end.x - res.tile_min.x;
                            if (r_->m_clear_depth == (uint8_t)cleardepth_max) {
                                do {
                                    float* scan_end = p + width;
                                    do {
                                        *p = 1.0f;
                                    } while (++p < scan_end);
                                    p += pitch - width;
                                } while (p < p_end);
                            } else {
                                do {
                                    egl_mem_zero(p, width * sizeof(float));
                                    p += pitch;
                                } while (p < p_end);
                            }
                        } else {
                            if (r_->m_clear_depth == (uint8_t)cleardepth_max) {
                                float* p     = depth_buf;
                                float* p_end = p + num_tile_pixels;
                                do {
                                    *p = 1.0f;
                                } while (++p < p_end);
                            } else {
                                egl_mem_zero(depth_buf, (size_t)num_tile_pixels * sizeof(float));
                            }
                        }
                    } break;

                    default: EGL_ERROR("Unsupported depth format.\r\n");
                }
            }

            // clear hi-z
            if (r_->m_cfg.depth.hiz_data)
                egl_mem_set(r_->m_cfg.depth.hiz_data, (r_->m_clear_depth == (uint8_t)cleardepth_max) ? 0xff : 0x00,
                            (size_t)num_tile_pixels / (rasterizer_hiz_tile_width * rasterizer_hiz_tile_width) * sizeof(uint16_t));

            // clear render targets
            {
                uint8_t rt_idx;
                for (rt_idx = 0; rt_idx < rasterizer_max_rts; ++rt_idx) {
                    uint8_t px_size = r_->m_cfg.rt_pixel_sizes[rt_idx];
                    if (!px_size)
                        continue;
                    {
                        size_t   rt_pitch = (size_t)px_size * egl_rasterizer_tiling_tile_width(&r_->m_tiling);
                        uint8_t* base     = (uint8_t*)r_->m_cfg.rts[rt_idx];
                        if (clear_subtile) {
                            size_t   line_size = (size_t)px_size * (res.tile_end.x - res.tile_min.x);
                            uint8_t* p         = base + (size_t)px_size * (res.tile_min.x + res.tile_min.y * egl_rasterizer_tiling_tile_width(&r_->m_tiling));
                            uint8_t* p_end     = p + rt_pitch * (res.tile_end.y - res.tile_min.y);
                            do {
                                egl_mem_zero(p, line_size);
                                p += rt_pitch;
                            } while (p < p_end);
                        } else {
                            egl_mem_zero(base, rt_pitch * egl_rasterizer_tiling_tile_height(&r_->m_tiling));
                        }
                    }
                }
            }
        }
    }
}
//----------------------------------------------------------------------------

//============================================================================
// stats
//============================================================================
void egl_rasterizer_reset_stats(egl_rasterizer* r_)
{
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    egl_rasterizer_stats_reset(&r_->m_stats);
#else
    (void)r_;
#endif
}
//----

void egl_rasterizer_log_stats(const egl_rasterizer* r_)
{
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    egl_rasterizer_stats_log(&r_->m_stats);
#else
    (void)r_;
#endif
}
//----

egl_rasterizer_stats egl_rasterizer_get_stats(const egl_rasterizer* r_)
{
#if EGL_BUILDOP_RASTERIZER_STATS == 1
    return r_->m_stats;
#else
    egl_rasterizer_stats s;
    (void)r_;
    egl_rasterizer_stats_reset(&s);
    return s;
#endif
}
//----------------------------------------------------------------------------
