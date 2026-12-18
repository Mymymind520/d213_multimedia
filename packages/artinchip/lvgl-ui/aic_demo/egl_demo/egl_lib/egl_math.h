//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Vector / matrix / transform / camera math.
//
// The C++ original implements these with templates (vec2<T>, vec3<T>, mat44<T>,
// ...) for every scalar type. The C port provides the concrete float and
// integer types that the renderer and the examples need. Everything is
// "static inline" so the compiler can keep the vertex transform pipeline fast.
//
// Conventions (identical to the C++ original):
//   * matrices are row-major and vectors are row-vectors where it matters,
//     i.e. "v * m" transforms the vector v with the matrix m.
//   * mat33f*vec3f ("m * v") is the transposed (column vector) multiply.
//   * tform3f stores the 3x3 basis in x/y/z with the translation in .w.
//============================================================================

#ifndef EGL_MATH_H
#define EGL_MATH_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_core.h"

//============================================================================
// math constants
//============================================================================
#define EGL_PI 3.14159265358979323846f
#define EGL_TWO_PI 6.28318530717958647692f
#define EGL_PI_OVER_2 1.57079632679489661923f
#define EGL_DEG_TO_RAD 0.01745329251994329577f
#define EGL_RAD_TO_DEG 57.2957795130823208768f
#define EGL_EPSILON 1.192092896e-07f

//============================================================================
// scalar math
//============================================================================
EGL_FINLINE float egl_sqr(float v_) { return v_ * v_; }
EGL_FINLINE float egl_rcp(float v_) { return 1.0f / v_; }
EGL_FINLINE float egl_rcp_z(float v_) { return v_ != 0.0f ? 1.0f / v_ : 0.0f; }
EGL_FINLINE float egl_sqrt(float v_) { return sqrtf(v_); }
EGL_FINLINE float egl_rsqrt(float v_) { return 1.0f / sqrtf(v_); }
EGL_FINLINE float egl_lerp(float a_, float b_, float t_) { return a_ + (b_ - a_) * t_; }
EGL_FINLINE float egl_madd(float a_, float b_, float c_) { return a_ * b_ + c_; }
EGL_FINLINE float egl_min_f(float a_, float b_) { return a_ < b_ ? a_ : b_; }
EGL_FINLINE float egl_max_f(float a_, float b_) { return b_ < a_ ? a_ : b_; }
EGL_FINLINE int egl_sgn_i(float v_) { return (v_ > 0.0f) - (v_ < 0.0f); }
EGL_FINLINE float egl_ssat(float v_) { return v_ < -1.0f ? -1.0f : (v_ > 1.0f ? 1.0f : v_); }
EGL_FINLINE float egl_frc(float v_) { return v_ - floorf(v_); }
EGL_FINLINE float egl_cycle1(float v_) { float f = egl_frc(v_); return f < 0.0f ? f + 1.0f : f; }

EGL_FINLINE void egl_sincos(float* sin_, float* cos_, float v_)
{
    *sin_ = sinf(v_);
    *cos_ = cosf(v_);
}

//============================================================================
// vec2f
//============================================================================
typedef struct egl_vec2f {
    float x, y;
} egl_vec2f;

typedef struct egl_vec3f {
    float x, y, z;
} egl_vec3f;

typedef struct egl_vec4f {
    float x, y, z, w;
} egl_vec4f;

typedef struct egl_vec2i16 {
    int16_t x, y;
} egl_vec2i16;

typedef struct egl_vec2u16 {
    uint16_t x, y;
} egl_vec2u16;

typedef struct egl_vec2u8 {
    uint8_t x, y;
} egl_vec2u8;

typedef struct egl_vec2i32 {
    int32_t x, y;
} egl_vec2i32;

typedef struct egl_vec3i32 {
    int32_t x, y, z;
} egl_vec3i32;

typedef struct egl_vec3i16 {
    int16_t x, y, z;
} egl_vec3i16;

// compound literal helpers (keep the example code close to the C++ original)
#define EGL_V2(x__, y__) ((egl_vec2f){(x__), (y__)})
#define EGL_V3(x__, y__, z__) ((egl_vec3f){(x__), (y__), (z__)})
#define EGL_V4(x__, y__, z__, w__) ((egl_vec4f){(x__), (y__), (z__), (w__)})
#define EGL_V2U16(x__, y__) ((egl_vec2u16){(uint16_t)(x__), (uint16_t)(y__)})

//------------------------------------------------------------------------------
// vec2f ops
EGL_FINLINE egl_vec2f egl_v2_make(float x_, float y_) { egl_vec2f v; v.x = x_; v.y = y_; return v; }
EGL_FINLINE egl_vec2f egl_v2_splat(float s_) { egl_vec2f v; v.x = v.y = s_; return v; }
EGL_FINLINE egl_vec2f egl_v2_add(egl_vec2f a_, egl_vec2f b_) { egl_vec2f v; v.x = a_.x + b_.x; v.y = a_.y + b_.y; return v; }
EGL_FINLINE egl_vec2f egl_v2_sub(egl_vec2f a_, egl_vec2f b_) { egl_vec2f v; v.x = a_.x - b_.x; v.y = a_.y - b_.y; return v; }
EGL_FINLINE egl_vec2f egl_v2_neg(egl_vec2f a_) { egl_vec2f v; v.x = -a_.x; v.y = -a_.y; return v; }
EGL_FINLINE egl_vec2f egl_v2_mul(egl_vec2f a_, egl_vec2f b_) { egl_vec2f v; v.x = a_.x * b_.x; v.y = a_.y * b_.y; return v; }
EGL_FINLINE egl_vec2f egl_v2_muls(egl_vec2f a_, float s_) { egl_vec2f v; v.x = a_.x * s_; v.y = a_.y * s_; return v; }
EGL_FINLINE float egl_v2_dot(egl_vec2f a_, egl_vec2f b_) { return a_.x * b_.x + a_.y * b_.y; }
EGL_FINLINE float egl_v2_norm2(egl_vec2f a_) { return a_.x * a_.x + a_.y * a_.y; }
EGL_FINLINE float egl_v2_norm(egl_vec2f a_) { return sqrtf(egl_v2_norm2(a_)); }
EGL_FINLINE egl_vec2f egl_v2_unit(egl_vec2f a_)
{
    float rn = egl_v2_norm2(a_);
    rn       = rn > 0.0f ? 1.0f / sqrtf(rn) : 0.0f;
    return egl_v2_muls(a_, rn);
}
EGL_FINLINE egl_vec2f egl_v2_lerp(egl_vec2f a_, egl_vec2f b_, float t_)
{
    egl_vec2f v;
    v.x = egl_lerp(a_.x, b_.x, t_);
    v.y = egl_lerp(a_.y, b_.y, t_);
    return v;
}
EGL_FINLINE egl_vec2f egl_v2_sat(egl_vec2f a_) { egl_vec2f v; v.x = egl_sat(a_.x); v.y = egl_sat(a_.y); return v; }

//------------------------------------------------------------------------------
// vec3f ops
EGL_FINLINE egl_vec3f egl_v3_make(float x_, float y_, float z_) { egl_vec3f v; v.x = x_; v.y = y_; v.z = z_; return v; }
EGL_FINLINE egl_vec3f egl_v3_splat(float s_) { egl_vec3f v; v.x = v.y = v.z = s_; return v; }
EGL_FINLINE egl_vec3f egl_v3_from_v4(egl_vec4f a_) { egl_vec3f v; v.x = a_.x; v.y = a_.y; v.z = a_.z; return v; }
EGL_FINLINE egl_vec4f egl_v4_from_v3(egl_vec3f a_, float w_) { egl_vec4f v; v.x = a_.x; v.y = a_.y; v.z = a_.z; v.w = w_; return v; }
EGL_FINLINE egl_vec3f egl_v3_add(egl_vec3f a_, egl_vec3f b_) { egl_vec3f v; v.x = a_.x + b_.x; v.y = a_.y + b_.y; v.z = a_.z + b_.z; return v; }
EGL_FINLINE egl_vec3f egl_v3_sub(egl_vec3f a_, egl_vec3f b_) { egl_vec3f v; v.x = a_.x - b_.x; v.y = a_.y - b_.y; v.z = a_.z - b_.z; return v; }
EGL_FINLINE egl_vec3f egl_v3_neg(egl_vec3f a_) { egl_vec3f v; v.x = -a_.x; v.y = -a_.y; v.z = -a_.z; return v; }
EGL_FINLINE egl_vec3f egl_v3_mul(egl_vec3f a_, egl_vec3f b_) { egl_vec3f v; v.x = a_.x * b_.x; v.y = a_.y * b_.y; v.z = a_.z * b_.z; return v; }
EGL_FINLINE egl_vec3f egl_v3_muls(egl_vec3f a_, float s_) { egl_vec3f v; v.x = a_.x * s_; v.y = a_.y * s_; v.z = a_.z * s_; return v; }
EGL_FINLINE egl_vec3f egl_v3_madd(egl_vec3f a_, float s_, float t_) { egl_vec3f v; v.x = a_.x * s_ + t_; v.y = a_.y * s_ + t_; v.z = a_.z * s_ + t_; return v; }
EGL_FINLINE float egl_v3_dot(egl_vec3f a_, egl_vec3f b_) { return a_.x * b_.x + a_.y * b_.y + a_.z * b_.z; }
EGL_FINLINE float egl_v3_norm2(egl_vec3f a_) { return a_.x * a_.x + a_.y * a_.y + a_.z * a_.z; }
EGL_FINLINE float egl_v3_norm(egl_vec3f a_) { return sqrtf(egl_v3_norm2(a_)); }
EGL_FINLINE egl_vec3f egl_v3_cross(egl_vec3f a_, egl_vec3f b_)
{
    egl_vec3f v;
    v.x = a_.y * b_.z - a_.z * b_.y;
    v.y = a_.z * b_.x - a_.x * b_.z;
    v.z = a_.x * b_.y - a_.y * b_.x;
    return v;
}
EGL_FINLINE egl_vec3f egl_v3_abs(egl_vec3f a_)
{
    egl_vec3f v;
    v.x = a_.x < 0.0f ? -a_.x : a_.x;
    v.y = a_.y < 0.0f ? -a_.y : a_.y;
    v.z = a_.z < 0.0f ? -a_.z : a_.z;
    return v;
}
EGL_FINLINE egl_vec3f egl_v3_unit(egl_vec3f a_)
{
    float rn = egl_v3_norm2(a_);
    rn       = rn > 0.0f ? 1.0f / sqrtf(rn) : 0.0f;
    return egl_v3_muls(a_, rn);
}
EGL_FINLINE egl_vec3f egl_v3_lerp(egl_vec3f a_, egl_vec3f b_, float t_)
{
    egl_vec3f v;
    v.x = egl_lerp(a_.x, b_.x, t_);
    v.y = egl_lerp(a_.y, b_.y, t_);
    v.z = egl_lerp(a_.z, b_.z, t_);
    return v;
}
EGL_FINLINE egl_vec3f egl_v3_sat(egl_vec3f a_)
{
    egl_vec3f v;
    v.x = egl_sat(a_.x);
    v.y = egl_sat(a_.y);
    v.z = egl_sat(a_.z);
    return v;
}

//------------------------------------------------------------------------------
// vec4f ops
EGL_FINLINE egl_vec4f egl_v4_make(float x_, float y_, float z_, float w_) { egl_vec4f v; v.x = x_; v.y = y_; v.z = z_; v.w = w_; return v; }
EGL_FINLINE egl_vec4f egl_v4_splat(float s_) { egl_vec4f v; v.x = v.y = v.z = v.w = s_; return v; }
EGL_FINLINE egl_vec4f egl_v4_add(egl_vec4f a_, egl_vec4f b_) { egl_vec4f v; v.x = a_.x + b_.x; v.y = a_.y + b_.y; v.z = a_.z + b_.z; v.w = a_.w + b_.w; return v; }
EGL_FINLINE egl_vec4f egl_v4_sub(egl_vec4f a_, egl_vec4f b_) { egl_vec4f v; v.x = a_.x - b_.x; v.y = a_.y - b_.y; v.z = a_.z - b_.z; v.w = a_.w - b_.w; return v; }
EGL_FINLINE egl_vec4f egl_v4_muls(egl_vec4f a_, float s_) { egl_vec4f v; v.x = a_.x * s_; v.y = a_.y * s_; v.z = a_.z * s_; v.w = a_.w * s_; return v; }
EGL_FINLINE float egl_v4_dot(egl_vec4f a_, egl_vec4f b_) { return a_.x * b_.x + a_.y * b_.y + a_.z * b_.z + a_.w * b_.w; }

//============================================================================
// mat33f / mat44f
//============================================================================
typedef struct egl_mat33f {
    egl_vec3f x, y, z;  // rows
} egl_mat33f;

typedef struct egl_mat44f {
    egl_vec4f x, y, z, w;  // rows
} egl_mat44f;

#define EGL_M33(m00__, m01__, m02__, m10__, m11__, m12__, m20__, m21__, m22__) \
    ((egl_mat33f){{(m00__), (m01__), (m02__)}, {(m10__), (m11__), (m12__)}, {(m20__), (m21__), (m22__)}})

#define EGL_M44(m00__, m01__, m02__, m03__, m10__, m11__, m12__, m13__, \
                m20__, m21__, m22__, m23__, m30__, m31__, m32__, m33__) \
    ((egl_mat44f){{(m00__), (m01__), (m02__), (m03__)},               \
                  {(m10__), (m11__), (m12__), (m13__)},               \
                  {(m20__), (m21__), (m22__), (m23__)},               \
                  {(m30__), (m31__), (m32__), (m33__)}})

EGL_INLINE egl_mat33f egl_m33_identity(void)
{
    return EGL_M33(1.0f, 0.0f, 0.0f,
                   0.0f, 1.0f, 0.0f,
                   0.0f, 0.0f, 1.0f);
}
//----

EGL_INLINE egl_mat44f egl_m44_identity(void)
{
    return EGL_M44(1.0f, 0.0f, 0.0f, 0.0f,
                   0.0f, 1.0f, 0.0f, 0.0f,
                   0.0f, 0.0f, 1.0f, 0.0f,
                   0.0f, 0.0f, 0.0f, 1.0f);
}
//----

// transform the vector by mat33f (column-vector convention: result=rows . v)
EGL_FINLINE egl_vec3f egl_m33_mul_v3(const egl_mat33f* m_, egl_vec3f v_)
{
    egl_vec3f r;
    r.x = egl_v3_dot(m_->x, v_);
    r.y = egl_v3_dot(m_->y, v_);
    r.z = egl_v3_dot(m_->z, v_);
    return r;
}
//----

// transform the vector by mat33f (row-vector convention: result=v . columns)
EGL_FINLINE egl_vec3f egl_v3_mul_m33(egl_vec3f v_, const egl_mat33f* m_)
{
    egl_vec3f r;
    r.x = v_.x * m_->x.x + v_.y * m_->y.x + v_.z * m_->z.x;
    r.y = v_.x * m_->x.y + v_.y * m_->y.y + v_.z * m_->z.y;
    r.z = v_.x * m_->x.z + v_.y * m_->y.z + v_.z * m_->z.z;
    return r;
}
//----

// 3x3 matrix by 3x3 matrix multiply (row-major, m0*m1)
EGL_INLINE egl_mat33f egl_m33_mul(const egl_mat33f* m0_, const egl_mat33f* m1_)
{
    egl_mat33f r;
    r.x = egl_v3_mul_m33(m0_->x, m1_);
    r.y = egl_v3_mul_m33(m0_->y, m1_);
    r.z = egl_v3_mul_m33(m0_->z, m1_);
    return r;
}
//----

// transform the 4d vector by mat44f (row-vector convention: result=v . columns)
EGL_FINLINE egl_vec4f egl_v4_mul_m44(egl_vec4f v_, const egl_mat44f* m_)
{
    egl_vec4f r;
    r.x = v_.x * m_->x.x + v_.y * m_->y.x + v_.z * m_->z.x + v_.w * m_->w.x;
    r.y = v_.x * m_->x.y + v_.y * m_->y.y + v_.z * m_->z.y + v_.w * m_->w.y;
    r.z = v_.x * m_->x.z + v_.y * m_->y.z + v_.z * m_->z.z + v_.w * m_->w.z;
    r.w = v_.x * m_->x.w + v_.y * m_->y.w + v_.z * m_->z.w + v_.w * m_->w.w;
    return r;
}
//----

// transform the 3d vector by mat44f, assuming w=1
EGL_FINLINE egl_vec3f egl_v3_mul_m44(egl_vec3f v_, const egl_mat44f* m_)
{
    egl_vec3f r;
    r.x = v_.x * m_->x.x + v_.y * m_->y.x + v_.z * m_->z.x + m_->w.x;
    r.y = v_.x * m_->x.y + v_.y * m_->y.y + v_.z * m_->z.y + m_->w.y;
    r.z = v_.x * m_->x.z + v_.y * m_->y.z + v_.z * m_->z.z + m_->w.z;
    return r;
}
//----

// 4x4 matrix by 4x4 matrix multiply
void egl_m44_mul(egl_mat44f* res_, const egl_mat44f* m0_, const egl_mat44f* m1_);
void egl_m44_inv(egl_mat44f* res_, const egl_mat44f* m_);
void egl_m44_transpose(egl_mat44f* res_, const egl_mat44f* m_);

// rotation matrix, angles in order Rx*Ry*Rz
void egl_m33_set_rotation_xyz(egl_mat33f* res_, float x_, float y_, float z_);
// rotation matrix, angles in order Rz*Ry*Rx
void egl_m33_set_rotation_zyx(egl_mat33f* res_, float x_, float y_, float z_);
// scale matrix
EGL_INLINE egl_mat33f egl_m33_scale(float s_)
{
    return EGL_M33(s_, 0.0f, 0.0f,
                   0.0f, s_, 0.0f,
                   0.0f, 0.0f, s_);
}
//----

// multiply every matrix element by a scalar
EGL_INLINE egl_mat33f egl_m33_muls(const egl_mat33f* m_, float s_)
{
    egl_mat33f r;
    r.x = egl_v3_muls(m_->x, s_);
    r.y = egl_v3_muls(m_->y, s_);
    r.z = egl_v3_muls(m_->z, s_);
    return r;
}

//============================================================================
// tform3f
//============================================================================
typedef struct egl_tform3f {
    egl_vec4f x, y, z;  // basis rows, translation in .w
} egl_tform3f;

EGL_INLINE egl_tform3f egl_tf3_identity(void)
{
    egl_tform3f t;
    t.x = EGL_V4(1.0f, 0.0f, 0.0f, 0.0f);
    t.y = EGL_V4(0.0f, 1.0f, 0.0f, 0.0f);
    t.z = EGL_V4(0.0f, 0.0f, 1.0f, 0.0f);
    return t;
}
//----

EGL_INLINE egl_tform3f egl_tf3_make(const egl_mat33f* rot_, egl_vec3f pos_)
{
    egl_tform3f t;
    t.x = EGL_V4(rot_->x.x, rot_->x.y, rot_->x.z, pos_.x);
    t.y = EGL_V4(rot_->y.x, rot_->y.y, rot_->y.z, pos_.y);
    t.z = EGL_V4(rot_->z.x, rot_->z.y, rot_->z.z, pos_.z);
    return t;
}
//----

EGL_INLINE egl_vec3f egl_tf3_translation(const egl_tform3f* t_)
{
    return EGL_V3(t_->x.w, t_->y.w, t_->z.w);
}
//----

EGL_INLINE egl_vec3f egl_tf3_x_axis(const egl_tform3f* t_) { return EGL_V3(t_->x.x, t_->x.y, t_->x.z); }
EGL_INLINE egl_vec3f egl_tf3_y_axis(const egl_tform3f* t_) { return EGL_V3(t_->y.x, t_->y.y, t_->y.z); }
EGL_INLINE egl_vec3f egl_tf3_z_axis(const egl_tform3f* t_) { return EGL_V3(t_->z.x, t_->z.y, t_->z.z); }

// vector * transform (assume w=1)
EGL_FINLINE egl_vec3f egl_v3_mul_tf3(egl_vec3f v_, const egl_tform3f* t_)
{
    egl_vec3f r;
    r.x = v_.x * t_->x.x + v_.y * t_->y.x + v_.z * t_->z.x + t_->x.w;
    r.y = v_.x * t_->x.y + v_.y * t_->y.y + v_.z * t_->z.y + t_->y.w;
    r.z = v_.x * t_->x.z + v_.y * t_->y.z + v_.z * t_->z.z + t_->z.w;
    return r;
}
//----

// transform * transform
void egl_tf3_mul(egl_tform3f* res_, const egl_tform3f* t0_, const egl_tform3f* t1_);
// transform * 4x4 matrix (used for object->world * world->proj)
void egl_tf3_mul_m44(egl_mat44f* res_, const egl_tform3f* t_, const egl_mat44f* m_);
// 4x4 matrix * transform
void egl_m44_mul_tf3(egl_mat44f* res_, const egl_mat44f* m_, const egl_tform3f* t_);
// inverse of the transform
void egl_tf3_inv(egl_tform3f* res_, const egl_tform3f* t_);
// orthonormalize
void egl_tf3_orthonormalize(egl_tform3f* t_);

//============================================================================
// projection matrices & helpers
//============================================================================
void egl_m44_perspective(egl_mat44f* res_, float fov_width_, float aspect_ratio_, float near_, float far_);
void egl_m44_orthogonal(egl_mat44f* res_, float width_, float aspect_ratio_, float near_, float far_);
egl_vec4f egl_sphere_screen_extents(egl_vec3f pos_, float rad_, const egl_mat44f* v2p_);

//============================================================================
// quantized 3d frame helpers (vertex TBN decoding)
//============================================================================
egl_vec3f egl_oct2x1_to_vec3(egl_vec2f oct_);            // 2d octahedron [-2,2]x[-1,1] -> unit vector
egl_mat33f egl_dequantize_mat33_32(uint32_t qrot_);      // 32b quantized frame -> left/right handed 3x3 rot
egl_vec3f egl_dequantize_mat33z_32(uint32_t qrot_);      // 32b quantized frame -> z-axis
void egl_unpack_s1_vec3(egl_vec3f* res_, const int8_t v_[3]);  // snorm8[3] -> [-1,1]

//============================================================================
// camera
//============================================================================
typedef struct egl_camera {
    egl_mat44f view_to_proj;
    egl_mat44f proj_to_view;
    egl_mat44f world_to_proj;
    egl_mat44f proj_to_world;
    egl_tform3f view_to_world;
    egl_tform3f world_to_view;
    float near_plane;
    float far_plane;
} egl_cameraf;

void egl_cam_init(egl_cameraf* c_);
void egl_cam_set_view_to_proj(egl_cameraf* c_, const egl_mat44f* m_, float near_, float far_);
void egl_cam_set_view_to_world(egl_cameraf* c_, const egl_tform3f* t_);
void egl_cam_set(egl_cameraf* c_, const egl_mat44f* view_to_proj_, const egl_tform3f* view_to_world_, float near_, float far_);
void egl_cam_update(egl_cameraf* c_);

EGL_INLINE egl_vec3f egl_cam_world_pos(const egl_cameraf* c_)
{
    return EGL_V3(c_->view_to_world.x.w, c_->view_to_world.y.w, c_->view_to_world.z.w);
}
EGL_INLINE egl_vec3f egl_cam_world_x(const egl_cameraf* c_) { return EGL_V3(c_->view_to_world.x.x, c_->view_to_world.x.y, c_->view_to_world.x.z); }
EGL_INLINE egl_vec3f egl_cam_world_y(const egl_cameraf* c_) { return EGL_V3(c_->view_to_world.y.x, c_->view_to_world.y.y, c_->view_to_world.y.z); }
EGL_INLINE egl_vec3f egl_cam_world_z(const egl_cameraf* c_) { return EGL_V3(c_->view_to_world.z.x, c_->view_to_world.z.y, c_->view_to_world.z.z); }
//----------------------------------------------------------------------------

#endif  // EGL_MATH_H
