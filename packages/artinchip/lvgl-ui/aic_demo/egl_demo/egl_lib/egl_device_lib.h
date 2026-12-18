//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//
// Umbrella header that pulls in the graphics device + default drivers, matching
// the C++ "egl_device_lib.h".
//============================================================================

#ifndef EGL_DEVICE_LIB_H
#define EGL_DEVICE_LIB_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_core.h"
#include "drivers/egl_device_ili9488.h"
#include "drivers/egl_device_ili9341.h"
#include "drivers/egl_device_st7735.h"

//============================================================================
// convenience types / macros used by the examples
//============================================================================
// default graphics device of the AT32F437 SURF board (ILI9488, 320x480)
typedef egl_graphics_device_ili9488 egl_gfx_device_t;

// display properties of the default device
#define EGL_FB_WIDTH EGL_ILI9488_FB_WIDTH
#define EGL_FB_HEIGHT EGL_ILI9488_FB_HEIGHT
#define EGL_FB_FORMAT EGL_ILI9488_FB_FORMAT
//----------------------------------------------------------------------------

#endif  // EGL_DEVICE_LIB_H
