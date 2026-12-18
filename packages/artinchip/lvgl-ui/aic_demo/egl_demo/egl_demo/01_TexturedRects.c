//============================================================================
// EmberGL-C example 01: Textured Rects
//
// C port of the original 01_TexturedRects/src/app.cpp
//
// Cycles through a few textured rectangles with different sizes, scaling and
// texture address modes using the immediate mode draw_rect().
//============================================================================

#include "egl_device_lib.h"
#include "egl_texture.h"
#include "at_surf_f437_board_lcd.h"
#include "at_surf_f437_board_delay.h"

//------------------------------------------------------------------------------
// assets
//------------------------------------------------------------------------------
static const EGL_ALIGN(4) uint32_t s_ptx_smiley_data[] = {
#include "ptx_smiley.h"
};
static egl_texture s_tex_smiley;

//------------------------------------------------------------------------------
// test_shader
//
// Pixel shader that samples the smiley texture and multiplies the result with a
// tint color. The sampler (filter + address mode) is a shader parameter so the
// same shader function covers all variants.
//------------------------------------------------------------------------------
typedef struct test_shader {
    const egl_texture* tex;
    int16_t            x, y;
    float              scale_x, scale_y;
    egl_color_rgbaf    tint;
    egl_sampler2d      sampler;
} test_shader;

static void test_shader_exec(const void* state_, void* dst_px_, egl_pixel_format dst_fmt_, uint16_t x_, uint16_t y_)
{
    const test_shader* s = (const test_shader*)state_;
    float              u = ((float)((int32_t)x_ - s->x)) * s->scale_x;
    float              v = ((float)((int32_t)y_ - s->y)) * s->scale_y;
    egl_color_rgbaf    col;

    // remember that texture coordinates vary between [0, 1] across the texture
    egl_sampler2d_sample_rgbaf(&s->sampler, &col, s->tex, EGL_V2(u, v));
    col = egl_crgba_mul(col, s->tint);
    egl_px_set_rgbaf(dst_px_, dst_fmt_, col.r, col.g, col.b, col.a);
}
//----------------------------------------------------------------------------

//============================================================================
// app_entry
//============================================================================
void app_entry(void* arg)
{
    static egl_gfx_device_t s_gfx_device;
    int16_t                 x, y, w, h;
    uint8_t                 i = 0;

    (void)arg;
    egl_graphics_device_ili9488_init(&s_gfx_device);
    egl_texture_init(&s_tex_smiley, s_ptx_smiley_data);

    while (1) {
        lcd_fill(100, 200, 200, 300, BLACK);
        switch (i) {
            case 0: {
                // Draw a 50x50px quad. The original texture is 64x64px so this
                // downscales it a bit.
                test_shader sh;
                egl_ips     ips;
                x = 100, y = 200, w = 50, h = 50;
                sh.tex     = &s_tex_smiley;
                sh.x       = x;
                sh.y       = y;
                sh.scale_x = 1.0f / (float)w;
                sh.scale_y = 1.0f / (float)h;
                sh.tint    = EGL_RGBA_ONE();
                egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_clamp);
                ips.exec  = test_shader_exec;
                ips.state = &sh;
                egl_graphics_device_draw_rect(&s_gfx_device, x, y, (uint16_t)w, (uint16_t)h, &ips);
            } break;

            case 1: {
                // A larger rectangle upscales the texture instead.
                test_shader sh;
                egl_ips     ips;
                x = 100, y = 200, w = 100, h = 100;
                sh.tex     = &s_tex_smiley;
                sh.x       = x;
                sh.y       = y;
                sh.scale_x = 1.0f / (float)w;
                sh.scale_y = 1.0f / (float)h;
                sh.tint    = EGL_RGBA_ONE();
                egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_clamp);
                ips.exec  = test_shader_exec;
                ips.state = &sh;
                egl_graphics_device_draw_rect(&s_gfx_device, x, y, (uint16_t)w, (uint16_t)h, &ips);
            } break;

            case 2: {
                // Verically flipped and tinted.
                test_shader sh;
                egl_ips     ips;
                x = 100, y = 200, w = 64, h = 64;
                sh.tex     = &s_tex_smiley;
                sh.x       = x;
                sh.y       = y + 64;
                sh.scale_x = 1.0f / (float)w;
                sh.scale_y = -1.0f / (float)h;
                sh.tint    = EGL_RGBA(1.0f, 0.5f, 0.5f, 0.5f);
                egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_clamp);
                ips.exec  = test_shader_exec;
                ips.state = &sh;
                egl_graphics_device_draw_rect(&s_gfx_device, x, y, (uint16_t)w, (uint16_t)h, &ips);
            } break;

            case 3: {
                // Wrap address mode: tile the texture twice horizontally and
                // vertically.
                test_shader sh;
                egl_ips     ips;
                x = 100, y = 200, w = 64, h = 64;
                sh.tex     = &s_tex_smiley;
                sh.x       = x;
                sh.y       = y;
                sh.scale_x = 2.0f / (float)w;
                sh.scale_y = 2.0f / (float)h;
                sh.tint    = EGL_RGBA_ONE();
                egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_wrap);
                ips.exec  = test_shader_exec;
                ips.state = &sh;
                egl_graphics_device_draw_rect(&s_gfx_device, x, y, (uint16_t)w, (uint16_t)h, &ips);
            } break;

            case 4: {
                // Non-uniform scaling squeezes the texture.
                test_shader sh;
                egl_ips     ips;
                x = 100, y = 200, w = 100, h = 50;
                sh.tex     = &s_tex_smiley;
                sh.x       = x;
                sh.y       = y;
                sh.scale_x = 1.0f / (float)w;
                sh.scale_y = 1.0f / (float)h;
                sh.tint    = EGL_RGBA_ONE();
                egl_sampler2d_init(&sh.sampler, pixfmt_r5g6b5, texfilter_linear, texaddr_clamp);
                ips.exec  = test_shader_exec;
                ips.state = &sh;
                egl_graphics_device_draw_rect(&s_gfx_device, x, y, (uint16_t)w, (uint16_t)h, &ips);
            } break;

            default: break;
        }

        ++i;
        if (i > 4)
            i -= 4;

        delay_ms(500);
    }
}
//----------------------------------------------------------------------------
