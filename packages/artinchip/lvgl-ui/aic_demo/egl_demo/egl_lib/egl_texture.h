//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// PTX textures and 2d samplers.
//
// The C++ original makes the source format, filter and address mode template
// parameters of sampler2d<>. In C they are runtime members of egl_sampler2d,
// which also means a single sampler can be used for any format.
//
// The sampling itself is done with 16.16 fixed point arithmetic (no float
// rounding of texture coordinates), and the bilinear filter blends the texels
// with 7-bit integer weights, matching the original integer blend.
//============================================================================

#ifndef EGL_TEXTURE_H
#define EGL_TEXTURE_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_pixel.h"

//============================================================================
// enums
//============================================================================
#define EGL_PTX_FILE_VER 0x1100
#define EGL_P3G_FILE_VER 0x1000

typedef enum egl_tex_type {
    textype_none = 0x00,
    textype_2d = 0x01,
    textype_3d = 0x02,
    textype_cube = 0x03,
    textype_array2d = 0x04
} egl_tex_type;

typedef enum egl_tex_layout {
    texlayout_linear = 0x00
} egl_tex_layout;

typedef enum egl_tex_filter {
    texfilter_point = 0x00,
    texfilter_linear = 0x01
} egl_tex_filter;

typedef enum egl_tex_address {
    texaddr_wrap = 0x00,
    texaddr_clamp = 0x01
} egl_tex_address;

//============================================================================
// PTX header & texture
//============================================================================
typedef struct egl_ptx_header {
    char     file_sig[4];
    uint16_t file_ver;
    uint16_t flags;
    uint32_t fsize;
    uint8_t  type;
    uint8_t  format;
    uint8_t  layout;
    uint8_t  num_lods;
    uint16_t width;
    uint16_t height;
    uint16_t depth;
    uint16_t reserved[5];
    uint8_t  data[1];
} egl_ptx_header;

typedef struct egl_texture {
    const egl_ptx_header* m_header;
} egl_texture;

int  egl_texture_init(egl_texture* t_, const void* ptx_file_);
EGL_INLINE uint8_t egl_texture_is_valid(const egl_texture* t_) { return t_->m_header != 0; }
EGL_INLINE egl_tex_type egl_texture_type(const egl_texture* t_) { return (egl_tex_type)t_->m_header->type; }
EGL_INLINE egl_pixel_format egl_texture_format(const egl_texture* t_) { return (egl_pixel_format)t_->m_header->format; }
EGL_INLINE egl_tex_layout egl_texture_layout(const egl_texture* t_) { return (egl_tex_layout)t_->m_header->layout; }
EGL_INLINE uint8_t egl_texture_num_lods(const egl_texture* t_) { return t_->m_header->num_lods; }
EGL_INLINE uint16_t egl_texture_width(const egl_texture* t_) { return t_->m_header->width; }
EGL_INLINE uint16_t egl_texture_height(const egl_texture* t_) { return t_->m_header->height; }
EGL_INLINE uint16_t egl_texture_depth(const egl_texture* t_) { return t_->m_header->depth; }
EGL_INLINE const void* egl_texture_data(const egl_texture* t_) { return t_->m_header->data; }

//============================================================================
// sampler2d
//============================================================================
typedef struct egl_sampler2d {
    egl_pixel_format src_fmt;
    uint8_t          filter;   // egl_tex_filter
    uint8_t          addr;     // egl_tex_address
    uint8_t          src_size; // bytes per texel
} egl_sampler2d;

void egl_sampler2d_init(egl_sampler2d* s_, egl_pixel_format src_fmt_, egl_tex_filter filter_, egl_tex_address addr_);

// sample into a raw pixel of dst_fmt_
void egl_sampler2d_sample_px(const egl_sampler2d* s_, void* dst_px_, egl_pixel_format dst_fmt_, const egl_texture* tex_, egl_vec2f uv_);

// sample into a float color (alpha is 0 when the texture format has no alpha,
// matching sampler2d::sample(color_rgbaf&) of the original)
void egl_sampler2d_sample_rgbaf(const egl_sampler2d* s_, egl_color_rgbaf* c_, const egl_texture* tex_, egl_vec2f uv_);
//----------------------------------------------------------------------------

#endif  // EGL_TEXTURE_H
