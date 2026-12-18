//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//      Platform port interface.
//
//      The game core never talks to an OS, a display driver or a
//      touchscreen directly: everything that is platform dependent goes
//      through the small set of callbacks declared here.  The demo
//      application (doom_demo.c / doom_port.c in the parent directory)
//      implements them on top of LVGL and the ArtInChip SDK.
//

#ifndef __I_PORT__
#define __I_PORT__

#include <stddef.h>

#include "doomtype.h"
#include "d_event.h"

//
// Video: one finished 320x200 frame, converted to the display pixel
// format.  "bpp" is the value returned by doom_port_pixel_bytes()
// (2 = RGB565, 4 = ARGB8888).
//
// I_FinishUpdate() calls doom_port_submit_frame() for every frame and
// then doom_port_wait_frame() to give the UI layer a chance to pick the
// frame up before the video buffer is overwritten again.  Both are
// called from the game thread, never from the LVGL thread.
//
void doom_port_submit_frame(const void *pixels, int width, int height, int bpp);

// Blocks until the previously submitted frame was consumed (or a short
// timeout expired).  This paces the renderer to the display refresh.
void doom_port_wait_frame(void);

// Number of bytes per pixel expected in doom_port_submit_frame().
int doom_port_pixel_bytes(void);

//
// Input: input events are queued by the UI layer and drained here.
// Returns true and fills "event" while events are pending.
//
boolean doom_port_get_event(event_t *event);

//
// Timing.
//
uint32_t doom_port_ticks_ms(void);
void doom_port_sleep_ms(uint32_t ms);

//
// Game loop control.
//
// doom_port_should_quit() is polled by D_DoomLoop(); when it returns true
// the loop returns to D_DoomMain() and the game shuts down.
//
boolean doom_port_should_quit(void);

// Called when the game is finished (I_Quit) or after D_DoomMain()
// returned.  Must not return.
void doom_port_exit(void) __attribute__((noreturn));

// Called by I_Error(): the port shows "msg" to the user and stops the
// game thread.  Must not return.
void doom_port_fatal(const char *msg) __attribute__((noreturn));

//
// Diagnostics used by the game core instead of putchar()/fprintf()
// where console output would be useless.
//
void doom_port_log(const char *fmt, ...);

//
// Game data directory.
//
// The IWAD (and the configuration/savegame files) live in a directory that
// may only appear some time after boot - the SD card is mounted late, and it
// may even be inserted later.  doom_port_probe_iwad() therefore re-checks the
// candidate directories on every call:
//
//   - the directory configured at build time (FILES_DIR, LVGL_DOOM_WAD_DIR)
//   - /rodata/doom, as a fallback for images that ship the IWAD in rodata
//
// It returns true and (optionally) the directory and file name of the IWAD
// that was found.  doom_port_files_dir() returns the directory of the last
// successful probe, which is what the game core uses for its files.
//
boolean doom_port_probe_iwad(char *dir, size_t dir_len,
                             char *name, size_t name_len);
const char *doom_port_files_dir(void);

//
// Sound effects.
//
// Doom's sound effects are 8 bit unsigned mono samples (DMX format, 11025 Hz).
// The port mixes the active channels, resamples them to the output rate and
// plays the result on the board's audio device from its own thread, so the
// game core never blocks on audio.
//
// "vol" is 0..127 and "sep" is 0..254 (128 = centre), exactly the range that
// the sound code passes to the sound module.
//
#define DOOM_PORT_SFX_CHANNELS 8

// Open the audio device and start the mixer thread.  Returns 0 on success,
// -1 when the board has no usable audio device (the game then runs silent).
int  doom_port_sfx_init(int rate);
void doom_port_sfx_shutdown(void);

// Start a sound on "channel" (0 .. DOOM_PORT_SFX_CHANNELS-1).  "data" must
// stay valid while the sound plays (the Doom WAD lives in RAM).  Returns the
// channel id, or -1 on failure.
int  doom_port_sfx_start(int channel, const byte *data, int length,
                         int vol, int sep);

void doom_port_sfx_stop(int channel);
void doom_port_sfx_params(int channel, int vol, int sep);
int  doom_port_sfx_playing(int channel);

#endif /* __I_PORT__ */
