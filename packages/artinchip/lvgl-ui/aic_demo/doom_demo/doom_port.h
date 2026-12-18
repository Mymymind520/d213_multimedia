/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Doom demo - glue between the LVGL user interface (doom_demo.c) and the
 * game thread (doom_port.c).  The game core itself only knows i_port.h.
 */

#ifndef DOOM_PORT_H
#define DOOM_PORT_H

#include <stdint.h>

void doom_port_init(void);
void doom_port_deinit(void);

// Queue one key event for the game thread (press or release).
void doom_port_post_key(int pressed, int key);

// Ask the game loop to leave (D_DoomLoop returns, the thread is parked).
void doom_port_request_quit(void);

// Frame hand-off used by the LVGL timer:
//   take_frame()  -> 1 when a new frame is available, the caller copies it
//   frame_done()  -> release the frame so the game can render the next one
int doom_port_take_frame(const void **pixels, int *width, int *height, int *bpp);
void doom_port_frame_done(void);

// State of the game session, polled by the UI.
int doom_port_game_stopped(void);
int doom_port_game_running(void);
const char *doom_port_game_error(void);

#endif /* DOOM_PORT_H */
