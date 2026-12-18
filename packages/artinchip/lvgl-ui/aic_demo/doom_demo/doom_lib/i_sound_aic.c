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
//	Sound module for the ArtInChip boards (see doom_demo/doom_sfx.c).
//
//	This file is the small adapter between the game's sound code and the
//	port layer: it resolves the "DS..." lump of a sound effect, hands the
//	raw 8 bit unsigned samples to the port's mixer and forwards the volume
//	/ separation updates.  Everything that touches the OS, the audio
//	device or a mixer thread lives in doom_demo/doom_sfx.c.
//

#include <stdio.h>

#include "doomtype.h"
#include "deh_str.h"
#include "m_misc.h"
#include "i_port.h"
#include "i_sound.h"
#include "w_wad.h"
#include "z_zone.h"

// Output sample rate of the mixer.  The samples themselves are Doom's
// 11025 Hz DMX sounds; the port upsamples them, a higher output rate keeps
// the codec's reconstruction filter happy.  11025 gives the most authentic
// (and cheapest) result, 44100 the smoothest.
#define AIC_SFX_RATE 22050

// Doom's sound code does not need a prefix when the WAD uses plain names.
static boolean use_sfx_prefix;

// Sound devices this module is used for.

static snddevice_t aic_sound_devices[] =
{
    SNDDEVICE_SB,
};

//
// The variables that the generic sound code binds as configuration options.
// They come from the original SDL/OPL based sound code; this port does not
// implement libsamplerate, GUS patches or Timidity, so they are only kept so
// that the configuration table and the (disabled) bindings stay complete.
//

int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;
char *timidity_cfg_path = NULL;
char *gus_patch_path = NULL;
int gus_ram_kb = 0;

static boolean I_AIC_Init(boolean use_sfx_prefix_arg)
{
    use_sfx_prefix = use_sfx_prefix_arg;

    if (doom_port_sfx_init(AIC_SFX_RATE) != 0)
    {
        // No audio device: the game keeps running, just silent.
        printf("I_AIC_Init: no audio device, running without sound\n");
        return false;
    }

    printf("I_AIC_Init: %d Hz, up to %d sound effects at once\n",
           AIC_SFX_RATE, DOOM_PORT_SFX_CHANNELS);

    return true;
}

static void I_AIC_Shutdown(void)
{
    doom_port_sfx_shutdown();
}

// Returns the lump index of the given sound.

static int I_AIC_GetSfxLumpNum(sfxinfo_t *sfxinfo)
{
    char namebuf[9];
    const char *name;

    name = DEH_String(sfxinfo->name);

    if (use_sfx_prefix)
    {
        M_snprintf(namebuf, sizeof(namebuf), "ds%s", name);
    }
    else
    {
        M_StringCopy(namebuf, name, sizeof(namebuf));
    }

    return W_GetNumForName(namebuf);
}

// Called periodically to update the subsystem.  The mixer thread owns the
// channels and retires finished sounds itself.

static void I_AIC_Update(void)
{
}

static void I_AIC_UpdateSoundParams(int channel, int vol, int sep)
{
    doom_port_sfx_params(channel, vol, sep);
}

// Start a sound on a given channel.  Returns the channel id or -1.

static int I_AIC_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep)
{
    const void *data;
    int lumpnum;
    int length;

    if (channel < 0 || channel >= DOOM_PORT_SFX_CHANNELS)
    {
        return -1;
    }

    lumpnum = sfxinfo->lumpnum;

    if (lumpnum < 0)
    {
        lumpnum = I_GetSfxLumpNum(sfxinfo);
    }

    // With the IWAD loaded into RAM (see w_file_stdc.c) this is only a
    // pointer into the mapped file: nothing is copied.
    data = W_CacheLumpNum(lumpnum, PU_STATIC);
    length = W_LumpLength(lumpnum);

    if (data == NULL || length <= 0)
    {
        return -1;
    }

    return doom_port_sfx_start(channel, (const byte *) data, length, vol, sep);
}

static void I_AIC_StopSound(int channel)
{
    doom_port_sfx_stop(channel);
}

static boolean I_AIC_SoundIsPlaying(int channel)
{
    return doom_port_sfx_playing(channel) != 0;
}

// Resolve the lump numbers up front.  Missing lumps are ignored here; the
// game reports them when the sound is actually played.

static void I_AIC_CacheSounds(sfxinfo_t *sounds, int num_sounds)
{
    int i;

    for (i = 1; i < num_sounds; i++)
    {
        char namebuf[9];
        const char *name = DEH_String(sounds[i].name);
        int lumpnum;

        if (name == NULL || name[0] == '\0')
        {
            continue;
        }

        if (use_sfx_prefix)
        {
            M_snprintf(namebuf, sizeof(namebuf), "ds%s", name);
        }
        else
        {
            M_StringCopy(namebuf, name, sizeof(namebuf));
        }

        lumpnum = W_CheckNumForName(namebuf);

        if (lumpnum >= 0)
        {
            sounds[i].lumpnum = lumpnum;
        }
    }
}

sound_module_t sound_aic_module =
{
    aic_sound_devices,
    sizeof(aic_sound_devices) / sizeof(aic_sound_devices[0]),
    I_AIC_Init,
    I_AIC_Shutdown,
    I_AIC_GetSfxLumpNum,
    I_AIC_Update,
    I_AIC_UpdateSoundParams,
    I_AIC_StartSound,
    I_AIC_StopSound,
    I_AIC_SoundIsPlaying,
    I_AIC_CacheSounds,
};
