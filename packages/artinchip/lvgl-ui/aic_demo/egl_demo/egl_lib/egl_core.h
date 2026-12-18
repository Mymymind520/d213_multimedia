//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// This is a plain C99 port of the EmberGL embedded graphics library. The port
// keeps the same rendering pipeline, memory layout and visual output as the
// original C++ implementation, but removes all C++ features (templates,
// namespaces, virtual functions, operator overloading) so that the library can
// be built by any C99 compiler and ported to other MCUs / platforms easily.
//
// Naming convention:
//   * every public symbol is prefixed with "egl_"
//   * types are lower case, e.g. egl_vec3f, egl_pixel_format
//   * hot, small helpers are "static inline" in headers
//   * rasterization, depth test and texture sampling use integer math
//     (fixed point where it improves speed) instead of floats
//============================================================================

#ifndef EGL_CORE_H
#define EGL_CORE_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

//============================================================================
// build configuration
//============================================================================
// define exactly one of these before including any egl header (default=EGL_DEBUG)
#if !defined(EGL_DEBUG) && !defined(EGL_RELEASE) && !defined(EGL_RETAIL)
#define EGL_DEBUG 1
#endif

#ifdef EGL_DEBUG
// debug build config
#define EGL_BUILDOP_ASSERTS 1     // asserts
#define EGL_BUILDOP_ASSERT_LOC 1  // assert locations (filename + line)
#define EGL_BUILDOP_ASSERT_PED 1  // pedantic asserts
#define EGL_BUILDOP_ERRORS 1      // errors
#define EGL_BUILDOP_WARNINGS 1    // warnings
#define EGL_BUILDOP_DEBUG_LOGS 1  // debug logging
#define EGL_BUILDOP_LOGS 1        // logging
#define EGL_BUILDOP_VERIFY_MSG 1  // verification messages
#elif defined(EGL_RELEASE)
// release build config
#define EGL_BUILDOP_ASSERTS 1
#define EGL_BUILDOP_ASSERT_LOC 0
#define EGL_BUILDOP_ASSERT_PED 0
#define EGL_BUILDOP_ERRORS 1
#define EGL_BUILDOP_WARNINGS 1
#define EGL_BUILDOP_DEBUG_LOGS 1
#define EGL_BUILDOP_LOGS 1
#define EGL_BUILDOP_VERIFY_MSG 1
#elif defined(EGL_RETAIL)
// retail build config
#define EGL_BUILDOP_ASSERTS 0
#define EGL_BUILDOP_ASSERT_LOC 0
#define EGL_BUILDOP_ASSERT_PED 0
#define EGL_BUILDOP_ERRORS 0
#define EGL_BUILDOP_WARNINGS 0
#define EGL_BUILDOP_DEBUG_LOGS 0
#define EGL_BUILDOP_LOGS 1
#define EGL_BUILDOP_VERIFY_MSG 1
#else
#error "Define EGL_DEBUG, EGL_RELEASE or EGL_RETAIL."
#endif

//============================================================================
// compiler abstraction
//============================================================================
#if defined(_MSC_VER)
#define EGL_COMPILER_MSVC 1
#elif defined(__clang__) || defined(__GNUC__)
#define EGL_COMPILER_GCC 1
#else
#define EGL_COMPILER_OTHER 1
#endif

#ifdef EGL_COMPILER_MSVC
#define EGL_INLINE static __inline
#define EGL_RESTRICT __restrict
#define EGL_ALIGN(v__) __declspec(align(v__))
#define EGL_SPRINTF(buf__, buf_size__, ...) sprintf_s(buf__, buf_size__, __VA_ARGS__)
#elif defined(EGL_COMPILER_GCC)
#define EGL_INLINE static inline
#define EGL_RESTRICT __restrict
#define EGL_ALIGN(v__) __attribute__((aligned(v__)))
#define EGL_SPRINTF(buf__, buf_size__, ...) snprintf(buf__, buf_size__, __VA_ARGS__)
#else
#define EGL_INLINE static inline
#define EGL_RESTRICT
#define EGL_ALIGN(v__)
#define EGL_SPRINTF(buf__, buf_size__, ...) sprintf(buf__, __VA_ARGS__)
#endif

// force-inline for the very hot helpers (rasterizer inner loop, pixel packing)
#ifdef EGL_COMPILER_MSVC
#define EGL_FINLINE static __forceinline
#elif defined(EGL_COMPILER_GCC)
#define EGL_FINLINE static inline __attribute__((always_inline))
#else
#define EGL_FINLINE static inline
#endif

//============================================================================
// static assert
//============================================================================
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L) && !defined(__cplusplus)
#define EGL_STATIC_ASSERT(e__) _Static_assert((e__), #e__)
#else
#define EGL_STATIC_ASSERT_HELPER_(e__, l__) typedef char egl_static_assert_##l__[(e__) ? 1 : -1]
#define EGL_STATIC_ASSERT_HELPER2_(e__, l__) EGL_STATIC_ASSERT_HELPER_(e__, l__)
#define EGL_STATIC_ASSERT(e__) EGL_STATIC_ASSERT_HELPER2_(e__, __LINE__)
#endif

//============================================================================
// logging
//============================================================================
#if EGL_BUILDOP_LOGS == 1
#ifdef EGL_LOG_CUSTOM
// user supplied EGL_LOG/EGL_LOGF (e.g. a UART that isn't retargeted to printf)
#else
#define EGL_LOG(msg__)                    \
    {                                     \
        fputs(msg__, stdout);             \
        fflush(stdout);                   \
    }
#define EGL_LOGF(...)                     \
    {                                     \
        printf(__VA_ARGS__);              \
        fflush(stdout);                   \
    }
#endif
#else
#define EGL_LOG(msg__) \
    {                  \
    }
#define EGL_LOGF(...) \
    {                 \
    }
#endif

#if EGL_BUILDOP_DEBUG_LOGS == 1
#define EGL_DEBUG_LOG(msg__) EGL_LOG(msg__)
#define EGL_DEBUG_LOGF(...) EGL_LOGF(__VA_ARGS__)
#else
#define EGL_DEBUG_LOG(msg__) \
    {                        \
    }
#define EGL_DEBUG_LOGF(...) \
    {                       \
    }
#endif

//============================================================================
// error handling
//============================================================================
void egl_abort(void);                                                         // halt execution (breakpoint on debug, reset loop on MCU)
void egl_assert_fail(const char* expr_, const char* file_, int line_);        // report failed assert and abort
void egl_error_fail(const char* msg_, const char* file_, int line_);          // report error and abort
void egl_warn_emit(const char* msg_, const char* file_, int line_);           // report a warning (no abort)

#if EGL_BUILDOP_ASSERTS == 1
#define EGL_ASSERT(e__)                                     \
    do {                                                    \
        if (!(e__))                                         \
            egl_assert_fail(#e__, __FILE__, __LINE__);      \
    } while (0)
#define EGL_ASSERT_MSG(e__, ...)                            \
    do {                                                    \
        if (!(e__)) {                                       \
            EGL_DEBUG_LOGF(__VA_ARGS__);                    \
            egl_assert_fail(#e__, __FILE__, __LINE__);      \
        }                                                   \
    } while (0)
#else
#define EGL_ASSERT(e__) \
    do {                \
    } while (0)
#define EGL_ASSERT_MSG(e__, ...) \
    do {                         \
    } while (0)
#endif

#if EGL_BUILDOP_ASSERT_PED == 1
#define EGL_ASSERT_PEDANTIC(e__) EGL_ASSERT(e__)
#else
#define EGL_ASSERT_PEDANTIC(e__) \
    do {                         \
    } while (0)
#endif

#if EGL_BUILDOP_WARNINGS == 1
#define EGL_WARN(msg__) egl_warn_emit(msg__, __FILE__, __LINE__)
#else
#define EGL_WARN(msg__) \
    do {                \
    } while (0)
#endif

#if EGL_BUILDOP_ERRORS == 1
#define EGL_ERROR(msg__) egl_error_fail(msg__, __FILE__, __LINE__)
#else
#define EGL_ERROR(msg__) \
    do {                 \
    } while (0)
#endif

#define EGL_ERROR_NOT_IMPL() EGL_ERROR("Functionality not implemented.\r\n")

#if EGL_BUILDOP_VERIFY_MSG == 1
#define EGL_VERIFY(e__)                                \
    do {                                               \
        if (!(e__))                                    \
            egl_assert_fail("check: " #e__, __FILE__, __LINE__); \
    } while (0)
#else
#define EGL_VERIFY(e__) \
    do {                \
        (void)(e__);    \
    } while (0)
#endif

//============================================================================
// memory management
//============================================================================
#define EGL_MEM_ALLOC(bytes__) malloc(bytes__)
#define EGL_MEM_FREE(ptr__) free(ptr__)

EGL_INLINE void egl_mem_copy(void* dst_, const void* src_, size_t num_bytes_)
{
    if (num_bytes_)
        memcpy(dst_, src_, num_bytes_);
}
//----

EGL_INLINE void egl_mem_move(void* dst_, const void* src_, size_t num_bytes_)
{
    if (num_bytes_)
        memmove(dst_, src_, num_bytes_);
}
//----

EGL_INLINE void egl_mem_zero(void* p_, size_t num_bytes_)
{
    if (num_bytes_)
        memset(p_, 0, num_bytes_);
}
//----

EGL_INLINE void egl_mem_set(void* p_, unsigned char c_, size_t num_bytes_)
{
    if (num_bytes_)
        memset(p_, c_, num_bytes_);
}

//============================================================================
// scalar helper functions (C has no templates, so typed versions are given)
//============================================================================
EGL_FINLINE int32_t egl_min_i32(int32_t a_, int32_t b_) { return a_ < b_ ? a_ : b_; }
EGL_FINLINE int32_t egl_max_i32(int32_t a_, int32_t b_) { return b_ < a_ ? a_ : b_; }
EGL_FINLINE int16_t egl_min_i16(int16_t a_, int16_t b_) { return a_ < b_ ? a_ : b_; }
EGL_FINLINE int16_t egl_max_i16(int16_t a_, int16_t b_) { return b_ < a_ ? a_ : b_; }
EGL_FINLINE uint16_t egl_min_u16(uint16_t a_, uint16_t b_) { return a_ < b_ ? a_ : b_; }
EGL_FINLINE uint16_t egl_max_u16(uint16_t a_, uint16_t b_) { return b_ < a_ ? a_ : b_; }
EGL_FINLINE uint8_t egl_min_u8(uint8_t a_, uint8_t b_) { return a_ < b_ ? a_ : b_; }
EGL_FINLINE uint8_t egl_max_u8(uint8_t a_, uint8_t b_) { return b_ < a_ ? a_ : b_; }
EGL_FINLINE size_t egl_max_size(size_t a_, size_t b_) { return b_ < a_ ? a_ : b_; }

EGL_FINLINE int32_t egl_abs_i32(int32_t v_) { return v_ < 0 ? -v_ : v_; }
EGL_FINLINE float egl_abs_f(float v_) { return v_ < 0.0f ? -v_ : v_; }

EGL_FINLINE int32_t egl_clamp_i32(int32_t v_, int32_t min_, int32_t max_)
{
    return v_ < min_ ? min_ : (max_ < v_ ? max_ : v_);
}
//----

EGL_FINLINE int16_t egl_clamp_i16(int16_t v_, int16_t min_, int16_t max_)
{
    return v_ < min_ ? min_ : (max_ < v_ ? max_ : v_);
}
//----

EGL_FINLINE uint16_t egl_clamp_u16(uint16_t v_, uint16_t min_, uint16_t max_)
{
    return v_ < min_ ? min_ : (max_ < v_ ? max_ : v_);
}
//----

EGL_FINLINE float egl_clamp_f(float v_, float min_, float max_)
{
    return v_ < min_ ? min_ : (max_ < v_ ? max_ : v_);
}
//----

EGL_FINLINE float egl_sat(float v_)
{
    return v_ < 0.0f ? 0.0f : (v_ > 1.0f ? 1.0f : v_);
}

//============================================================================
// 16.16 fixed point helpers (used by the integer rasterizer / texture sampler)
//============================================================================
typedef int32_t egl_fixed16;  // 16.16 signed fixed point
#define EGL_FX_SHIFT 16
#define EGL_FX_ONE ((egl_fixed16)(1 << EGL_FX_SHIFT))
#define EGL_FX(x__) ((egl_fixed16)((x__) * 65536.0f))
#define EGL_FX_TO_F(x__) ((float)(x__) * (1.0f / 65536.0f))

// multiply two 16.16 values (uses 64-bit intermediate, exact)
EGL_FINLINE egl_fixed16 egl_fx_mul(egl_fixed16 a_, egl_fixed16 b_)
{
    return (egl_fixed16)(((int64_t)a_ * (int64_t)b_) >> EGL_FX_SHIFT);
}
//----

// integer part
EGL_FINLINE int32_t egl_fx_int(egl_fixed16 v_)
{
    return v_ >> EGL_FX_SHIFT;
}
//----

// fractional part in [0, 1] as 16.16
EGL_FINLINE egl_fixed16 egl_fx_frac(egl_fixed16 v_)
{
    return v_ & 0xffff;
}
//----------------------------------------------------------------------------

//============================================================================
// misc
//============================================================================
typedef struct egl_version_str {
    char str[8];
} egl_version_str;

egl_version_str egl_bcd16_version_str(uint16_t version_);
//----------------------------------------------------------------------------

#endif  // EGL_CORE_H
