//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Pixel formats.
//
// The C++ original uses "pixel<fmt>" template specializations with packed
// bit-fields. The C port stores the raw packed value and provides conversion
// functions that take the format as a runtime parameter. The most important
// formats (r5g6b5/b5g6r5/r8/r8g8b8a8/r32g32b32a32f) have hand written fast
// paths; the remaining formats share one table driven implementation.
//
// All conversions are pure integer math (shifts and masks), which is what the
// original bit-field based pixel implementation did as well.
//============================================================================

#ifndef EGL_PIXEL_H
#define EGL_PIXEL_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_color.h"

//============================================================================
// egl_pixel_format
//============================================================================
typedef enum egl_pixel_format {
    pixfmt_none = 0x00,
    // <8bpc formats
    pixfmt_r3g3b2 = 0x01,
    pixfmt_r5g6b5 = 0x02,
    pixfmt_b5g6r5 = 0x03,
    pixfmt_r5g5b5a1 = 0x04,
    pixfmt_r4g4b4a4 = 0x05,
    // 8bpc formats
    pixfmt_r8 = 0x10,
    pixfmt_r8g8 = 0x11,
    pixfmt_r8g8b8 = 0x12,
    pixfmt_b8g8r8 = 0x13,
    pixfmt_r8g8b8a8 = 0x14,
    pixfmt_b8g8r8a8 = 0x15,
    // 10-11bpc formats
    pixfmt_r11g11b10 = 0x20,
    pixfmt_r11g11b10f = 0x21,
    pixfmt_r10g10b10a2 = 0x22,
    pixfmt_r10g10b10a2f = 0x23,
    // 16bpc formats
    pixfmt_r16 = 0x30,
    pixfmt_r16f = 0x31,
    pixfmt_r16g16 = 0x32,
    pixfmt_r16g16f = 0x33,
    pixfmt_r16g16b16 = 0x34,
    pixfmt_r16g16b16f = 0x35,
    pixfmt_r16g16b16a16 = 0x36,
    pixfmt_r16g16b16a16f = 0x37,
    // 32bpc formats
    pixfmt_r32 = 0x40,
    pixfmt_r32f = 0x41,
    pixfmt_r32g32 = 0x42,
    pixfmt_r32g32f = 0x43,
    pixfmt_r32g32b32 = 0x44,
    pixfmt_r32g32b32f = 0x45,
    pixfmt_r32g32b32a32 = 0x46,
    pixfmt_r32g32b32a32f = 0x47
} egl_pixel_format;

//============================================================================
// raw pixel storage types (used for tile buffers / textures)
//============================================================================
typedef uint8_t egl_px_r3g3b2;
typedef uint16_t egl_px_r5g6b5;
typedef uint16_t egl_px_b5g6r5;
typedef uint16_t egl_px_r5g5b5a1;
typedef uint16_t egl_px_r4g4b4a4;
typedef uint8_t egl_px_r8;
typedef uint16_t egl_px_r8g8;
typedef struct egl_px_r8g8b8 { uint8_t r, g, b; } egl_px_r8g8b8;
typedef struct egl_px_b8g8r8 { uint8_t b, g, r; } egl_px_b8g8r8;
typedef uint32_t egl_px_r8g8b8a8;
typedef uint32_t egl_px_b8g8r8a8;
typedef uint32_t egl_px_r11g11b10;
typedef uint32_t egl_px_r11g11b10f;
typedef uint32_t egl_px_r10g10b10a2;
typedef uint32_t egl_px_r10g10b10a2f;
typedef uint16_t egl_px_r16;
typedef uint16_t egl_px_r16f;
typedef uint32_t egl_px_r16g16;
typedef uint32_t egl_px_r16g16f;
typedef struct egl_px_r16g16b16 { uint16_t r, g, b; } egl_px_r16g16b16;
typedef struct egl_px_r16g16b16f { uint16_t r, g, b; } egl_px_r16g16b16f;
typedef struct egl_px_r16g16b16a16 { uint16_t r, g, b, a; } egl_px_r16g16b16a16;
typedef struct egl_px_r16g16b16a16f { uint16_t r, g, b, a; } egl_px_r16g16b16a16f;
typedef uint32_t egl_px_r32;
typedef float egl_px_r32f;
typedef struct egl_px_r32g32 { uint32_t r, g; } egl_px_r32g32;
typedef struct egl_px_r32g32f { float r, g; } egl_px_r32g32f;
typedef struct egl_px_r32g32b32 { uint32_t r, g, b; } egl_px_r32g32b32;
typedef struct egl_px_r32g32b32f { float r, g, b; } egl_px_r32g32b32f;
typedef struct egl_px_r32g32b32a32 { uint32_t r, g, b, a; } egl_px_r32g32b32a32;
typedef struct egl_px_r32g32b32a32f { float r, g, b, a; } egl_px_r32g32b32a32f;

//============================================================================
// pixel format queries & conversions
//============================================================================
uint8_t egl_pixfmt_size(egl_pixel_format fmt_);   // bytes per pixel (0 for pixfmt_none)
uint8_t egl_pixfmt_is_float(egl_pixel_format fmt_);
uint8_t egl_pixfmt_has_alpha(egl_pixel_format fmt_);

// store to a pixel in the given format
void egl_px_set_rgba8(void* px_, egl_pixel_format fmt_, uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_);
void egl_px_set_rgbaf(void* px_, egl_pixel_format fmt_, float r_, float g_, float b_, float a_);

// load from a pixel in the given format
void egl_px_get_rgba8(const void* px_, egl_pixel_format fmt_, uint8_t rgba_[4]);
void egl_px_get_rgbaf(const void* px_, egl_pixel_format fmt_, egl_color_rgbaf* c_);

// copy a pixel between formats (same rounding rules as pixel<dst>=pixel<src>)
void egl_px_copy(void* dst_, egl_pixel_format dst_fmt_, const void* src_, egl_pixel_format src_fmt_);

// bilinear blend of 4 texels of src_fmt into one pixel of dst_fmt.
// wu1_/wv1_ are 7-bit weights (0..127) for the u+1/v+1 texels, matching the
// integer bilinear blend of the original C++ sampler.
void egl_px_blend_bilinear(void* dst_px_, egl_pixel_format dst_fmt_,
                           const void* p00_, const void* p01_, const void* p10_, const void* p11_,
                           egl_pixel_format src_fmt_, uint8_t wu1_, uint8_t wv1_);

// write a single component (0=R, 1=G, 2=B, 3=A), value in [0, 65535]
void egl_px_set_comp(void* px_, egl_pixel_format fmt_, uint8_t comp_, uint16_t value_);
// read a single component (0=R, 1=G, 2=B, 3=A), returns 16-bit value
uint16_t egl_px_get_comp(const void* px_, egl_pixel_format fmt_, uint8_t comp_);

// half float conversion helpers
float egl_half_to_float(uint16_t h_);
uint16_t egl_float_to_half(float f_);
//----------------------------------------------------------------------------

#endif  // EGL_PIXEL_H
