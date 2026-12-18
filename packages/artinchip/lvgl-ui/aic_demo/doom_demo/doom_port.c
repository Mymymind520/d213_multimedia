/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Doom demo - platform port (see doom_lib/i_port.h).
 *
 * This file owns everything the game core needs from the platform:
 *
 *   - the clock and the sleep call
 *   - the input queue: the LVGL thread pushes key events, the game thread
 *     drains them
 *   - the frame hand-off: the game thread renders a 320x200 frame in the
 *     display pixel format and waits until the LVGL thread has copied it
 *     into the canvas.  This keeps all LVGL calls in the LVGL thread.
 *   - the game loop life cycle (quit / fatal error)
 *
 * No LVGL object is touched here: doom_demo.c implements the UI side with
 * doom_port_take_frame() / doom_port_frame_done().
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// The Doom headers must come before lvgl.h: doomtype.h defines its own
// "false"/"true" enum, which does not survive <stdbool.h>.
#include "config.h"
#include "doomtype.h"
#include "d_event.h"
#include "i_port.h"

#include "lvgl.h"

#include "aic_osal.h"
#include "aic_time.h"

#include "doom_port.h"

#define DOOM_EVENT_QUEUE_SIZE 64

// Input queue (game thread consumes, LVGL thread produces)

static event_t event_queue[DOOM_EVENT_QUEUE_SIZE];
static volatile int event_head;
static volatile int event_tail;
static aicos_mutex_t event_lock;

// Frame hand-off

static aicos_sem_t frame_ready;
static aicos_sem_t frame_consumed;

static volatile int frame_pending;
static const void *frame_ptr;
static int frame_width;
static int frame_height;
static int frame_bpp;

// Life cycle

static volatile int quit_requested;
static volatile int game_stopped;
static char game_error[192];

//----------------------------------------------------------------------------
// helpers

static void event_queue_init(void)
{
    if (event_lock == NULL)
        event_lock = aicos_mutex_create();
}

static void event_push(const event_t *ev)
{
    int next;

    if (event_lock == NULL)
        return;

    aicos_mutex_take(event_lock, AICOS_WAIT_FOREVER);

    next = (event_head + 1) % DOOM_EVENT_QUEUE_SIZE;

    if (next != event_tail) {
        event_queue[event_head] = *ev;
        event_head = next;
    }

    aicos_mutex_give(event_lock);
}

//----------------------------------------------------------------------------
// port API: input

void doom_port_post_key(int pressed, int key)
{
    event_t ev;

    ev.type = pressed ? ev_keydown : ev_keyup;
    ev.data1 = key;
    ev.data2 = -1;
    ev.data3 = -1;

    event_push(&ev);
}

boolean doom_port_get_event(event_t *event)
{
    boolean result = false;

    if (event_lock == NULL)
        return false;

    aicos_mutex_take(event_lock, AICOS_WAIT_FOREVER);

    if (event_tail != event_head) {
        *event = event_queue[event_tail];
        event_tail = (event_tail + 1) % DOOM_EVENT_QUEUE_SIZE;
        result = true;
    }

    aicos_mutex_give(event_lock);

    return result;
}

//----------------------------------------------------------------------------
// port API: video

int doom_port_pixel_bytes(void)
{
#if LV_COLOR_DEPTH == 16
    return 2;
#else
    return 4;
#endif
}

void doom_port_submit_frame(const void *pixels, int width, int height, int bpp)
{
    frame_ptr = pixels;
    frame_width = width;
    frame_height = height;
    frame_bpp = bpp;

    if (!frame_pending) {
        frame_pending = 1;
        if (frame_ready)
            aicos_sem_give(frame_ready);
    }
}

void doom_port_wait_frame(void)
{
    if (frame_consumed == NULL)
        return;

    // The UI usually picks the frame up within one refresh period; the
    // timeout keeps the game running when nobody displays it any more.
    aicos_sem_take(frame_consumed, 100);
}

//----------------------------------------------------------------------------
// port API: time

uint32_t doom_port_ticks_ms(void)
{
    return (uint32_t)aic_get_time_ms();
}

void doom_port_sleep_ms(uint32_t ms)
{
    aicos_msleep(ms);
}

//----------------------------------------------------------------------------
// port API: life cycle

boolean doom_port_should_quit(void)
{
    return quit_requested != 0;
}

void doom_port_request_quit(void)
{
    quit_requested = 1;
}

static void game_finished(const char *msg) __attribute__((noreturn));

static void game_finished(const char *msg)
{
    game_stopped = 1;

    if (msg != NULL) {
        strncpy(game_error, msg, sizeof(game_error) - 1);
        game_error[sizeof(game_error) - 1] = '\0';
    }

    // Park the game thread here: the game core cannot be restarted in the
    // same process, so ending the session just leaves the thread asleep.
    for (;;)
        aicos_msleep(1000);
}

void doom_port_exit(void)
{
    doom_port_log("doom: game session ended\n");
    game_finished(NULL);
}

void doom_port_fatal(const char *msg)
{
    doom_port_log("doom: fatal error: %s\n", msg ? msg : "unknown");
    game_finished(msg);
}

void doom_port_log(const char *fmt, ...)
{
    char buffer[256];
    va_list args;

    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    printf("%s", buffer);
}

//----------------------------------------------------------------------------
// port API: game data directory

// The configured directory first (FILES_DIR from config.h, i.e.
// CONFIG_LVGL_DOOM_WAD_DIR), then the rodata copy as a fallback.
static const char *const wad_dirs[] =
{
    FILES_DIR,
    "/sdcard/doom",
};

// IWADs that the game core knows about (see doom_lib/d_iwad.c).
static const char *const wad_names[] =
{
    "doom1.wad", "doom.wad", "doom2.wad", "tnt.wad", "plutonia.wad",
    "freedoom1.wad", "freedoom2.wad", "heretic.wad", "hexen.wad",
};

static char files_dir[96] = FILES_DIR;

const char *doom_port_files_dir(void)
{
    return files_dir;
}

boolean doom_port_probe_iwad(char *dir, size_t dir_len,
                             char *name, size_t name_len)
{
    char path[160];
    unsigned int d, n;

    for (d = 0; d < sizeof(wad_dirs) / sizeof(wad_dirs[0]); d++)
    {
        for (n = 0; n < sizeof(wad_names) / sizeof(wad_names[0]); n++)
        {
            FILE *f;

            snprintf(path, sizeof(path), "%s/%s", wad_dirs[d], wad_names[n]);

            f = fopen(path, "rb");
            if (f == NULL)
                continue;

            fclose(f);

            // Remember the directory the game should use from now on.
            strncpy(files_dir, wad_dirs[d], sizeof(files_dir) - 1);
            files_dir[sizeof(files_dir) - 1] = '\0';

            if (dir != NULL && dir_len > 0)
                snprintf(dir, dir_len, "%s", wad_dirs[d]);

            if (name != NULL && name_len > 0)
                snprintf(name, name_len, "%s", wad_names[n]);

            return true;
        }
    }

    return false;
}

//----------------------------------------------------------------------------
// UI side helpers (doom_demo.c)

void doom_port_init(void)
{
    event_queue_init();
    event_head = 0;
    event_tail = 0;

    if (frame_ready == NULL)
        frame_ready = aicos_sem_create(0);

    if (frame_consumed == NULL)
        frame_consumed = aicos_sem_create(0);

    frame_pending = 0;
    quit_requested = 0;
    game_stopped = 0;
    game_error[0] = '\0';
}

void doom_port_deinit(void)
{
    if (frame_ready) {
        aicos_sem_delete(frame_ready);
        frame_ready = NULL;
    }
    if (frame_consumed) {
        aicos_sem_delete(frame_consumed);
        frame_consumed = NULL;
    }

    frame_pending = 0;
    quit_requested = 1;
}

int doom_port_take_frame(const void **pixels, int *width, int *height, int *bpp)
{
    if (!frame_pending || frame_ready == NULL)
        return 0;

    if (aicos_sem_take(frame_ready, 0) != 0)
        return 0;

    *pixels = frame_ptr;
    *width = frame_width;
    *height = frame_height;
    *bpp = frame_bpp;

    return 1;
}

void doom_port_frame_done(void)
{
    frame_pending = 0;

    if (frame_consumed)
        aicos_sem_give(frame_consumed);
}

int doom_port_game_stopped(void)
{
    return game_stopped;
}

const char *doom_port_game_error(void)
{
    return game_error[0] ? game_error : NULL;
}

int doom_port_game_running(void)
{
    return !game_stopped && !quit_requested;
}
