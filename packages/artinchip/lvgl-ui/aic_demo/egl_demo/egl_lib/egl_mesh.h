//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// P3G meshes (meshlet based geometry) and the P3G mesh PSO shader category.
//============================================================================

#ifndef EGL_MESH_H
#define EGL_MESH_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer.h"
#include "egl_math.h"

#define EGL_P3G_FILE_VER 0x1000

// p3g flags
enum {
    p3gflag_32bit_vidx = 0x0001,
    p3gflag_tristrips  = 0x0002,
    p3gflag_bvols      = 0x0004,
    p3gflag_vcones     = 0x0008
};

//============================================================================
// p3g structures
//============================================================================
typedef struct egl_p3g_sphere3f {
    egl_vec3f pos;
    float     rad;
} egl_p3g_sphere3f;

typedef struct egl_p3g_cone3f {
    egl_vec3f dir;
    float     dot;
} egl_p3g_cone3f;

typedef struct egl_p3g_mesh_segment {
    uint32_t material_id;
    uint16_t mlet_start_idx;
    uint16_t num_mlets;
    int16_t  qbvol_pos[3];
    uint16_t qbvol_rad;
} egl_p3g_mesh_segment;

typedef struct egl_p3g_meshlet {
    uint32_t vidx_offs : 24;
    uint32_t num_vtx : 8;
    uint32_t tidx_offs : 24;
    uint32_t num_tris : 8;
    int8_t   qbvol_pos[3];
    uint8_t  qbvol_rad;
    int8_t   qvcone_dir[3];
    int8_t   qvcone_dot;
} egl_p3g_meshlet;

typedef struct egl_p3g_header {
    char               file_sig[4];
    uint16_t           file_ver;
    uint16_t           flags;
    uint32_t           fsize;
    uint16_t           num_mlets;
    uint8_t            num_segs;
    uint8_t            vfmt_id;
    uint32_t           vbuf_offs;
    uint32_t           vbuf_size;
    egl_p3g_sphere3f   mesh_bvol;
    egl_p3g_mesh_segment segs[1];
} egl_p3g_header;

//============================================================================
// p3g_mesh
//============================================================================
typedef struct egl_p3g_mesh {
    const egl_p3g_header* m_header;
    const uint8_t*        m_meshlets;
    uint8_t               m_meshlet_size;
} egl_p3g_mesh;

int  egl_p3g_mesh_init(egl_p3g_mesh* m_, const void* p3g_file_);
EGL_INLINE uint8_t egl_p3g_mesh_is_valid(const egl_p3g_mesh* m_) { return m_->m_header != 0; }
EGL_INLINE egl_p3g_sphere3f egl_p3g_mesh_bvol(const egl_p3g_mesh* m_) { return m_->m_header->mesh_bvol; }
EGL_INLINE uint8_t egl_p3g_mesh_use_32bit_vidx(const egl_p3g_mesh* m_) { return (uint8_t)((m_->m_header->flags & p3gflag_32bit_vidx) != 0); }
EGL_INLINE uint8_t egl_p3g_mesh_use_tristrips(const egl_p3g_mesh* m_) { return (uint8_t)((m_->m_header->flags & p3gflag_tristrips) != 0); }
EGL_INLINE uint8_t egl_p3g_mesh_use_meshlet_bvols(const egl_p3g_mesh* m_) { return (uint8_t)((m_->m_header->flags & p3gflag_bvols) != 0); }
EGL_INLINE uint8_t egl_p3g_mesh_use_meshlet_vcones(const egl_p3g_mesh* m_) { return (uint8_t)((m_->m_header->flags & p3gflag_vcones) != 0); }
EGL_INLINE uint8_t egl_p3g_mesh_vertex_format_id(const egl_p3g_mesh* m_) { return m_->m_header->vfmt_id; }
EGL_INLINE const void* egl_p3g_mesh_vertex_buffer(const egl_p3g_mesh* m_) { return ((const uint8_t*)m_->m_header) + m_->m_header->vbuf_offs; }
EGL_INLINE uint8_t egl_p3g_mesh_num_segments(const egl_p3g_mesh* m_) { return m_->m_header->num_segs; }
EGL_INLINE const egl_p3g_mesh_segment* egl_p3g_mesh_get_segment(const egl_p3g_mesh* m_, uint16_t seg_idx_)
{
    EGL_ASSERT_PEDANTIC(seg_idx_ < m_->m_header->num_segs);
    return &m_->m_header->segs[seg_idx_];
}
EGL_INLINE uint8_t egl_p3g_meshlet_num_vertices(const egl_p3g_meshlet* l_) { return (uint8_t)l_->num_vtx; }
EGL_INLINE uint8_t egl_p3g_meshlet_num_triangles(const egl_p3g_meshlet* l_) { return (uint8_t)l_->num_tris; }

egl_p3g_sphere3f egl_p3g_mesh_segment_bvol(const egl_p3g_mesh* m_, const egl_p3g_mesh_segment* seg_);
const egl_p3g_meshlet* egl_p3g_mesh_meshlet(const egl_p3g_mesh* m_, const egl_p3g_mesh_segment* seg_, uint16_t mlet_idx_);
egl_p3g_sphere3f egl_p3g_mesh_meshlet_bvol(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_, const egl_p3g_sphere3f* seg_bsphere_);
egl_p3g_cone3f egl_p3g_mesh_meshlet_vcone(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_);
const uint16_t* egl_p3g_mesh_meshlet_vidx16(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_);
const uint32_t* egl_p3g_mesh_meshlet_vidx32(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_);
const uint8_t* egl_p3g_mesh_meshlet_tidx(const egl_p3g_mesh* m_, const egl_p3g_meshlet* l_);

//============================================================================
// psc_p3g_mesh
//============================================================================
typedef struct egl_psc_p3g_mesh_pso_state {
    egl_tform3f obj_to_view;
    egl_mat44f  obj_to_proj;
    egl_vec3f   cam_opos;
    float       meshlet_bvol_scale;
} egl_psc_p3g_mesh_pso_state;

typedef struct egl_psc_p3g_mesh {
    egl_psc                      psc;  // must be the first member
    const egl_p3g_mesh*          mesh;
    const egl_p3g_mesh_segment*  seg;
    const egl_cameraf*           camera;
    egl_tform3f                  obj_to_world;
} egl_psc_p3g_mesh;

void egl_psc_p3g_mesh_init(egl_psc_p3g_mesh* pso_, egl_vs_fn vs_fn_, egl_ps_fn ps_fn_);
void egl_psc_p3g_mesh_set_geometry(egl_psc_p3g_mesh* pso_, const egl_p3g_mesh* m_, uint16_t seg_idx_);
void egl_psc_p3g_mesh_set_transform(egl_psc_p3g_mesh* pso_, const egl_cameraf* cam_, const egl_tform3f* object_to_world_);
//----------------------------------------------------------------------------

#endif  // EGL_MESH_H
