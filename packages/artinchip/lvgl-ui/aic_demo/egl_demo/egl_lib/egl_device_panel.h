//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Generic SPI panel graphics device.
//
// Instead of a class per panel controller (the C++ drivers talk to Arduino /
// Teensy GPIO registers directly) the C port exposes the panel as a small bus:
//
//     set_window(x0, y0, x1, y1)   - set the GRAM write window
//     write_px(rgb565)             - push one 16bpp pixel
//
// All panel timing, initialization and DMA details stay in the platform layer
// (e.g. the AT32 BSP lcd_* functions), which makes porting to another MCU or
// display a matter of writing two functions.
//============================================================================

#ifndef EGL_DEVICE_PANEL_H
#define EGL_DEVICE_PANEL_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_device.h"

//============================================================================
// egl_lcd_bus
//============================================================================
typedef struct egl_lcd_bus {
    void* user;
    void (*set_window)(void* user_, uint16_t x0_, uint16_t y0_, uint16_t x1_, uint16_t y1_);
    void (*write_px)(void* user_, uint16_t data_);
} egl_lcd_bus;

//============================================================================
// egl_graphics_device_panel
//============================================================================
typedef struct egl_graphics_device_panel {
    egl_graphics_device base;  // must be the first member
    egl_lcd_bus         bus;
    void*               tile_rt0;
    uint8_t             tile_width, tile_height;
    uint8_t             depth_pixel_size;
    uint8_t             rt_pixel_sizes[rasterizer_max_rts];
} egl_graphics_device_panel;

void egl_graphics_device_panel_init(egl_graphics_device_panel* dev_, const egl_graphics_device_ops* ops_, const egl_lcd_bus* bus_);

// ops implementations shared by the panel drivers
void egl_graphics_device_panel_op_init_rasterizer(void* dev_, const egl_rasterizer_cfg* rcfg_,
                                                  const egl_rasterizer_tiling_cfg* tcfg_,
                                                  const egl_rasterizer_vertex_cache_cfg* vccfg_);
void egl_graphics_device_panel_op_submit_tile(void* dev_, uint8_t tx_, uint8_t ty_, egl_vec2u16 reg_min_, egl_vec2u16 reg_end_, uint16_t thread_idx_);
void egl_graphics_device_panel_op_fast_draw_rect(void* dev_, uint16_t x_, uint16_t y_, uint16_t width_, uint16_t height_, const egl_ips* ips_);
//----------------------------------------------------------------------------

#endif  // EGL_DEVICE_PANEL_H
