// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// $Id:$
//
// Copyright (C) 1993-1996 by id Software, Inc.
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
// $Log:$
//
// DESCRIPTION:
//	DOOM graphics stuff, LVGL port.
//
//	The game renders into an 8 bit 320x200 buffer.  I_FinishUpdate()
//	converts that buffer into the native display pixel format with a
//	palette look-up table and hands it to the port layer, which owns
//	the LVGL canvas.  Nothing in this file touches LVGL directly, so
//	the same code works for RGB565 and ARGB8888 displays.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: i_video.c,v 1.6 1997/02/03 22:45:10 b1 Exp $";

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "config.h"
#include "v_video.h"
#include "m_argv.h"
#include "d_event.h"
#include "d_main.h"
#include "i_system.h"
#include "i_video.h"
#include "i_port.h"
#include "z_zone.h"

#include "tables.h"
#include "doomkeys.h"

// The screen buffer; this is modified to draw things to the screen

byte *I_VideoBuffer = NULL;

// If true, game is running as a screensaver

boolean screensaver_mode = false;

// Flag indicating whether the screen is currently visible:
// when the screen isnt visible, don't render the screen

boolean screenvisible;

// Mouse acceleration
//
// This emulates some of the behavior of DOS mouse drivers by increasing
// the speed when the mouse is moved fast.
//
// The mouse input values are input directly to the game, but when
// the values exceed the value of mouse_threshold, they are multiplied
// by mouse_acceleration to increase the speed.

float mouse_acceleration = 2.0;
int mouse_threshold = 10;

// Gamma correction level to use

int usegamma = 0;

int usemouse = 0;

// If true, keyboard mapping is ignored, like in Vanilla Doom.
// The sensible thing to do is to disable this if you have a non-US
// keyboard.

int vanilla_keyboard_mapping = true;

// Palette converted to the native display pixel format, plus a plain
// RGB888 copy used by I_GetPaletteIndex().

static uint32_t palette32[256];
static uint16_t palette16[256];
static byte palette_rgb[256][3];

// Frame buffer handed to the port layer (native pixel format).

static void *frame_buffer = NULL;
static int frame_bpp = 0;

void I_InitGraphics (void)
{
	int bpp;

	bpp = doom_port_pixel_bytes();
	if (bpp != 2 && bpp != 4)
		bpp = 4;

	frame_bpp = bpp;
	frame_buffer = malloc((size_t)SCREENWIDTH * SCREENHEIGHT * bpp);
	if (frame_buffer == NULL)
	{
		doom_port_log("doom: cannot allocate the frame buffer\n");
		I_Error("I_InitGraphics: out of memory for the frame buffer");
	}

	memset(frame_buffer, 0, (size_t)SCREENWIDTH * SCREENHEIGHT * bpp);

	I_VideoBuffer = (byte*)Z_Malloc (SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL);
	if (I_VideoBuffer == NULL)
	{
		I_Error("I_InitGraphics: out of memory for the video buffer");
	}

	memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT);

	screenvisible = true;
}

void I_ShutdownGraphics (void)
{
	if (I_VideoBuffer != NULL)
	{
		Z_Free (I_VideoBuffer);
		I_VideoBuffer = NULL;
	}

	if (frame_buffer != NULL)
	{
		free(frame_buffer);
		frame_buffer = NULL;
	}
}

void I_StartFrame (void)
{

}

void I_GetEvent (void)
{
	event_t event;

	while (doom_port_get_event(&event))
	{
		D_PostEvent (&event);
	}
}

void I_StartTic (void)
{
	I_GetEvent();
}

void I_UpdateNoBlit (void)
{
}

// Convert the 8 bit screen into the native pixel format and hand it over
// to the port layer.

void I_FinishUpdate (void)
{
	int i;
	int count;
	const byte *src;

	if (frame_buffer == NULL || I_VideoBuffer == NULL)
		return;

	src = I_VideoBuffer;
	count = SCREENWIDTH * SCREENHEIGHT;

	if (frame_bpp == 4)
	{
		uint32_t *dst = (uint32_t *)frame_buffer;

		for (i = 0; i < count; i++)
			dst[i] = palette32[src[i]];
	}
	else
	{
		uint16_t *dst = (uint16_t *)frame_buffer;

		for (i = 0; i < count; i++)
			dst[i] = palette16[src[i]];
	}

	doom_port_submit_frame(frame_buffer, SCREENWIDTH, SCREENHEIGHT, frame_bpp);
	doom_port_wait_frame();
}

//
// I_ReadScreen
//
void I_ReadScreen (byte* scr)
{
    memcpy (scr, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT);
}

//
// I_SetPalette
//
void I_SetPalette (byte* palette)
{
	int i;
	byte r, g, b;

	for (i = 0; i < 256; i++)
	{
		r = gammatable[usegamma][palette[0]];
		g = gammatable[usegamma][palette[1]];
		b = gammatable[usegamma][palette[2]];

		palette_rgb[i][0] = r;
		palette_rgb[i][1] = g;
		palette_rgb[i][2] = b;

		// ARGB8888, LVGL keeps the bytes as B, G, R, A in memory
		palette32[i] = 0xff000000u | ((uint32_t)r << 16)
					 | ((uint32_t)g << 8) | (uint32_t)b;

		// RGB565
		palette16[i] = (uint16_t)(((uint16_t)(r & 0xf8) << 8)
					 | ((uint16_t)(g & 0xfc) << 3)
					 | ((uint16_t)b >> 3));

		palette += 3;
	}

	(void)rcsid;
}

// Given an RGB value, find the closest matching palette index.

int I_GetPaletteIndex (int r, int g, int b)
{
    int best, best_diff, diff;
    int i;
    int pr, pg, pb;

    best = 0;
    best_diff = INT_MAX;

    for (i = 0; i < 256; ++i)
    {
    	pr = palette_rgb[i][0];
    	pg = palette_rgb[i][1];
    	pb = palette_rgb[i][2];

        diff = (r - pr) * (r - pr)
             + (g - pg) * (g - pg)
             + (b - pb) * (b - pb);

        if (diff < best_diff)
        {
            best = i;
            best_diff = diff;
        }

        if (diff == 0)
        {
            break;
        }
    }

    return best;
}

void I_BeginRead (void)
{
}

void I_EndRead (void)
{
}

void I_SetWindowTitle (char *title)
{
}

void I_GraphicsCheckCommandLine (void)
{
}

void I_SetGrabMouseCallback (grabmouse_callback_t func)
{
}

void I_EnableLoadingDisk (void)
{
}

void I_BindVideoVariables (void)
{
}

void I_DisplayFPSDots (boolean dots_on)
{
}

void I_CheckIsScreensaver (void)
{
}
