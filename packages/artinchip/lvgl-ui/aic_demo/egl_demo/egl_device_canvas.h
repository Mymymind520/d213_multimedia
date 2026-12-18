//============================================================================
// EmberGL-C <-> LVGL canvas adapter
//
// EGL normally renders into a display panel through a small "lcd bus". This
// adapter instead renders into an arbitrary 32bpp frame buffer, which is what
// an LVGL canvas owns (lv_canvas_set_buffer()/lv_canvas_set_draw_buf()).
//
// The adapter is deliberately free of any LVGL dependency: it only needs a
// pixel pointer, a stride, a size and a pixel format, so it can be reused for
// any memory buffer (LVGL canvas, a full screen frame buffer, a file dump...).
//============================================================================

#ifndef EGL_DEVICE_CANVAS_H
#define EGL_DEVICE_CANVAS_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_device.h"

//============================================================================
// egl_graphics_device_canvas
//============================================================================
typedef struct egl_graphics_device_canvas {
    egl_graphics_device     base;  // must be the first member
    egl_graphics_device_ops ops;   // per instance: holds size/format of the canvas
    uint8_t*                fb;    // canvas pixel buffer (top-left origin)
    uint32_t                stride; // distance between two scanlines, in bytes
    uint16_t                width, height;
    void*                   tile_rt0;
    uint8_t                 tile_width, tile_height;
    uint8_t                 depth_pixel_size;
    uint8_t                 rt_pixel_sizes[rasterizer_max_rts];
} egl_graphics_device_canvas;

// Bind the device to a frame buffer. fmt_ has to describe the byte layout of
// the buffer (for an LVGL ARGB8888 / XRGB8888 canvas that is pixfmt_b8g8r8a8).
// Pass stride_ = 0 to get width*fmt_size. The device objects keeps the pointer,
// so the buffer has to stay valid while the device is used.
void egl_graphics_device_canvas_init(egl_graphics_device_canvas* dev_, void* fb_, uint32_t stride_,
                                     uint16_t width_, uint16_t height_, egl_pixel_format fmt_);

// Re-bind to another buffer/size without resetting the rasterizer (the caller
// still has to call egl_rasterizer_memory_init() again afterwards, because the
// tile layout depends on the frame buffer size).
void egl_graphics_device_canvas_set_target(egl_graphics_device_canvas* dev_, void* fb_, uint32_t stride_,
                                           uint16_t width_, uint16_t height_);

// Fill the whole canvas with a solid color (bypasses the rasterizer, useful as
// a background before immediate mode drawing).
void egl_graphics_device_canvas_clear(egl_graphics_device_canvas* dev_, uint8_t r_, uint8_t g_, uint8_t b_);

// True when the canvas device is ready to render (buffer + size bound).
EGL_INLINE uint8_t egl_graphics_device_canvas_is_valid(const egl_graphics_device_canvas* dev_)
{
    return (uint8_t)(dev_->fb != 0 && dev_->width != 0 && dev_->height != 0 && dev_->ops.fb_width != 0);
}
//----------------------------------------------------------------------------

#endif  // EGL_DEVICE_CANVAS_H
