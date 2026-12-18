//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_pixel.h"
//----------------------------------------------------------------------------

//============================================================================
// pixel format descriptors
//============================================================================
// cw[] = container width in bits (8/16/32), cs[] = component bits,
// off[] = byte offset of the component container, sh[] = bit shift.
// Component order is always R,G,B,A and cs==0 means "not stored".
typedef struct egl_px_desc {
    uint8_t size;
    uint8_t is_float;
    uint8_t has_alpha;
    uint8_t cw[4];
    uint8_t cs[4];
    uint8_t off[4];
    uint8_t sh[4];
} egl_px_desc;

#define EGL_PXD(sz__, fl__, ha__, cw0, cw1, cw2, cw3, cs0, cs1, cs2, cs3, \
                o0, o1, o2, o3, s0, s1, s2, s3)                          \
    { (sz__), (fl__), (ha__), {cw0, cw1, cw2, cw3}, {cs0, cs1, cs2, cs3}, \
      {o0, o1, o2, o3}, {s0, s1, s2, s3} }

static const egl_px_desc s_pxd_none = EGL_PXD(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
// <8bpc
static const egl_px_desc s_pxd_r3g3b2 = EGL_PXD(1, 0, 0, 8, 8, 8, 0, 3, 3, 2, 0, 0, 0, 0, 0, 0, 3, 6, 0);
static const egl_px_desc s_pxd_r5g6b5 = EGL_PXD(2, 0, 0, 16, 16, 16, 0, 5, 6, 5, 0, 0, 0, 0, 0, 0, 5, 11, 0);
static const egl_px_desc s_pxd_b5g6r5 = EGL_PXD(2, 0, 0, 16, 16, 16, 0, 5, 6, 5, 0, 0, 0, 0, 0, 11, 5, 0, 0);
static const egl_px_desc s_pxd_r5g5b5a1 = EGL_PXD(2, 0, 1, 16, 16, 16, 16, 5, 5, 5, 1, 0, 0, 0, 0, 0, 5, 10, 15);
static const egl_px_desc s_pxd_r4g4b4a4 = EGL_PXD(2, 0, 1, 16, 16, 16, 16, 4, 4, 4, 4, 0, 0, 0, 0, 0, 4, 8, 12);
// 8bpc
static const egl_px_desc s_pxd_r8 = EGL_PXD(1, 0, 0, 8, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r8g8 = EGL_PXD(2, 0, 0, 8, 8, 0, 0, 8, 8, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r8g8b8 = EGL_PXD(3, 0, 0, 8, 8, 8, 0, 8, 8, 8, 0, 0, 1, 2, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_b8g8r8 = EGL_PXD(3, 0, 0, 8, 8, 8, 0, 8, 8, 8, 0, 2, 1, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r8g8b8a8 = EGL_PXD(4, 0, 1, 8, 8, 8, 8, 8, 8, 8, 8, 0, 1, 2, 3, 0, 0, 0, 0);
static const egl_px_desc s_pxd_b8g8r8a8 = EGL_PXD(4, 0, 1, 8, 8, 8, 8, 8, 8, 8, 8, 2, 1, 0, 3, 0, 0, 0, 0);
// 10-11bpc
static const egl_px_desc s_pxd_r11g11b10 = EGL_PXD(4, 0, 0, 32, 32, 32, 0, 11, 11, 10, 0, 0, 0, 0, 0, 0, 11, 22, 0);
static const egl_px_desc s_pxd_unsupported = EGL_PXD(4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r10g10b10a2 = EGL_PXD(4, 0, 1, 32, 32, 32, 32, 10, 10, 10, 2, 0, 0, 0, 0, 0, 10, 20, 30);
// 16bpc
static const egl_px_desc s_pxd_r16 = EGL_PXD(2, 0, 0, 16, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16f = EGL_PXD(2, 1, 0, 16, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16 = EGL_PXD(4, 0, 0, 16, 16, 0, 0, 16, 16, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16f = EGL_PXD(4, 1, 0, 16, 16, 0, 0, 16, 16, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16b16 = EGL_PXD(6, 0, 0, 16, 16, 16, 0, 16, 16, 16, 0, 0, 2, 4, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16b16f = EGL_PXD(6, 1, 0, 16, 16, 16, 0, 16, 16, 16, 0, 0, 2, 4, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16b16a16 = EGL_PXD(8, 0, 1, 16, 16, 16, 16, 16, 16, 16, 16, 0, 2, 4, 6, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r16g16b16a16f = EGL_PXD(8, 1, 1, 16, 16, 16, 16, 16, 16, 16, 16, 0, 2, 4, 6, 0, 0, 0, 0);
// 32bpc
static const egl_px_desc s_pxd_r32 = EGL_PXD(4, 0, 0, 32, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32f = EGL_PXD(4, 1, 0, 32, 0, 0, 0, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32 = EGL_PXD(8, 0, 0, 32, 32, 0, 0, 32, 32, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32f = EGL_PXD(8, 1, 0, 32, 32, 0, 0, 32, 32, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32b32 = EGL_PXD(12, 0, 0, 32, 32, 32, 0, 32, 32, 32, 0, 0, 4, 8, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32b32f = EGL_PXD(12, 1, 0, 32, 32, 32, 0, 32, 32, 32, 0, 0, 4, 8, 0, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32b32a32 = EGL_PXD(16, 0, 1, 32, 32, 32, 32, 32, 32, 32, 32, 0, 4, 8, 12, 0, 0, 0, 0);
static const egl_px_desc s_pxd_r32g32b32a32f = EGL_PXD(16, 1, 1, 32, 32, 32, 32, 32, 32, 32, 32, 0, 4, 8, 12, 0, 0, 0, 0);

static const egl_px_desc* egl_px_desc_get(egl_pixel_format fmt_)
{
    switch (fmt_) {
        case pixfmt_none: return &s_pxd_none;
        case pixfmt_r3g3b2: return &s_pxd_r3g3b2;
        case pixfmt_r5g6b5: return &s_pxd_r5g6b5;
        case pixfmt_b5g6r5: return &s_pxd_b5g6r5;
        case pixfmt_r5g5b5a1: return &s_pxd_r5g5b5a1;
        case pixfmt_r4g4b4a4: return &s_pxd_r4g4b4a4;
        case pixfmt_r8: return &s_pxd_r8;
        case pixfmt_r8g8: return &s_pxd_r8g8;
        case pixfmt_r8g8b8: return &s_pxd_r8g8b8;
        case pixfmt_b8g8r8: return &s_pxd_b8g8r8;
        case pixfmt_r8g8b8a8: return &s_pxd_r8g8b8a8;
        case pixfmt_b8g8r8a8: return &s_pxd_b8g8r8a8;
        case pixfmt_r11g11b10: return &s_pxd_r11g11b10;
        case pixfmt_r11g11b10f: return &s_pxd_unsupported;
        case pixfmt_r10g10b10a2: return &s_pxd_r10g10b10a2;
        case pixfmt_r10g10b10a2f: return &s_pxd_unsupported;
        case pixfmt_r16: return &s_pxd_r16;
        case pixfmt_r16f: return &s_pxd_r16f;
        case pixfmt_r16g16: return &s_pxd_r16g16;
        case pixfmt_r16g16f: return &s_pxd_r16g16f;
        case pixfmt_r16g16b16: return &s_pxd_r16g16b16;
        case pixfmt_r16g16b16f: return &s_pxd_r16g16b16f;
        case pixfmt_r16g16b16a16: return &s_pxd_r16g16b16a16;
        case pixfmt_r16g16b16a16f: return &s_pxd_r16g16b16a16f;
        case pixfmt_r32: return &s_pxd_r32;
        case pixfmt_r32f: return &s_pxd_r32f;
        case pixfmt_r32g32: return &s_pxd_r32g32;
        case pixfmt_r32g32f: return &s_pxd_r32g32f;
        case pixfmt_r32g32b32: return &s_pxd_r32g32b32;
        case pixfmt_r32g32b32f: return &s_pxd_r32g32b32f;
        case pixfmt_r32g32b32a32: return &s_pxd_r32g32b32a32;
        case pixfmt_r32g32b32a32f: return &s_pxd_r32g32b32a32f;
    }
    return &s_pxd_none;
}
//----------------------------------------------------------------------------

//============================================================================
// half float conversion
//============================================================================
float egl_half_to_float(uint16_t h_)
{
    uint32_t sign = (uint32_t)(h_ & 0x8000u) << 16;
    uint32_t exp  = (h_ >> 10) & 0x1fu;
    uint32_t man  = h_ & 0x3ffu;
    uint32_t u;
    if (exp == 0) {
        if (man == 0) {
            u = sign;
        } else {
            // subnormal
            exp = 127 - 15 + 1;
            while (!(man & 0x400u)) {
                man <<= 1;
                --exp;
            }
            man &= 0x3ffu;
            u = sign | (exp << 23) | (man << 13);
        }
    } else if (exp == 31) {
        u = sign | 0x7f800000u | (man << 13);
    } else {
        u = sign | ((exp + (127 - 15)) << 23) | (man << 13);
    }
    {
        union {
            uint32_t u;
            float    f;
        } c;
        c.u = u;
        return c.f;
    }
}
//----

uint16_t egl_float_to_half(float f_)
{
    union {
        float    f;
        uint32_t u;
    } c;
    c.f              = f_;
    uint32_t sign    = (c.u >> 16) & 0x8000u;
    int32_t  exp     = (int32_t)((c.u >> 23) & 0xffu) - 127 + 15;
    uint32_t man     = c.u & 0x7fffffu;
    if (exp <= 0) {
        if (exp < -10)
            return (uint16_t)sign;
        man |= 0x800000u;
        {
            uint32_t shift = (uint32_t)(14 - exp);
            uint32_t h     = man >> shift;
            if (man & ((1u << shift) - 1u))
                h |= 1u;
            return (uint16_t)(sign | h);
        }
    }
    if (exp >= 31)
        return (uint16_t)(sign | 0x7c00u);
    {
        uint16_t h = (uint16_t)(sign | ((uint32_t)exp << 10) | (man >> 13));
        if (man & 0x1fffu)
            h = (uint16_t)(h + 1u);
        return h;
    }
}
//----------------------------------------------------------------------------

//============================================================================
// generic component access
//============================================================================
EGL_FINLINE uint32_t egl_px_comp_mask(uint8_t bits_)
{
    return bits_ >= 32 ? 0xffffffffu : ((1u << bits_) - 1u);
}
//----

EGL_FINLINE uint32_t egl_px_load(const uint8_t* p_, uint8_t cw_)
{
    if (cw_ == 8)
        return *p_;
    if (cw_ == 16)
        return *(const uint16_t*)p_;
    return *(const uint32_t*)p_;
}
//----

EGL_FINLINE void egl_px_store(uint8_t* p_, uint8_t cw_, uint32_t v_)
{
    if (cw_ == 8) {
        *p_ = (uint8_t)v_;
    } else if (cw_ == 16) {
        *(uint16_t*)p_ = (uint16_t)v_;
    } else {
        *(uint32_t*)p_ = v_;
    }
}
//----

EGL_FINLINE uint32_t egl_px_read_u(const uint8_t* px_, const egl_px_desc* d_, uint8_t i_)
{
    uint32_t v;
    if (!d_->cs[i_])
        return 0;
    v = egl_px_load(px_ + d_->off[i_], d_->cw[i_]);
    v >>= d_->sh[i_];
    return v & egl_px_comp_mask(d_->cs[i_]);
}
//----

EGL_FINLINE void egl_px_write_u(uint8_t* px_, const egl_px_desc* d_, uint8_t i_, uint32_t v_)
{
    uint32_t mask, cur;
    uint8_t* q;
    if (!d_->cs[i_])
        return;
    q    = px_ + d_->off[i_];
    mask = egl_px_comp_mask(d_->cs[i_]) << d_->sh[i_];
    cur  = egl_px_load(q, d_->cw[i_]);
    cur  = (cur & ~mask) | ((v_ << d_->sh[i_]) & mask);
    egl_px_store(q, d_->cw[i_], cur);
}
//----

EGL_FINLINE float egl_px_read_f(const uint8_t* px_, const egl_px_desc* d_, uint8_t i_)
{
    const uint8_t* q;
    if (!d_->cs[i_])
        return 0.0f;
    q = px_ + d_->off[i_];
    if (d_->cs[i_] == 16)
        return egl_half_to_float(*(const uint16_t*)q);
    return *(const float*)q;
}
//----

EGL_FINLINE void egl_px_write_f(uint8_t* px_, const egl_px_desc* d_, uint8_t i_, float v_)
{
    uint8_t* q;
    if (!d_->cs[i_])
        return;
    q = px_ + d_->off[i_];
    if (d_->cs[i_] == 16)
        *(uint16_t*)q = egl_float_to_half(v_);
    else
        *(float*)q = v_;
}
//----

// widen an 8-bit value to a component of "bits" bits (same rule as the C++
// pixel<>::set_rgba(uint8_t) overloads)
EGL_FINLINE uint32_t egl_px_widen8(uint32_t v8_, uint8_t bits_)
{
    return bits_ >= 8 ? (v8_ << (bits_ - 8)) : (v8_ >> (8 - bits_));
}
//----

// narrow a component of "bits" bits to 8 bits (same rule as pixel<>::get_r())
EGL_FINLINE uint32_t egl_px_narrow8(uint32_t v_, uint8_t bits_)
{
    return bits_ >= 8 ? (v_ >> (bits_ - 8)) : (v_ << (8 - bits_));
}
//----

// scale a float to a component of "bits" bits (same rule as the C++
// pixel<>::set_rgba(float) overloads: multiply by (2^bits - epsilon))
EGL_FINLINE uint32_t egl_px_scalef(float v_, uint8_t bits_)
{
    float m;
    if (bits_ >= 32)
        return v_ >= 1.0f ? 0xffffffffu : (uint32_t)(v_ * 4294967040.0f);
    m = (float)egl_px_comp_mask(bits_) + 0.999f;
    return (uint32_t)(egl_sat(v_) * m);
}
//----------------------------------------------------------------------------

//============================================================================
// pixel format queries
//============================================================================
uint8_t egl_pixfmt_size(egl_pixel_format fmt_)
{
    return egl_px_desc_get(fmt_)->size;
}
//----

uint8_t egl_pixfmt_is_float(egl_pixel_format fmt_)
{
    return egl_px_desc_get(fmt_)->is_float;
}
//----

uint8_t egl_pixfmt_has_alpha(egl_pixel_format fmt_)
{
    return egl_px_desc_get(fmt_)->has_alpha;
}
//----------------------------------------------------------------------------

//============================================================================
// pixel writes
//============================================================================
void egl_px_set_rgba8(void* px_, egl_pixel_format fmt_, uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_)
{
    uint8_t* p = (uint8_t*)px_;
    // hand written fast paths for the frequently used render target formats
    switch (fmt_) {
        case pixfmt_r5g6b5:
            *(uint16_t*)p = (uint16_t)((r_ >> 3) | ((g_ >> 2) << 5) | ((b_ >> 3) << 11));
            return;
        case pixfmt_b5g6r5:
            *(uint16_t*)p = (uint16_t)((b_ >> 3) | ((g_ >> 2) << 5) | ((r_ >> 3) << 11));
            return;
        case pixfmt_r5g5b5a1:
            *(uint16_t*)p = (uint16_t)((r_ >> 3) | ((g_ >> 3) << 5) | ((b_ >> 3) << 10) | ((a_ >> 7) << 15));
            return;
        case pixfmt_r8:
            *p = r_;
            return;
        case pixfmt_r8g8b8a8:
            *(uint32_t*)p = (uint32_t)r_ | ((uint32_t)g_ << 8) | ((uint32_t)b_ << 16) | ((uint32_t)a_ << 24);
            return;
        case pixfmt_r32g32b32a32f: {
            egl_px_r32g32b32a32f* q = (egl_px_r32g32b32a32f*)p;
            q->r                    = (float)r_ * (1.0f / 255.0f);
            q->g                    = (float)g_ * (1.0f / 255.0f);
            q->b                    = (float)b_ * (1.0f / 255.0f);
            q->a                    = (float)a_ * (1.0f / 255.0f);
            return;
        }
        case pixfmt_r8g8b8:
            p[0] = r_;
            p[1] = g_;
            p[2] = b_;
            return;
        case pixfmt_b8g8r8:
            p[0] = b_;
            p[1] = g_;
            p[2] = r_;
            return;
        default:
            break;
    }

    {
        const egl_px_desc* d = egl_px_desc_get(fmt_);
        uint8_t            c[4];
        uint8_t            i;
        c[0] = r_;
        c[1] = g_;
        c[2] = b_;
        c[3] = a_;
        if (d->is_float) {
            for (i = 0; i < 4; ++i)
                egl_px_write_f(p, d, i, (float)c[i] * (1.0f / 255.0f));
        } else {
            for (i = 0; i < 4; ++i)
                if (d->cs[i])
                    egl_px_write_u(p, d, i, egl_px_widen8(c[i], d->cs[i]));
        }
    }
}
//----

void egl_px_set_rgbaf(void* px_, egl_pixel_format fmt_, float r_, float g_, float b_, float a_)
{
    uint8_t* p = (uint8_t*)px_;
    // hand written fast paths for the frequently used render target formats
    switch (fmt_) {
        case pixfmt_r5g6b5:
            *(uint16_t*)p = (uint16_t)(egl_px_scalef(r_, 5) | (egl_px_scalef(g_, 6) << 5) | (egl_px_scalef(b_, 5) << 11));
            return;
        case pixfmt_b5g6r5:
            *(uint16_t*)p = (uint16_t)(egl_px_scalef(b_, 5) | (egl_px_scalef(g_, 6) << 5) | (egl_px_scalef(r_, 5) << 11));
            return;
        case pixfmt_r5g5b5a1:
            *(uint16_t*)p = (uint16_t)(egl_px_scalef(r_, 5) | (egl_px_scalef(g_, 5) << 5) | (egl_px_scalef(b_, 5) << 10) | (egl_px_scalef(a_, 1) << 15));
            return;
        case pixfmt_r8:
            *p = (uint8_t)egl_px_scalef(r_, 8);
            return;
        case pixfmt_r8g8b8a8:
            *(uint32_t*)p = egl_px_scalef(r_, 8) | (egl_px_scalef(g_, 8) << 8) | (egl_px_scalef(b_, 8) << 16) | (egl_px_scalef(a_, 8) << 24);
            return;
        case pixfmt_r32g32b32a32f: {
            egl_px_r32g32b32a32f* q = (egl_px_r32g32b32a32f*)p;
            q->r                    = r_;
            q->g                    = g_;
            q->b                    = b_;
            q->a                    = a_;
            return;
        }
        case pixfmt_r8g8b8:
            p[0] = (uint8_t)egl_px_scalef(r_, 8);
            p[1] = (uint8_t)egl_px_scalef(g_, 8);
            p[2] = (uint8_t)egl_px_scalef(b_, 8);
            return;
        case pixfmt_b8g8r8:
            p[0] = (uint8_t)egl_px_scalef(b_, 8);
            p[1] = (uint8_t)egl_px_scalef(g_, 8);
            p[2] = (uint8_t)egl_px_scalef(r_, 8);
            return;
        default:
            break;
    }

    {
        const egl_px_desc* d = egl_px_desc_get(fmt_);
        float              c[4];
        uint8_t            i;
        c[0] = r_;
        c[1] = g_;
        c[2] = b_;
        c[3] = a_;
        if (d->is_float) {
            for (i = 0; i < 4; ++i)
                egl_px_write_f(p, d, i, c[i]);
        } else {
            for (i = 0; i < 4; ++i)
                if (d->cs[i])
                    egl_px_write_u(p, d, i, egl_px_scalef(c[i], d->cs[i]));
        }
    }
}
//----------------------------------------------------------------------------

//============================================================================
// pixel reads
//============================================================================
void egl_px_get_rgba8(const void* px_, egl_pixel_format fmt_, uint8_t rgba_[4])
{
    const uint8_t* p = (const uint8_t*)px_;
    switch (fmt_) {
        case pixfmt_r5g6b5: {
            uint16_t v = *(const uint16_t*)p;
            rgba_[0]   = (uint8_t)(((v >> 0) & 31u) << 3);
            rgba_[1]   = (uint8_t)(((v >> 5) & 63u) << 2);
            rgba_[2]   = (uint8_t)(((v >> 11) & 31u) << 3);
            rgba_[3]   = 255;
            return;
        }
        case pixfmt_b5g6r5: {
            uint16_t v = *(const uint16_t*)p;
            rgba_[0]   = (uint8_t)(((v >> 11) & 31u) << 3);
            rgba_[1]   = (uint8_t)(((v >> 5) & 63u) << 2);
            rgba_[2]   = (uint8_t)(((v >> 0) & 31u) << 3);
            rgba_[3]   = 255;
            return;
        }
        case pixfmt_r5g5b5a1: {
            uint16_t v = *(const uint16_t*)p;
            rgba_[0]   = (uint8_t)(((v >> 0) & 31u) << 3);
            rgba_[1]   = (uint8_t)(((v >> 5) & 31u) << 3);
            rgba_[2]   = (uint8_t)(((v >> 10) & 31u) << 3);
            rgba_[3]   = (uint8_t)(((v >> 15) & 1u) * 255u);
            return;
        }
        case pixfmt_r8:
            rgba_[0] = *p;
            rgba_[1] = 0;
            rgba_[2] = 0;
            rgba_[3] = 0;
            return;
        case pixfmt_r8g8b8a8: {
            uint32_t v = *(const uint32_t*)p;
            rgba_[0]   = (uint8_t)(v);
            rgba_[1]   = (uint8_t)(v >> 8);
            rgba_[2]   = (uint8_t)(v >> 16);
            rgba_[3]   = (uint8_t)(v >> 24);
            return;
        }
        case pixfmt_r32g32b32a32f: {
            const egl_px_r32g32b32a32f* q = (const egl_px_r32g32b32a32f*)p;
            rgba_[0]                      = (uint8_t)egl_px_scalef(q->r, 8);
            rgba_[1]                      = (uint8_t)egl_px_scalef(q->g, 8);
            rgba_[2]                      = (uint8_t)egl_px_scalef(q->b, 8);
            rgba_[3]                      = (uint8_t)egl_px_scalef(q->a, 8);
            return;
        }
        case pixfmt_r8g8b8:
            rgba_[0] = p[0];
            rgba_[1] = p[1];
            rgba_[2] = p[2];
            rgba_[3] = 0;
            return;
        case pixfmt_b8g8r8:
            rgba_[0] = p[2];
            rgba_[1] = p[1];
            rgba_[2] = p[0];
            rgba_[3] = 0;
            return;
        default:
            break;
    }

    {
        const egl_px_desc* d = egl_px_desc_get(fmt_);
        uint8_t            i;
        for (i = 0; i < 4; ++i) {
            if (!d->cs[i]) {
                rgba_[i] = 0;
            } else if (d->is_float) {
                rgba_[i] = (uint8_t)egl_px_scalef(egl_px_read_f(p, d, i), 8);
            } else {
                rgba_[i] = (uint8_t)egl_px_narrow8(egl_px_read_u(p, d, i), d->cs[i]);
            }
        }
    }
}
//----

void egl_px_get_rgbaf(const void* px_, egl_pixel_format fmt_, egl_color_rgbaf* c_)
{
    const uint8_t* p = (const uint8_t*)px_;
    switch (fmt_) {
        case pixfmt_r5g6b5: {
            uint16_t v = *(const uint16_t*)p;
            c_->r      = (float)((v >> 0) & 31u) * (1.0f / 31.0f);
            c_->g      = (float)((v >> 5) & 63u) * (1.0f / 63.0f);
            c_->b      = (float)((v >> 11) & 31u) * (1.0f / 31.0f);
            c_->a      = 0.0f;  /* formats without alpha report 0, like the C++ original */
            return;
        }
        case pixfmt_b5g6r5: {
            uint16_t v = *(const uint16_t*)p;
            c_->r      = (float)((v >> 11) & 31u) * (1.0f / 31.0f);
            c_->g      = (float)((v >> 5) & 63u) * (1.0f / 63.0f);
            c_->b      = (float)((v >> 0) & 31u) * (1.0f / 31.0f);
            c_->a      = 0.0f;  /* formats without alpha report 0, like the C++ original */
            return;
        }
        case pixfmt_r5g5b5a1: {
            uint16_t v = *(const uint16_t*)p;
            c_->r      = (float)((v >> 0) & 31u) * (1.0f / 31.0f);
            c_->g      = (float)((v >> 5) & 31u) * (1.0f / 31.0f);
            c_->b      = (float)((v >> 10) & 31u) * (1.0f / 31.0f);
            c_->a      = (float)((v >> 15) & 1u);
            return;
        }
        case pixfmt_r8:
            c_->r = (float)*p * (1.0f / 255.0f);
            c_->g = 0.0f;
            c_->b = 0.0f;
            c_->a = 0.0f;
            return;
        case pixfmt_r8g8b8a8: {
            uint32_t v = *(const uint32_t*)p;
            c_->r      = (float)(v & 255u) * (1.0f / 255.0f);
            c_->g      = (float)((v >> 8) & 255u) * (1.0f / 255.0f);
            c_->b      = (float)((v >> 16) & 255u) * (1.0f / 255.0f);
            c_->a      = (float)((v >> 24) & 255u) * (1.0f / 255.0f);
            return;
        }
        case pixfmt_r32g32b32a32f: {
            const egl_px_r32g32b32a32f* q = (const egl_px_r32g32b32a32f*)p;
            c_->r                         = q->r;
            c_->g                         = q->g;
            c_->b                         = q->b;
            c_->a                         = q->a;
            return;
        }
        case pixfmt_r8g8b8:
            c_->r = (float)p[0] * (1.0f / 255.0f);
            c_->g = (float)p[1] * (1.0f / 255.0f);
            c_->b = (float)p[2] * (1.0f / 255.0f);
            c_->a = 0.0f;
            return;
        case pixfmt_b8g8r8:
            c_->r = (float)p[2] * (1.0f / 255.0f);
            c_->g = (float)p[1] * (1.0f / 255.0f);
            c_->b = (float)p[0] * (1.0f / 255.0f);
            c_->a = 0.0f;
            return;
        default:
            break;
    }

    {
        const egl_px_desc* d = egl_px_desc_get(fmt_);
        uint8_t            i;
        for (i = 0; i < 4; ++i) {
            float v;
            if (!d->cs[i])
                v = 0.0f;
            else if (d->is_float)
                v = egl_px_read_f(p, d, i);
            else
                v = (float)egl_px_read_u(p, d, i) * (1.0f / (float)egl_px_comp_mask(d->cs[i]));
            ((float*)c_)[i] = v;
        }
    }
}
//----------------------------------------------------------------------------

//============================================================================
// pixel copy
//============================================================================
void egl_px_copy(void* dst_, egl_pixel_format dst_fmt_, const void* src_, egl_pixel_format src_fmt_)
{
    if (dst_fmt_ == src_fmt_) {
        egl_mem_copy(dst_, src_, egl_pixfmt_size(dst_fmt_));
        return;
    }
    if (egl_pixfmt_is_float(dst_fmt_) || egl_pixfmt_is_float(src_fmt_)) {
        egl_color_rgbaf c;
        egl_px_get_rgbaf(src_, src_fmt_, &c);
        egl_px_set_rgbaf(dst_, dst_fmt_, c.r, c.g, c.b, c.a);
    } else {
        uint8_t c[4];
        egl_px_get_rgba8(src_, src_fmt_, c);
        egl_px_set_rgba8(dst_, dst_fmt_, c[0], c[1], c[2], c[3]);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// bilinear blend
//============================================================================
// read one component of a pixel as a normalized float, no matter whether the
// storage is a float format or a packed integer format
EGL_FINLINE float egl_px_read_norm_f(const uint8_t* px_, const egl_px_desc* d_, uint8_t i_)
{
    uint32_t m;
    if (!d_->cs[i_])
        return 0.0f;
    if (d_->is_float)
        return egl_px_read_f(px_, d_, i_);
    m = egl_px_comp_mask(d_->cs[i_]);
    return (float)egl_px_read_u(px_, d_, i_) * (1.0f / (float)m);
}
//----

void egl_px_blend_bilinear(void* dst_px_, egl_pixel_format dst_fmt_,
                           const void* p00_, const void* p01_, const void* p10_, const void* p11_,
                           egl_pixel_format src_fmt_, uint8_t wu1_, uint8_t wv1_)
{
    const egl_px_desc* ds = egl_px_desc_get(src_fmt_);
    const egl_px_desc* dd = egl_px_desc_get(dst_fmt_);
    uint8_t*           dst = (uint8_t*)dst_px_;
    const uint8_t*     s00 = (const uint8_t*)p00_;
    const uint8_t*     s01 = (const uint8_t*)p01_;
    const uint8_t*     s10 = (const uint8_t*)p10_;
    const uint8_t*     s11 = (const uint8_t*)p11_;
    uint8_t            wu0 = (uint8_t)(128 - wu1_), wv0 = (uint8_t)(128 - wv1_);
    uint32_t           w00 = (uint32_t)wv0 * wu0, w01 = (uint32_t)wv0 * wu1_;
    uint32_t           w10 = (uint32_t)wv1_ * wu0, w11 = (uint32_t)wv1_ * wu1_;
    uint8_t            i;

    // start from a zeroed pixel so that components the source doesn't have end
    // up as zero, exactly like constructing pixel<dst>(pixel<src>)
    egl_mem_zero(dst, dd->size);

    if (ds->is_float || dd->is_float) {
        // floating point bilinear (weights are 7-bit approximations of the
        // fractional texel coordinates)
        float fu = (float)wu1_ * (1.0f / 128.0f);
        float fv = (float)wv1_ * (1.0f / 128.0f);
        float f00 = (1.0f - fv) * (1.0f - fu), f01 = (1.0f - fv) * fu;
        float f10 = fv * (1.0f - fu), f11 = fv * fu;
        for (i = 0; i < 4; ++i) {
            float v;
            if (!ds->cs[i] || !dd->cs[i])
                continue;
            // note: the source component may be a packed integer (e.g. the
            // 5/6/5 bits of an r5g6b5 texel) or a float; egl_px_read_norm_f()
            // resolves both to [0,1] floats. Reading an integer component with
            // egl_px_read_f() would reinterpret its bits as a float and produce
            // NaNs/huge values (which end up binarized at 0/255).
            v = f00 * egl_px_read_norm_f(s00, ds, i) + f01 * egl_px_read_norm_f(s01, ds, i) +
                f10 * egl_px_read_norm_f(s10, ds, i) + f11 * egl_px_read_norm_f(s11, ds, i);
            if (dd->is_float)
                egl_px_write_f(dst, dd, i, v);
            else
                egl_px_write_u(dst, dd, i, egl_px_scalef(v, dd->cs[i]));
        }
        return;
    }

    for (i = 0; i < 4; ++i) {
        uint8_t  cb, cont;
        uint32_t sum, cont_val, v16;
        int      shift;
        if (!ds->cs[i] || !dd->cs[i])
            continue;
        cb   = ds->cs[i];
        cont = cb <= 8 ? 8 : (cb <= 16 ? 16 : 32);
        sum  = w00 * egl_px_read_u(s00, ds, i) + w01 * egl_px_read_u(s01, ds, i) +
               w10 * egl_px_read_u(s10, ds, i) + w11 * egl_px_read_u(s11, ds, i);
        // the original blends in the component container domain
        shift    = 14 - (int)cont + (int)cb;
        cont_val = shift > 0 ? (sum >> shift) : sum;
        v16      = cont == 8 ? (cont_val << 8) : (cont == 16 ? cont_val : (cont_val >> 16));
        egl_px_set_comp(dst, dst_fmt_, i, (uint16_t)v16);
    }
}
//----------------------------------------------------------------------------

//============================================================================
// single component access
//============================================================================
void egl_px_set_comp(void* px_, egl_pixel_format fmt_, uint8_t comp_, uint16_t value_)
{
    const egl_px_desc* d = egl_px_desc_get(fmt_);
    uint8_t*           p = (uint8_t*)px_;
    if (comp_ > 3 || !d->cs[comp_])
        return;
    if (d->is_float) {
        egl_px_write_f(p, d, comp_, (float)value_ * (1.0f / 65535.0f));
    } else {
        // 16-bit input widened to the component size
        uint8_t bits = d->cs[comp_];
        uint32_t v   = bits >= 16 ? ((uint32_t)value_ << (bits - 16)) : ((uint32_t)value_ >> (16 - bits));
        egl_px_write_u(p, d, comp_, v);
    }
}
//----

uint16_t egl_px_get_comp(const void* px_, egl_pixel_format fmt_, uint8_t comp_)
{
    const egl_px_desc* d = egl_px_desc_get(fmt_);
    const uint8_t*     p = (const uint8_t*)px_;
    if (comp_ > 3 || !d->cs[comp_])
        return 0;
    if (d->is_float)
        return (uint16_t)egl_px_scalef(egl_px_read_f(p, d, comp_), 16);
    {
        uint8_t  bits = d->cs[comp_];
        uint32_t v    = egl_px_read_u(p, d, comp_);
        return (uint16_t)(bits >= 16 ? (v >> (bits - 16)) : (v << (16 - bits)));
    }
}
//----------------------------------------------------------------------------
