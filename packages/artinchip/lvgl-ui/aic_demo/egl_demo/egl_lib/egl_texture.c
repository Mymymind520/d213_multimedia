//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_texture.h"
//----------------------------------------------------------------------------

EGL_STATIC_ASSERT(offsetof(egl_ptx_header, data) == 32);

//============================================================================
// texture
//============================================================================
int egl_texture_init(egl_texture* t_, const void* ptx_file_)
{
    const egl_ptx_header* hdr = (const egl_ptx_header*)ptx_file_;
    t_->m_header              = 0;
    EGL_ASSERT(ptx_file_);
    EGL_ASSERT(((size_t)ptx_file_ & 0x3u) == 0);
    EGL_ASSERT(*(const uint32_t*)ptx_file_ == 0x78657470u);  // "ptx\0" => 'p','t','x'
    EGL_ASSERT(hdr->file_ver == EGL_PTX_FILE_VER);
    if (*(const uint32_t*)ptx_file_ != 0x78657470u || hdr->file_ver != EGL_PTX_FILE_VER)
        return 0;
    t_->m_header = hdr;
    return 1;
}
//----------------------------------------------------------------------------

//============================================================================
// sampler2d
//============================================================================
void egl_sampler2d_init(egl_sampler2d* s_, egl_pixel_format src_fmt_, egl_tex_filter filter_, egl_tex_address addr_)
{
    s_->src_fmt  = src_fmt_;
    s_->filter   = (uint8_t)filter_;
    s_->addr     = (uint8_t)addr_;
    s_->src_size = egl_pixfmt_size(src_fmt_);
}
//----------------------------------------------------------------------------

// clamp a float uv coordinate to a range that keeps the 16.16 conversion well
// defined (uv values outside this range cannot be represented meaningfully
// anyway, and wrapping them gives the same result as the float original)
EGL_FINLINE int32_t egl_tex_uv_to_fp(float v_)
{
    return (int32_t)(egl_clamp_f(v_, -32768.0f, 32767.999f) * 65536.0f);
}
//----

//------------------------------------------------------------------------------
// point sampling
EGL_FINLINE void egl_tex_point(const egl_sampler2d* s_, void* dst_, egl_pixel_format dst_fmt_,
                               const uint8_t* data_, uint16_t tw_, uint16_t th_, float u_, float v_)
{
    int32_t ufp = egl_tex_uv_to_fp(u_);
    int32_t vfp = egl_tex_uv_to_fp(v_);
    uint32_t u0, v0;
    if (s_->addr == texaddr_wrap) {
        u0 = (uint32_t)(((uint32_t)(ufp & 0xffff) * tw_) >> 16);
        v0 = (uint32_t)(((uint32_t)(vfp & 0xffff) * th_) >> 16);
    } else {
        ufp = egl_clamp_i32(ufp, 0, 0x10000);
        vfp = egl_clamp_i32(vfp, 0, 0x10000);
        u0  = (uint32_t)(((uint32_t)ufp * tw_) >> 16);
        v0  = (uint32_t)(((uint32_t)vfp * th_) >> 16);
        if (u0 >= tw_)
            u0 = (uint32_t)tw_ - 1u;
        if (v0 >= th_)
            v0 = (uint32_t)th_ - 1u;
    }
    egl_px_copy(dst_, dst_fmt_, data_ + (v0 * tw_ + u0) * s_->src_size, s_->src_fmt);
}
//----------------------------------------------------------------------------

//============================================================================
// sampler2d_sample_px
//============================================================================
void egl_sampler2d_sample_px(const egl_sampler2d* s_, void* dst_px_, egl_pixel_format dst_fmt_, const egl_texture* tex_, egl_vec2f uv_)
{
    uint16_t       tw_, th_;
    const uint8_t* data;

    EGL_ASSERT_PEDANTIC(egl_texture_is_valid(tex_));
    EGL_ASSERT_PEDANTIC(egl_texture_format(tex_) == s_->src_fmt);
    tw_  = egl_texture_width(tex_);
    th_  = egl_texture_height(tex_);
    data = (const uint8_t*)egl_texture_data(tex_);

    if (s_->filter == texfilter_point) {
        egl_tex_point(s_, dst_px_, dst_fmt_, data, tw_, th_, uv_.x, uv_.y);
        return;
    }

    {
        // bilinear: compute texel indices and 7-bit blend weights in fixed point
        int32_t ufp = egl_tex_uv_to_fp(uv_.x);
        int32_t vfp = egl_tex_uv_to_fp(uv_.y);
        int32_t uf, vf;
        uint32_t u0, u1, v0, v1;
        uint8_t wu1, wv1;

        if (s_->addr == texaddr_wrap) {
            uf = (int32_t)((uint32_t)(ufp & 0xffff) * tw_) - 32768;
            vf = (int32_t)((uint32_t)(vfp & 0xffff) * th_) - 32768;
            if (uf < 0)
                uf += (int32_t)((uint32_t)tw_ << 16) - 64;
            if (vf < 0)
                vf += (int32_t)((uint32_t)th_ << 16) - 64;
            u0 = (uint32_t)(uf >> 16);
            v0 = (uint32_t)(vf >> 16);
            u1 = u0 + 1u;
            u1 = (u1 == tw_) ? 0u : u1;
            v1 = v0 + 1u;
            v1 = (v1 == th_) ? 0u : v1;
        } else {
            int32_t umax = (int32_t)((uint32_t)tw_ << 16) - 64;
            int32_t vmax = (int32_t)((uint32_t)th_ << 16) - 64;
            ufp          = egl_clamp_i32(ufp, 0, 0x10000);
            vfp          = egl_clamp_i32(vfp, 0, 0x10000);
            uf           = (int32_t)((uint32_t)ufp * tw_) - 32768;
            vf           = (int32_t)((uint32_t)vfp * th_) - 32768;
            if (uf < 0)
                uf = 0;
            if (uf > umax)
                uf = umax;
            if (vf < 0)
                vf = 0;
            if (vf > vmax)
                vf = vmax;
            u0 = (uint32_t)(uf >> 16);
            v0 = (uint32_t)(vf >> 16);
            u1 = u0 + 1u;
            u1 = (u1 == tw_) ? (uint32_t)tw_ - 1u : u1;
            v1 = v0 + 1u;
            v1 = (v1 == th_) ? (uint32_t)th_ - 1u : v1;
        }
        wu1 = (uint8_t)((uf >> 9) & 127);
        wv1 = (uint8_t)((vf >> 9) & 127);

        {
            const uint8_t* dv0 = data + v0 * tw_ * s_->src_size;
            const uint8_t* dv1 = data + v1 * tw_ * s_->src_size;
            uint8_t        sz  = s_->src_size;
            egl_px_blend_bilinear(dst_px_, dst_fmt_,
                                  dv0 + u0 * sz, dv0 + u1 * sz,
                                  dv1 + u0 * sz, dv1 + u1 * sz,
                                  s_->src_fmt, wu1, wv1);
        }
    }
}
//----

void egl_sampler2d_sample_rgbaf(const egl_sampler2d* s_, egl_color_rgbaf* c_, const egl_texture* tex_, egl_vec2f uv_)
{
    // the original samples into pixel<pixfmt_r32g32b32a32f>, i.e. the color is
    // the texel value with the alpha of a non-alpha format resolved to zero
    egl_px_r32g32b32a32f px;
    egl_sampler2d_sample_px(s_, &px, pixfmt_r32g32b32a32f, tex_, uv_);
    c_->r = px.r;
    c_->g = px.g;
    c_->b = px.b;
    c_->a = px.a;
}
//----------------------------------------------------------------------------
