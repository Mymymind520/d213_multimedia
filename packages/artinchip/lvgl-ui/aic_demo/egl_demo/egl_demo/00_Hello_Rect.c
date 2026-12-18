//============================================================================
// EmberGL-C example 00: Hello Rect
//
// C port of the original 00_Hello_Rect/src/app.cpp
//
// Draws two rectangles in the middle of the display using the immediate mode
// draw_rect() function and a custom pixel shader.
//============================================================================

#include "egl_device_lib.h"

//------------------------------------------------------------------------------
// test_shader
//
// Pixel shader executed for every rectangle pixel. The shader receives the
// rectangle origin and the animation frame counter. Because the shader writes
// through set_rgba8() the result is converted to the native display pixel format
// automatically, so the same shader works with any graphics device.
//------------------------------------------------------------------------------
typedef struct test_shader {
    int16_t x, y;
    uint8_t frame;
} test_shader;

static void test_shader_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const test_shader* s = (const test_shader*)state_;
    egl_px_set_rgba8(dst_px_, dst_fmt_,
                     (uint8_t)((uint8_t)(x_ - s->x) * 2),  /* R */
                     (uint8_t)((uint8_t)(y_ - s->y) * 2),  /* G */
                     s->frame,                             /* B */
                     0);
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    static egl_gfx_device_t s_gfx_device;

    // Draw a rectangle of width rect_width and height rect_height in the middle
    // of the display with draw_rect(), which clips to the screen bounds. If the
    // rectangle is guaranteed to be inside the display you can use the slightly
    // faster fast_draw_rect() instead.
    uint8_t s_frame = 0;
    enum { rect_width = 70, rect_height = 70 };

    int16_t x  = EGL_FB_WIDTH / 2 - rect_width / 2;
    int16_t y  = EGL_FB_HEIGHT / 2 - rect_height / 2;
    int16_t x1 = EGL_FB_WIDTH / 2;
    int16_t x2 = EGL_FB_WIDTH / 2 - rect_width;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);

    while (1) {
        test_shader sh1;
        egl_ips     ips1;
        test_shader sh2;
        egl_ips     ips2;

        sh1.x     = x1;
        sh1.y     = y;
        sh1.frame = s_frame;
        ips1.exec  = test_shader_exec;
        ips1.state = &sh1;
        egl_graphics_device_draw_rect(&s_gfx_device, x1, y, rect_width, rect_height, &ips1);

        sh2.x     = x2;
        sh2.y     = y;
        sh2.frame = (uint8_t)(255 - s_frame);
        ips2.exec  = test_shader_exec;
        ips2.state = &sh2;
        egl_graphics_device_draw_rect(&s_gfx_device, x2, y, rect_width, rect_height, &ips2);

        s_frame += 1;
    }
    (void)x;
}
//----------------------------------------------------------------------------
