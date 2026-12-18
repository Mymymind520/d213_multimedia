/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Doom demo - sound effect output.
 *
 * Implements the sound effect part of doom_lib/i_port.h:
 *
 *   - a small software mixer for the 8 Doom sound channels.  Doom's sound
 *     effects are 8 bit unsigned mono samples at 11025 Hz (DMX format);
 *     they are resampled (linear interpolation) to the output rate, panned
 *     with the separation value the game computes and summed into a 16 bit
 *     signed stereo buffer.
 *   - an output thread that feeds the board's audio device (RT-Thread audio
 *     framework, "sound0").  rt_device_write() blocks while the replay
 *     buffer is full, which paces the mixer to the DMA: no timers, no
 *     underruns, and the game thread never blocks on audio.
 *
 * The game thread only touches the channel table (start/stop/params), which
 * is protected by a mutex that the mixer takes once per buffer.
 *
 * Note: the board's audio DSP path is fixed to 16 bit samples, so the mixer
 * always produces 16 bit stereo.
 */

#include <string.h>

// Doom types first: doomtype.h defines its own false/true enum, which must
// not meet the <stdbool.h> macros that the RT-Thread headers pull in.
#include "i_port.h"

#include <rtthread.h>
#include <rtdevice.h>

#include "aic_osal.h"

#define SFX_DEVICE_NAME     "sound0"
#define SFX_SRC_RATE        11025   /* Doom's DMX sound effect rate */
#define SFX_OUT_CHANNELS    2       /* interleaved 16 bit stereo */
#define SFX_CHUNK_FRAMES    512     /* = one replay pool block (2048 bytes) */
#define SFX_THREAD_STACK    4096

// The mixer must be able to feed the DMA in time: the replay pool only holds
// two 2048 byte blocks (about 46 ms at 22050 Hz), and the LVGL thread may
// occupy the CPU for a whole frame.  Running above LVGL (priority 20) and the
// game thread (22) keeps the audio glitch free; the mixer only needs about a
// millisecond per buffer.
#define SFX_THREAD_PRIO     19

#define SFX_PA_SETTLE_MS    200     /* power amplifier start up time */

typedef struct
{
    const byte *data;           /* 8 bit unsigned mono samples */
    int length;                 /* number of samples */
    unsigned int pos;           /* 16.16 fixed point position */
    unsigned int step;          /* 16.16 fixed point source step */
    int gain_l;                 /* 0..127 */
    int gain_r;                 /* 0..127 */
    volatile int active;
} sfx_channel_t;

static sfx_channel_t channels[DOOM_PORT_SFX_CHANNELS];
static short mixbuf[SFX_CHUNK_FRAMES * SFX_OUT_CHANNELS];

static aicos_mutex_t sfx_lock;
static aicos_thread_t sfx_thread;
static rt_device_t sfx_dev;

static unsigned int source_step;
static volatile int sfx_quit;
static volatile int sfx_running;

//----------------------------------------------------------------------------
// mixing

// Convert the game's volume/separation pair into per side gains.  "vol" is
// 0..127, "sep" is 0..254 where 128 means centred: the far side is
// attenuated, the near side plays at full volume.
static void sfx_set_gains(sfx_channel_t *ch, int vol, int sep)
{
    int lpan, rpan;

    if (vol < 0)
        vol = 0;
    else if (vol > 127)
        vol = 127;

    if (sep < 0)
        sep = 0;
    else if (sep > 254)
        sep = 254;

    if (sep < 128)
    {
        lpan = 127;
        rpan = (sep * 127) / 128;
    }
    else
    {
        lpan = ((254 - sep) * 127) / 126;
        rpan = 127;
    }

    ch->gain_l = (vol * lpan) / 127;
    ch->gain_r = (vol * rpan) / 127;
}

static void sfx_mix(int frames)
{
    short *out = mixbuf;
    int i, c;

    aicos_mutex_take(sfx_lock, AICOS_WAIT_FOREVER);

    for (i = 0; i < frames; i++)
    {
        int l = 0;
        int r = 0;

        for (c = 0; c < DOOM_PORT_SFX_CHANNELS; c++)
        {
            sfx_channel_t *ch = &channels[c];
            unsigned int idx, frac;
            int s0, s1, s;

            if (!ch->active)
                continue;

            idx = ch->pos >> 16;

            if ((int)idx >= ch->length)
            {
                ch->active = 0;
                continue;
            }

            frac = ch->pos & 0xffff;
            s0 = (int)ch->data[idx] - 128;

            if ((int)(idx + 1) < ch->length)
            {
                s1 = (int)ch->data[idx + 1] - 128;
                s = s0 + (int)(((s1 - s0) * (int)frac) >> 16);
            }
            else
            {
                s = s0;
            }

            l += s * ch->gain_l;
            r += s * ch->gain_r;

            ch->pos += ch->step;
        }

        // 8 bit sample (-128..127) times a 0..127 gain, scaled to 16 bit
        // and clamped when several loud sounds overlap.
        l *= 2;
        r *= 2;

        if (l > 32767)
            l = 32767;
        else if (l < -32768)
            l = -32768;

        if (r > 32767)
            r = 32767;
        else if (r < -32768)
            r = -32768;

        *out++ = (short)l;
        *out++ = (short)r;
    }

    aicos_mutex_give(sfx_lock);
}

//----------------------------------------------------------------------------
// output thread

static void sfx_thread_entry(void *arg)
{
    (void)arg;

    while (!sfx_quit)
    {
        sfx_mix(SFX_CHUNK_FRAMES);

        // Blocks until the audio framework has room for the block; this is
        // what paces the mixer to the DMA.
        rt_device_write(sfx_dev, 0, mixbuf,
                        (rt_size_t)SFX_CHUNK_FRAMES * SFX_OUT_CHANNELS *
                        (rt_size_t)sizeof(short));
    }

    sfx_running = 0;
}

//----------------------------------------------------------------------------
// port API

int doom_port_sfx_init(int rate)
{
    struct rt_audio_caps caps;
    int stream = AUDIO_STREAM_REPLAY;

    if (sfx_dev != NULL)
        return 0;

    if (rate < 8000 || rate > 48000)
        rate = SFX_SRC_RATE;

    if (sfx_lock == NULL)
        sfx_lock = aicos_mutex_create();

    if (sfx_lock == NULL)
        return -1;

    memset(channels, 0, sizeof(channels));

    // 16.16 fixed point resampling step: source samples per output frame.
    source_step = (unsigned int)(((unsigned long long)SFX_SRC_RATE << 16) /
                                 (unsigned long long)rate);

    sfx_dev = rt_device_find(SFX_DEVICE_NAME);

    if (sfx_dev == NULL)
    {
        doom_port_log("doom: audio device '%s' not found\n", SFX_DEVICE_NAME);
        return -1;
    }

    if (rt_device_open(sfx_dev, RT_DEVICE_OFLAG_WRONLY) != RT_EOK)
    {
        doom_port_log("doom: cannot open '%s'\n", SFX_DEVICE_NAME);
        sfx_dev = NULL;
        return -1;
    }

    memset(&caps, 0, sizeof(caps));
    caps.main_type = AUDIO_TYPE_OUTPUT;
    caps.sub_type = AUDIO_DSP_PARAM;
    caps.udata.config.samplerate = rate;
    caps.udata.config.channels = SFX_OUT_CHANNELS;
    caps.udata.config.samplebits = 16;

    if (rt_device_control(sfx_dev, AUDIO_CTL_CONFIGURE, &caps) != RT_EOK)
    {
        doom_port_log("doom: audio configure failed (%d Hz)\n", rate);
    }

    // Starts the DMA transfer and enables the power amplifier.
    if (rt_device_control(sfx_dev, AUDIO_CTL_START, (void *)&stream) != RT_EOK)
    {
        doom_port_log("doom: cannot start the audio stream\n");
        rt_device_close(sfx_dev);
        sfx_dev = NULL;
        return -1;
    }

    // The amplifier needs a moment before it is audible (the SDK's aplay
    // waits the same); sounds started before that would be lost.
    aicos_msleep(SFX_PA_SETTLE_MS);

    sfx_quit = 0;
    sfx_running = 1;
    sfx_thread = aicos_thread_create("doomsfx", SFX_THREAD_STACK,
                                     SFX_THREAD_PRIO, sfx_thread_entry, NULL);

    if (sfx_thread == NULL)
    {
        sfx_running = 0;
        doom_port_log("doom: cannot create the sound thread\n");
        rt_device_close(sfx_dev);
        sfx_dev = NULL;
        return -1;
    }

    doom_port_log("doom: audio %s, %d Hz, 16 bit stereo\n",
                  SFX_DEVICE_NAME, rate);

    return 0;
}

void doom_port_sfx_shutdown(void)
{
    int i;

    if (sfx_dev == NULL)
        return;

    sfx_quit = 1;

    for (i = 0; i < 100 && sfx_running; i++)
        aicos_msleep(10);

    if (sfx_running)
    {
        // Never close the device under the writer's feet.
        doom_port_log("doom: sound thread did not stop, audio left running\n");
        return;
    }

    rt_device_close(sfx_dev);
    sfx_dev = NULL;
}

int doom_port_sfx_start(int channel, const byte *data, int length,
                        int vol, int sep)
{
    sfx_channel_t *ch;

    if (sfx_dev == NULL || sfx_lock == NULL)
        return -1;

    if (channel < 0 || channel >= DOOM_PORT_SFX_CHANNELS)
        return -1;

    if (data == NULL || length <= 0)
        return -1;

    aicos_mutex_take(sfx_lock, AICOS_WAIT_FOREVER);

    ch = &channels[channel];
    ch->data = data;
    ch->length = length;
    ch->pos = 0;
    ch->step = source_step;
    sfx_set_gains(ch, vol, sep);
    ch->active = 1;

    aicos_mutex_give(sfx_lock);

    return channel;
}

void doom_port_sfx_stop(int channel)
{
    if (sfx_lock == NULL)
        return;

    if (channel < 0 || channel >= DOOM_PORT_SFX_CHANNELS)
        return;

    aicos_mutex_take(sfx_lock, AICOS_WAIT_FOREVER);
    channels[channel].active = 0;
    aicos_mutex_give(sfx_lock);
}

void doom_port_sfx_params(int channel, int vol, int sep)
{
    if (sfx_lock == NULL)
        return;

    if (channel < 0 || channel >= DOOM_PORT_SFX_CHANNELS)
        return;

    aicos_mutex_take(sfx_lock, AICOS_WAIT_FOREVER);

    if (channels[channel].active)
        sfx_set_gains(&channels[channel], vol, sep);

    aicos_mutex_give(sfx_lock);
}

int doom_port_sfx_playing(int channel)
{
    if (channel < 0 || channel >= DOOM_PORT_SFX_CHANNELS)
        return 0;

    return channels[channel].active;
}
