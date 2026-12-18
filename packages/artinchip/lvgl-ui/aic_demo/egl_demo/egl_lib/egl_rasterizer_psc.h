//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Pipeline state objects (PSO) and the PSC (PSO shader category) interface.
//
// The C++ original expresses PSCs with templates:
//     psc_p3g_mesh<rstate, vertex_fmt, vs, ps>
// The C port replaces this with
//   * egl_psc        : the render state + a small vtable + shader state blobs
//   * egl_psc_p3g_mesh / egl_psc_geometry_cluster : concrete PSCs
//   * egl_vs_fn / egl_ps_fn : plain C function pointers for the shaders
//
// The shader state is copied *by value* into the PSC (exactly like the C++
// templates store the VShader/PShader members by value), so a PSO can be
// modified and re-dispatched while an earlier dispatch keeps rendering with the
// state it had at dispatch time. Pointers inside the PSC are stored as byte
// offsets, which makes the whole PSC trivially memcpy-able into the PSO store.
//============================================================================

#ifndef EGL_RASTERIZER_PSC_H
#define EGL_RASTERIZER_PSC_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_rasterizer_config.h"
#include "egl_rasterizer_target.h"
#include "egl_rasterizer_tiling.h"
#include "egl_math.h"
#include "egl_vertex.h"

//----------------------------------------------------------------------------
// compile time sizes of the per-PSC shader state blobs. Increase them if your
// vertex/pixel shader state structs are larger than this (an assert in
// egl_psc_set_shaders() catches it).
//----------------------------------------------------------------------------
#ifndef EGL_PSC_VS_STATE_SIZE
#define EGL_PSC_VS_STATE_SIZE 32
#endif
#ifndef EGL_PSC_PS_STATE_SIZE
#define EGL_PSC_PS_STATE_SIZE 96
#endif

//============================================================================
// render state enums
//============================================================================
// triangle back-face culling mode
typedef enum egl_rstate_tbfc_mode {
    rstate_tbfc_none,  // no triangle culling
    rstate_tbfc_cw,    // cull clockwise winding triangles
    rstate_tbfc_ccw    // cull counter-clockwise winding triangles
} egl_rstate_tbfc_mode;

// triangle barycentric coordinate interpolation mode
typedef enum egl_rstate_bci_mode {
    rstate_bcimode_noperspective,  // no perspective-correct interpolation (fastest)
    rstate_bcimode_perspective     // perspective correct interpolation
} egl_rstate_bci_mode;

// hi-z test modes (internal)
typedef enum egl_hiz_mode {
    hizmode_none,
    hizmode_max,
    hizmode_min,
    hizmode_any
} egl_hiz_mode;

//============================================================================
// shader function types
//============================================================================
// vertex shader: writes one post-transform vertex to out_ptv_
typedef void (*egl_vs_fn)(const void* vs_state_, void* out_ptv_, const void* pso_state_,
                          const egl_vtx_tstate* tstate_, const void* vin_, uint8_t vidx_);
// pixel shader: shades one pixel and exports the result to out_
typedef void (*egl_ps_fn)(const void* ps_state_, egl_psout* out_, const void* pso_state_,
                          const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_);

//============================================================================
// egl_psc_vtbl
//============================================================================
typedef struct egl_psc egl_psc;

typedef struct egl_psc_vtbl {
    uint16_t (*num_clusters)(const egl_psc* psc_);
    const void* (*cluster)(const egl_psc* psc_, egl_rasterizer_local_cluster_index_t idx_);
    uint8_t (*num_cluster_vertices)(const egl_psc* psc_, const void* cluster_);
    uint8_t (*num_cluster_triangles)(const egl_psc* psc_, const void* cluster_);
    void (*get_pso_state)(const egl_psc* psc_, void* state_);
    void (*bin_cluster)(const egl_psc* psc_, egl_rasterizer_tiling* tiling_, const void* state_,
                        egl_rasterizer_dispatch_index_t dispatch_idx_, egl_rasterizer_local_cluster_index_t cluster_idx_);
    void (*tform_cluster)(const egl_psc* psc_, void* ptvs_, const void* state_, const void* cluster_);
    void (*setup_primitive)(const egl_psc* psc_, const void* cluster_, uint8_t prim_idx_, uint8_t vidx_[3]);
    void (*shade_pixel)(const egl_psc* psc_, egl_psout* out_, const void* state_,
                        const void* v0_, const void* v1_, const void* v2_, egl_vec3f bc_, uint8_t prim_idx_);
} egl_psc_vtbl;

//============================================================================
// egl_psc (render state + shader state)
//============================================================================
// ptv_pos_type values
enum { egl_ptvpos_vec2 = 0, egl_ptvpos_vec3 = 1, egl_ptvpos_vec4 = 2 };

struct egl_psc {
    const egl_psc_vtbl* vtbl;
    uint16_t total_size;      // sizeof the concrete PSC (copied to the PSO store)
    uint16_t vin_size;        // sizeof the vertex input struct
    uint16_t ptv_size;        // sizeof the post-transform vertex struct
    uint16_t pso_state_size;  // sizeof the pso state struct
    uint16_t vs_state_offs;   // offset from this struct to the VS state (0=none)
    uint16_t ps_state_offs;   // offset from this struct to the PS state (0=none)
    // render targets
    uint8_t rt0_fmt, rt1_fmt, rt2_fmt, rt3_fmt;
    uint8_t blend_rt0, blend_rt1, blend_rt2, blend_rt3;
    // depth / culling / interpolation
    uint8_t depth_format;
    uint8_t depth_func;
    uint8_t depth_write;
    uint8_t hiz_test;
    uint8_t hiz_update;
    uint8_t tbfc_mode;
    uint8_t bci_mode;
    uint8_t vertex_cache;
    uint8_t debug_disable_pixel_depth_test;
    uint8_t ptv_pos_type;
    // shaders
    egl_vs_fn vs_fn;
    egl_ps_fn ps_fn;
    /* the shader states are only accessed through memcpy/byte casts, so 4-byte
       alignment is enough and keeps the PSC copyable into a uint32_t[] PSO
       store at any 4-byte aligned offset */
    EGL_ALIGN(4) uint8_t vs_blob[EGL_PSC_VS_STATE_SIZE];
    EGL_ALIGN(4) uint8_t ps_blob[EGL_PSC_PS_STATE_SIZE];
};

// initialise the render state with the rasterizer_psc_base defaults
void egl_psc_init(egl_psc* psc_, const egl_psc_vtbl* vtbl_, uint16_t total_size_,
                  egl_vs_fn vs_fn_, egl_ps_fn ps_fn_);

// describe the vertex input / post-transform vertex formats used by the PSC
void egl_psc_set_vertex_info(egl_psc* psc_, uint16_t vin_size_, uint16_t ptv_size_, uint8_t ptv_pos_type_);

// copy the shader state structs into the PSC (by value semantics)
void egl_psc_set_shaders(egl_psc* psc_, const void* vs_state_, size_t vs_size_,
                         const void* ps_state_, size_t ps_size_);

EGL_INLINE void* egl_psc_vs_state(const egl_psc* psc_)
{
    return psc_->vs_state_offs ? (void*)((uint8_t*)psc_ + psc_->vs_state_offs) : 0;
}
EGL_INLINE void* egl_psc_ps_state(const egl_psc* psc_)
{
    return psc_->ps_state_offs ? (void*)((uint8_t*)psc_ + psc_->ps_state_offs) : 0;
}

// hi-z test mode implied by the render state
uint8_t egl_psc_hiz_mode(const egl_psc* psc_);

// apply the NDC transform (perspective divide) to the transformed cluster
// vertices; pos_type_ is one of egl_ptvpos_vec2/3/4
void egl_ndc_transform(void* ptvs_, uint16_t ptv_size_, uint8_t pos_type_, uint8_t num_vertices_);

//============================================================================
// egl_psc_geometry_cluster
//============================================================================
// PSC for a single cluster of vertices + triangle indices, provided directly by
// the application (psc_geometry_cluster in the C++ original).
typedef struct egl_psc_geometry_cluster_pso_state {
    uint8_t dummy;
} egl_psc_geometry_cluster_pso_state;

typedef struct egl_psc_geometry_cluster {
    egl_psc psc;  // must be the first member
    const void*    vertices;
    const uint8_t* tri_indices;
    uint8_t        num_vertices;
    uint8_t        num_triangles;
    egl_mat44f     object_to_proj;
} egl_psc_geometry_cluster;

void egl_psc_geometry_cluster_init(egl_psc_geometry_cluster* pso_, egl_vs_fn vs_fn_, egl_ps_fn ps_fn_);
void egl_psc_geometry_cluster_set_geometry(egl_psc_geometry_cluster* pso_, const void* vertices_, uint8_t num_vertices_,
                                           const uint8_t* tri_indices_, uint8_t num_triangles_);
void egl_psc_geometry_cluster_set_transform(egl_psc_geometry_cluster* pso_, const egl_cameraf* cam_, const egl_tform3f* object_to_world_);
//----------------------------------------------------------------------------

#endif  // EGL_RASTERIZER_PSC_H
