//============================================================================
// EGL demo configuration
//
// Everything here can be overridden from the build (e.g. -DEGL_DEMO_ENABLE_...
// or -DEGL_DEMO_CANVAS_MAX_W=...) so that the demo can be trimmed for boards
// with a small flash / RAM budget.
//============================================================================

#ifndef EGL_DEMO_CONFIG_H
#define EGL_DEMO_CONFIG_H
//----------------------------------------------------------------------------

//============================================================================
// demo selection
//
// Set a switch to 0 to leave that demo (and its assets) out of the build.
// The PBR textures of demo 06 are by far the biggest assets (~1.5MB), disable
// EGL_DEMO_ENABLE_PBR_TEXTURES when the application image has to stay small.
//============================================================================
#ifndef EGL_DEMO_ENABLE_HELLO_RECT
#define EGL_DEMO_ENABLE_HELLO_RECT 1
#endif
#ifndef EGL_DEMO_ENABLE_TEXTURED_RECTS
#define EGL_DEMO_ENABLE_TEXTURED_RECTS 1
#endif
#ifndef EGL_DEMO_ENABLE_ROTO_MONKEY
#define EGL_DEMO_ENABLE_ROTO_MONKEY 1
#endif
#ifndef EGL_DEMO_ENABLE_MULTI_DISPATCH
#define EGL_DEMO_ENABLE_MULTI_DISPATCH 1
#endif
#ifndef EGL_DEMO_ENABLE_TEX_CUBE
#define EGL_DEMO_ENABLE_TEX_CUBE 1
#endif
#ifndef EGL_DEMO_ENABLE_SPEEDOMETER
#define EGL_DEMO_ENABLE_SPEEDOMETER 1
#endif
#ifndef EGL_DEMO_ENABLE_LIT_MONKEY
#define EGL_DEMO_ENABLE_LIT_MONKEY 1
#endif
#ifndef EGL_DEMO_ENABLE_CLUSTER_CULLING
#define EGL_DEMO_ENABLE_CLUSTER_CULLING 1
#endif
#ifndef EGL_DEMO_ENABLE_TIGHT_MEM
#define EGL_DEMO_ENABLE_TIGHT_MEM 1
#endif

// the two 768KB PBR textures of demo 06
#ifndef EGL_DEMO_ENABLE_PBR_TEXTURES
#define EGL_DEMO_ENABLE_PBR_TEXTURES 1
#endif

//============================================================================
// canvas / rasterizer limits
//
// The canvas never gets bigger than these values, even on a bigger display.
// Lowering them lowers the RAM used by the static rasterizer buffers.
//============================================================================
#ifndef EGL_DEMO_CANVAS_MAX_W
#define EGL_DEMO_CANVAS_MAX_W 1024
#endif
#ifndef EGL_DEMO_CANVAS_MAX_H
#define EGL_DEMO_CANVAS_MAX_H 600
#endif

// smallest canvas the demo goes down to (resolution selector)
#ifndef EGL_DEMO_CANVAS_MIN_W
#define EGL_DEMO_CANVAS_MIN_W 160
#endif
#ifndef EGL_DEMO_CANVAS_MIN_H
#define EGL_DEMO_CANVAS_MIN_H 100
#endif

//============================================================================
// render timing
//============================================================================
#ifndef EGL_DEMO_TIMER_PERIOD
#define EGL_DEMO_TIMER_PERIOD 20 /* ms between two frames */
#endif

// default control panel width (px), clamped to the screen width
#ifndef EGL_DEMO_PANEL_WIDTH
#define EGL_DEMO_PANEL_WIDTH 320
#endif

//============================================================================
// rasterizer budget (shared by all 3D demos)
//============================================================================
#define EGL_DEMO_TILE_W         64
#define EGL_DEMO_TILE_H         64
#define EGL_DEMO_MAX_DISPATCHES 8
#define EGL_DEMO_PSO_STORE_SIZE 4096
#define EGL_DEMO_MAX_PSO_STATE  128
#define EGL_DEMO_MAX_CLUSTERS   512
/* cluster strips: one strip holds EGL_DEMO_STRIP_CLUSTERS clusters of one tile.
   A frame needs sum over tiles of ceil(clusters_in_tile / EGL_DEMO_STRIP_CLUSTERS)
   strips, so a zoomed-in model (all 500 clusters hitting all 160 tiles) needs
   ~2 strips per tile. 512 strips with 64 clusters each leave a wide margin. */
#define EGL_DEMO_MAX_STRIPS     512
#define EGL_DEMO_STRIP_CLUSTERS 64
#define EGL_DEMO_PTV_BUFFER     16384
#define EGL_DEMO_VCACHE_SIZE    8192

// tiles for the biggest supported canvas
#define EGL_DEMO_MAX_TILES                                                    \
    (((EGL_DEMO_CANVAS_MAX_W + EGL_DEMO_TILE_W - 1) / EGL_DEMO_TILE_W) *      \
     ((EGL_DEMO_CANVAS_MAX_H + EGL_DEMO_TILE_H - 1) / EGL_DEMO_TILE_H))

//----------------------------------------------------------------------------

#endif  // EGL_DEMO_CONFIG_H
