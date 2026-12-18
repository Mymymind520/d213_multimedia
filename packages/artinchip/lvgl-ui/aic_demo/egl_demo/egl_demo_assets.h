//============================================================================
// EGL demo assets
//
// The P3G meshes and PTX textures of the EmberGL examples, embedded as C
// arrays (the very same data the reference examples include from the
// egl_demo/egl_demo/*.h headers, which stay reference material and are not
// compiled).
//
// Every accessor initializes its asset on first use and hands out a copy of the
// small handle struct (egl_p3g_mesh / egl_texture), which only holds a pointer
// into the constant data.
//============================================================================

#ifndef EGL_DEMO_ASSETS_H
#define EGL_DEMO_ASSETS_H
//----------------------------------------------------------------------------

//============================================================================
// interface
//============================================================================
#include "egl_mesh.h"
#include "egl_texture.h"

// all accessors return 0 on success and -1 when the asset is not part of the
// build (see egl_demo_config.h) or failed to initialize
int egl_demo_asset_mesh_monkey(egl_p3g_mesh* mesh_);
int egl_demo_asset_mesh_monkey_2mat(egl_p3g_mesh* mesh_);
int egl_demo_asset_mesh_torus(egl_p3g_mesh* mesh_);
int egl_demo_asset_mesh_cup(egl_p3g_mesh* mesh_);
int egl_demo_asset_mesh_dragon(egl_p3g_mesh* mesh_);

int egl_demo_asset_tex_smiley(egl_texture* tex_, egl_pixel_format* fmt_);
int egl_demo_asset_tex_gauge_bg(egl_texture* tex_, egl_pixel_format* fmt_);
int egl_demo_asset_tex_gauge_needle(egl_texture* tex_, egl_pixel_format* fmt_);
int egl_demo_asset_tex_color_metalness(egl_texture* tex_, egl_pixel_format* fmt_);
int egl_demo_asset_tex_normal_roughness(egl_texture* tex_, egl_pixel_format* fmt_);
//----------------------------------------------------------------------------

#endif  // EGL_DEMO_ASSETS_H
