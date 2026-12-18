//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_math.h"
//----------------------------------------------------------------------------

//============================================================================
// mat44
//============================================================================
void egl_m44_mul(egl_mat44f* res_, const egl_mat44f* m0_, const egl_mat44f* m1_)
{
    egl_mat44f r;
    r.x = EGL_V4(m0_->x.x * m1_->x.x + m0_->x.y * m1_->y.x + m0_->x.z * m1_->z.x + m0_->x.w * m1_->w.x,
                 m0_->x.x * m1_->x.y + m0_->x.y * m1_->y.y + m0_->x.z * m1_->z.y + m0_->x.w * m1_->w.y,
                 m0_->x.x * m1_->x.z + m0_->x.y * m1_->y.z + m0_->x.z * m1_->z.z + m0_->x.w * m1_->w.z,
                 m0_->x.x * m1_->x.w + m0_->x.y * m1_->y.w + m0_->x.z * m1_->z.w + m0_->x.w * m1_->w.w);
    r.y = EGL_V4(m0_->y.x * m1_->x.x + m0_->y.y * m1_->y.x + m0_->y.z * m1_->z.x + m0_->y.w * m1_->w.x,
                 m0_->y.x * m1_->x.y + m0_->y.y * m1_->y.y + m0_->y.z * m1_->z.y + m0_->y.w * m1_->w.y,
                 m0_->y.x * m1_->x.z + m0_->y.y * m1_->y.z + m0_->y.z * m1_->z.z + m0_->y.w * m1_->w.z,
                 m0_->y.x * m1_->x.w + m0_->y.y * m1_->y.w + m0_->y.z * m1_->z.w + m0_->y.w * m1_->w.w);
    r.z = EGL_V4(m0_->z.x * m1_->x.x + m0_->z.y * m1_->y.x + m0_->z.z * m1_->z.x + m0_->z.w * m1_->w.x,
                 m0_->z.x * m1_->x.y + m0_->z.y * m1_->y.y + m0_->z.z * m1_->z.y + m0_->z.w * m1_->w.y,
                 m0_->z.x * m1_->x.z + m0_->z.y * m1_->y.z + m0_->z.z * m1_->z.z + m0_->z.w * m1_->w.z,
                 m0_->z.x * m1_->x.w + m0_->z.y * m1_->y.w + m0_->z.z * m1_->z.w + m0_->z.w * m1_->w.w);
    r.w = EGL_V4(m0_->w.x * m1_->x.x + m0_->w.y * m1_->y.x + m0_->w.z * m1_->z.x + m0_->w.w * m1_->w.x,
                 m0_->w.x * m1_->x.y + m0_->w.y * m1_->y.y + m0_->w.z * m1_->z.y + m0_->w.w * m1_->w.y,
                 m0_->w.x * m1_->x.z + m0_->w.y * m1_->y.z + m0_->w.z * m1_->z.z + m0_->w.w * m1_->w.z,
                 m0_->w.x * m1_->x.w + m0_->w.y * m1_->y.w + m0_->w.z * m1_->z.w + m0_->w.w * m1_->w.w);
    *res_ = r;
}
//----

void egl_m44_transpose(egl_mat44f* res_, const egl_mat44f* m_)
{
    egl_mat44f r;
    r.x = EGL_V4(m_->x.x, m_->y.x, m_->z.x, m_->w.x);
    r.y = EGL_V4(m_->x.y, m_->y.y, m_->z.y, m_->w.y);
    r.z = EGL_V4(m_->x.z, m_->y.z, m_->z.z, m_->w.z);
    r.w = EGL_V4(m_->x.w, m_->y.w, m_->z.w, m_->w.w);
    *res_ = r;
}
//----

void egl_m44_inv(egl_mat44f* res_, const egl_mat44f* m_)
{
    // general 4x4 inverse using 2x2 sub-determinants (only used at setup, so the
    // cost is irrelevant while the code stays compact and branch free)
    float s0 = m_->x.x * m_->y.y - m_->y.x * m_->x.y;
    float s1 = m_->x.x * m_->y.z - m_->y.x * m_->x.z;
    float s2 = m_->x.x * m_->y.w - m_->y.x * m_->x.w;
    float s3 = m_->x.y * m_->y.z - m_->y.y * m_->x.z;
    float s4 = m_->x.y * m_->y.w - m_->y.y * m_->x.w;
    float s5 = m_->x.z * m_->y.w - m_->y.z * m_->x.w;

    float c5 = m_->z.z * m_->w.w - m_->w.z * m_->z.w;
    float c4 = m_->z.y * m_->w.w - m_->w.y * m_->z.w;
    float c3 = m_->z.y * m_->w.z - m_->w.y * m_->z.z;
    float c2 = m_->z.x * m_->w.w - m_->w.x * m_->z.w;
    float c1 = m_->z.x * m_->w.z - m_->w.x * m_->z.z;
    float c0 = m_->z.x * m_->w.y - m_->w.x * m_->z.y;

    float det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
    if (det == 0.0f) {
        EGL_WARN("egl_m44_inv(): singular matrix\r\n");
        *res_ = egl_m44_identity();
        return;
    }
    float id = 1.0f / det;

    egl_mat44f r;
    r.x.x = (m_->y.y * c5 - m_->y.z * c4 + m_->y.w * c3) * id;
    r.x.y = (-m_->x.y * c5 + m_->x.z * c4 - m_->x.w * c3) * id;
    r.x.z = (m_->w.y * s5 - m_->w.z * s4 + m_->w.w * s3) * id;
    r.x.w = (-m_->z.y * s5 + m_->z.z * s4 - m_->z.w * s3) * id;

    r.y.x = (-m_->y.x * c5 + m_->y.z * c2 - m_->y.w * c1) * id;
    r.y.y = (m_->x.x * c5 - m_->x.z * c2 + m_->x.w * c1) * id;
    r.y.z = (-m_->w.x * s5 + m_->w.z * s2 - m_->w.w * s1) * id;
    r.y.w = (m_->z.x * s5 - m_->z.z * s2 + m_->z.w * s1) * id;

    r.z.x = (m_->y.x * c4 - m_->y.y * c2 + m_->y.w * c0) * id;
    r.z.y = (-m_->x.x * c4 + m_->x.y * c2 - m_->x.w * c0) * id;
    r.z.z = (m_->w.x * s4 - m_->w.y * s2 + m_->w.w * s0) * id;
    r.z.w = (-m_->z.x * s4 + m_->z.y * s2 - m_->z.w * s0) * id;

    r.w.x = (-m_->y.x * c3 + m_->y.y * c1 - m_->y.z * c0) * id;
    r.w.y = (m_->x.x * c3 - m_->x.y * c1 + m_->x.z * c0) * id;
    r.w.z = (-m_->w.x * s3 + m_->w.y * s1 - m_->w.z * s0) * id;
    r.w.w = (m_->z.x * s3 - m_->z.y * s1 + m_->z.z * s0) * id;
    *res_ = r;
}
//----------------------------------------------------------------------------

//============================================================================
// mat33 rotation setup
//============================================================================
void egl_m33_set_rotation_xyz(egl_mat33f* res_, float x_, float y_, float z_)
{
    float sx, cx, sy, cy, sz, cz;
    egl_sincos(&sx, &cx, x_);
    egl_sincos(&sy, &cy, y_);
    egl_sincos(&sz, &cz, z_);
    res_->x = EGL_V3(cy * cz, cy * sz, -sy);
    res_->y = EGL_V3(sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy);
    res_->z = EGL_V3(cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy);
}
//----

void egl_m33_set_rotation_zyx(egl_mat33f* res_, float x_, float y_, float z_)
{
    float sx, cx, sy, cy, sz, cz;
    egl_sincos(&sx, &cx, x_);
    egl_sincos(&sy, &cy, y_);
    egl_sincos(&sz, &cz, z_);
    res_->x = EGL_V3(cz * cy, sz * cx + cz * sy * sx, sz * sx - cz * sy * cx);
    res_->y = EGL_V3(-sz * cy, cz * cx - sz * sy * sx, cz * sx + sz * sy * cx);
    res_->z = EGL_V3(sy, -cy * sx, cy * cx);
}
//----------------------------------------------------------------------------

//============================================================================
// tform3
//============================================================================
void egl_tf3_mul(egl_tform3f* res_, const egl_tform3f* t0_, const egl_tform3f* t1_)
{
    egl_tform3f r;
    r.x = EGL_V4(t0_->x.x * t1_->x.x + t0_->x.y * t1_->y.x + t0_->x.z * t1_->z.x,
                 t0_->x.x * t1_->x.y + t0_->x.y * t1_->y.y + t0_->x.z * t1_->z.y,
                 t0_->x.x * t1_->x.z + t0_->x.y * t1_->y.z + t0_->x.z * t1_->z.z,
                 t0_->x.w * t1_->x.x + t0_->y.w * t1_->y.x + t0_->z.w * t1_->z.x + t1_->x.w);
    r.y = EGL_V4(t0_->y.x * t1_->x.x + t0_->y.y * t1_->y.x + t0_->y.z * t1_->z.x,
                 t0_->y.x * t1_->x.y + t0_->y.y * t1_->y.y + t0_->y.z * t1_->z.y,
                 t0_->y.x * t1_->x.z + t0_->y.y * t1_->y.z + t0_->y.z * t1_->z.z,
                 t0_->x.w * t1_->x.y + t0_->y.w * t1_->y.y + t0_->z.w * t1_->z.y + t1_->y.w);
    r.z = EGL_V4(t0_->z.x * t1_->x.x + t0_->z.y * t1_->y.x + t0_->z.z * t1_->z.x,
                 t0_->z.x * t1_->x.y + t0_->z.y * t1_->y.y + t0_->z.z * t1_->z.y,
                 t0_->z.x * t1_->x.z + t0_->z.y * t1_->y.z + t0_->z.z * t1_->z.z,
                 t0_->x.w * t1_->x.z + t0_->y.w * t1_->y.z + t0_->z.w * t1_->z.z + t1_->z.w);
    *res_ = r;
}
//----

void egl_tf3_mul_m44(egl_mat44f* res_, const egl_tform3f* t_, const egl_mat44f* m_)
{
    egl_mat44f r;
    r.x = EGL_V4(t_->x.x * m_->x.x + t_->x.y * m_->y.x + t_->x.z * m_->z.x,
                 t_->x.x * m_->x.y + t_->x.y * m_->y.y + t_->x.z * m_->z.y,
                 t_->x.x * m_->x.z + t_->x.y * m_->y.z + t_->x.z * m_->z.z,
                 t_->x.x * m_->x.w + t_->x.y * m_->y.w + t_->x.z * m_->z.w);
    r.y = EGL_V4(t_->y.x * m_->x.x + t_->y.y * m_->y.x + t_->y.z * m_->z.x,
                 t_->y.x * m_->x.y + t_->y.y * m_->y.y + t_->y.z * m_->z.y,
                 t_->y.x * m_->x.z + t_->y.y * m_->y.z + t_->y.z * m_->z.z,
                 t_->y.x * m_->x.w + t_->y.y * m_->y.w + t_->y.z * m_->z.w);
    r.z = EGL_V4(t_->z.x * m_->x.x + t_->z.y * m_->y.x + t_->z.z * m_->z.x,
                 t_->z.x * m_->x.y + t_->z.y * m_->y.y + t_->z.z * m_->z.y,
                 t_->z.x * m_->x.z + t_->z.y * m_->y.z + t_->z.z * m_->z.z,
                 t_->z.x * m_->x.w + t_->z.y * m_->y.w + t_->z.z * m_->z.w);
    r.w = EGL_V4(t_->x.w * m_->x.x + t_->y.w * m_->y.x + t_->z.w * m_->z.x + m_->w.x,
                 t_->x.w * m_->x.y + t_->y.w * m_->y.y + t_->z.w * m_->z.y + m_->w.y,
                 t_->x.w * m_->x.z + t_->y.w * m_->y.z + t_->z.w * m_->z.z + m_->w.z,
                 t_->x.w * m_->x.w + t_->y.w * m_->y.w + t_->z.w * m_->z.w + m_->w.w);
    *res_ = r;
}
//----

void egl_m44_mul_tf3(egl_mat44f* res_, const egl_mat44f* m_, const egl_tform3f* t_)
{
    egl_mat44f r;
    r.x = EGL_V4(m_->x.x * t_->x.x + m_->x.y * t_->y.x + m_->x.z * t_->z.x + m_->x.w * t_->x.w,
                 m_->x.x * t_->x.y + m_->x.y * t_->y.y + m_->x.z * t_->z.y + m_->x.w * t_->y.w,
                 m_->x.x * t_->x.z + m_->x.y * t_->y.z + m_->x.z * t_->z.z + m_->x.w * t_->z.w,
                 m_->x.w);
    r.y = EGL_V4(m_->y.x * t_->x.x + m_->y.y * t_->y.x + m_->y.z * t_->z.x + m_->y.w * t_->x.w,
                 m_->y.x * t_->x.y + m_->y.y * t_->y.y + m_->y.z * t_->z.y + m_->y.w * t_->y.w,
                 m_->y.x * t_->x.z + m_->y.y * t_->y.z + m_->y.z * t_->z.z + m_->y.w * t_->z.w,
                 m_->y.w);
    r.z = EGL_V4(m_->z.x * t_->x.x + m_->z.y * t_->y.x + m_->z.z * t_->z.x + m_->z.w * t_->x.w,
                 m_->z.x * t_->x.y + m_->z.y * t_->y.y + m_->z.z * t_->z.y + m_->z.w * t_->y.w,
                 m_->z.x * t_->x.z + m_->z.y * t_->y.z + m_->z.z * t_->z.z + m_->z.w * t_->z.w,
                 m_->z.w);
    r.w = EGL_V4(m_->w.x * t_->x.x + m_->w.y * t_->y.x + m_->w.z * t_->z.x + m_->w.w * t_->x.w,
                 m_->w.x * t_->x.y + m_->w.y * t_->y.y + m_->w.z * t_->z.y + m_->w.w * t_->y.w,
                 m_->w.x * t_->x.z + m_->w.y * t_->y.z + m_->w.z * t_->z.z + m_->w.w * t_->z.w,
                 m_->w.w);
    *res_ = r;
}
//----

void egl_tf3_inv(egl_tform3f* res_, const egl_tform3f* t_)
{
    // calculate determinant
    float d = t_->x.x * (t_->y.y * t_->z.z - t_->y.z * t_->z.y) +
              t_->y.x * (t_->z.y * t_->x.z - t_->z.z * t_->x.y) +
              t_->z.x * (t_->x.y * t_->y.z - t_->x.z * t_->y.y);
    if (d == 0.0f) {
        EGL_WARN("egl_tf3_inv(): singular transform\r\n");
        egl_mem_zero(res_, sizeof(*res_));
        return;
    }

    // calculate inverse
    egl_mat33f m;
    m.x = EGL_V3((t_->y.y * t_->z.z - t_->y.z * t_->z.y), (t_->x.z * t_->z.y - t_->x.y * t_->z.z), (t_->x.y * t_->y.z - t_->x.z * t_->y.y));
    m.y = EGL_V3((t_->y.z * t_->z.x - t_->y.x * t_->z.z), (t_->x.x * t_->z.z - t_->x.z * t_->z.x), (t_->x.z * t_->y.x - t_->x.x * t_->y.z));
    m.z = EGL_V3((t_->y.x * t_->z.y - t_->y.y * t_->z.x), (t_->x.y * t_->z.x - t_->x.x * t_->z.y), (t_->x.x * t_->y.y - t_->x.y * t_->y.x));
    float rd = 1.0f / d;
    m.x = egl_v3_muls(m.x, rd);
    m.y = egl_v3_muls(m.y, rd);
    m.z = egl_v3_muls(m.z, rd);

    egl_vec3f pos = egl_tf3_translation(t_);
    egl_vec3f tpos;
    tpos.x = -(pos.x * m.x.x + pos.y * m.y.x + pos.z * m.z.x);
    tpos.y = -(pos.x * m.x.y + pos.y * m.y.y + pos.z * m.z.y);
    tpos.z = -(pos.x * m.x.z + pos.y * m.y.z + pos.z * m.z.z);
    *res_     = egl_tf3_make(&m, tpos);
}
//----

void egl_tf3_orthonormalize(egl_tform3f* t_)
{
    egl_vec3f x = egl_v3_unit(egl_tf3_x_axis(t_));
    egl_vec3f y = egl_v3_unit(egl_v3_cross(egl_tf3_z_axis(t_), x));
    egl_vec3f z = egl_v3_cross(x, y);
    t_->x.x = x.x; t_->x.y = x.y; t_->x.z = x.z;
    t_->y.x = y.x; t_->y.y = y.y; t_->y.z = y.z;
    t_->z.x = z.x; t_->z.y = z.y; t_->z.z = z.z;
}
//----------------------------------------------------------------------------

//============================================================================
// projection matrices
//============================================================================
void egl_m44_perspective(egl_mat44f* res_, float fov_width_, float aspect_ratio_, float near_, float far_)
{
    EGL_ASSERT(near_ >= 0.0f);
    EGL_ASSERT(far_ > near_);
    EGL_ASSERT(fov_width_ < EGL_PI);
    float q = far_ * egl_rcp(far_ - near_);
    float b = 0.0f;
    float w = 1.0f / tanf(fov_width_ * 0.5f);  // cot(fov/2)
    float h = w * aspect_ratio_;
    *res_   = EGL_M44(w, 0.0f, 0.0f, 0.0f,
                    0.0f, h, 0.0f, 0.0f,
                    0.0f, 0.0f, b + q, 1.0f,
                    0.0f, 0.0f, -q * near_, 0.0f);
}
//----

void egl_m44_orthogonal(egl_mat44f* res_, float width_, float aspect_ratio_, float near_, float far_)
{
    EGL_ASSERT(width_ > 0.0f);
    EGL_ASSERT(far_ > near_);
    float q = egl_rcp(far_ - near_);
    float w = 2.0f * egl_rcp(width_);
    float h = w * aspect_ratio_;
    *res_   = EGL_M44(w, 0.0f, 0.0f, 0.0f,
                    0.0f, h, 0.0f, 0.0f,
                    0.0f, 0.0f, q, 0.0f,
                    0.0f, 0.0f, -q * near_, 1.0f);
}
//----------------------------------------------------------------------------

//============================================================================
// sphere_screen_extents
//============================================================================
// Exact screen extents [left, bottom, right, top] in normalized screen
// coordinates [-1, 1] for a sphere in view space (see
// "2D Polyhedral Bounds of a Clipped Perspective-Projected 3D Sphere").
egl_vec4f egl_sphere_screen_extents(egl_vec3f pos_, float rad_, const egl_mat44f* v2p_)
{
    egl_vec4f res;
    float     r2 = rad_ * rad_, d = pos_.z * rad_;

    float hv = sqrtf(pos_.x * pos_.x + pos_.z * pos_.z - r2);
    float ha = pos_.x * hv, hb = pos_.x * rad_, hc = pos_.z * hv;
    res.x    = (ha - d) * v2p_->x.x / (hc + hb);  // left
    res.z    = (ha + d) * v2p_->x.x / (hc - hb);  // right

    float vv = sqrtf(pos_.y * pos_.y + pos_.z * pos_.z - r2);
    float va = pos_.y * vv, vb = pos_.y * rad_, vc = pos_.z * vv;
    res.y    = (va - d) * v2p_->y.y / (vc + vb);  // bottom
    res.w    = (va + d) * v2p_->y.y / (vc - vb);  // top
    return res;
}
//----------------------------------------------------------------------------

//============================================================================
// quantized 3d frame helpers
//============================================================================
egl_vec3f egl_oct2x1_to_vec3(egl_vec2f oct_)
{
    float x = oct_.y + 1.0f - egl_abs_f(oct_.x);
    float y = oct_.y - 1.0f + egl_abs_f(oct_.x);
    float t = egl_abs_f(x) + egl_abs_f(y) - 2.0f;
    return egl_v3_unit(EGL_V3(x, y, oct_.x < 0.0f ? -t : t));
}
//----

egl_vec3f egl_dequantize_mat33z_32(uint32_t qrot_)
{
    egl_vec2f oct;
    oct.x = (float)(qrot_ & 2047u) * (4.0f / 2047.0f) - 2.0f;
    oct.y = (float)((qrot_ >> 11) & 1023u) * (2.0f / 1023.0f) - 1.0f;
    return egl_oct2x1_to_vec3(oct);
}
//----

egl_mat33f egl_dequantize_mat33_32(uint32_t qrot_)
{
    egl_mat33f res;
    res.z = egl_dequantize_mat33z_32(qrot_);

    float sa, ca;
    egl_sincos(&sa, &ca, ((float)(qrot_ >> 22) * (2.0f / 1023.0f) - 1.0f) * EGL_PI);
    egl_vec3f h = egl_v3_add(res.z, EGL_V3(0.0f, 0.0f, 1.0f));
    float     a = 2.0f * egl_rcp_z(egl_v3_norm2(h)) * (-h.x * ca - h.y * sa);
    res.x       = egl_v3_add(egl_v3_muls(h, a), EGL_V3(ca, sa, 0.0f));
    res.y       = egl_v3_cross(res.z, (qrot_ & 0x200000u) ? egl_v3_neg(res.x) : res.x);
    return res;
}
//----

void egl_unpack_s1_vec3(egl_vec3f* res_, const int8_t v_[3])
{
    res_->x = (float)v_[0] * (1.0f / 127.0f);
    res_->y = (float)v_[1] * (1.0f / 127.0f);
    res_->z = (float)v_[2] * (1.0f / 127.0f);
}
//----------------------------------------------------------------------------

//============================================================================
// camera
//============================================================================
void egl_cam_init(egl_cameraf* c_)
{
    c_->view_to_proj = egl_m44_identity();
    c_->view_to_world = egl_tf3_identity();
    c_->near_plane    = 0.0f;
    c_->far_plane     = 1.0f;
    egl_cam_update(c_);
}
//----

void egl_cam_set_view_to_proj(egl_cameraf* c_, const egl_mat44f* m_, float near_, float far_)
{
    c_->view_to_proj = *m_;
    c_->near_plane   = near_;
    c_->far_plane    = far_;
    egl_cam_update(c_);
}
//----

void egl_cam_set_view_to_world(egl_cameraf* c_, const egl_tform3f* t_)
{
    c_->view_to_world = *t_;
    egl_cam_update(c_);
}
//----

void egl_cam_set(egl_cameraf* c_, const egl_mat44f* view_to_proj_, const egl_tform3f* view_to_world_, float near_, float far_)
{
    c_->view_to_proj  = *view_to_proj_;
    c_->view_to_world = *view_to_world_;
    c_->near_plane    = near_;
    c_->far_plane     = far_;
    egl_cam_update(c_);
}
//----

void egl_cam_update(egl_cameraf* c_)
{
    egl_m44_inv(&c_->proj_to_view, &c_->view_to_proj);
    egl_tf3_inv(&c_->world_to_view, &c_->view_to_world);
    egl_tf3_mul_m44(&c_->world_to_proj, &c_->world_to_view, &c_->view_to_proj);
    egl_m44_mul_tf3(&c_->proj_to_world, &c_->proj_to_view, &c_->view_to_world);
}
//----------------------------------------------------------------------------
