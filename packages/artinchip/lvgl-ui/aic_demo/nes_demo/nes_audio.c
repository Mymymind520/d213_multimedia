/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * NES demo - audio output.
 *
 * The emulator's APU (nes/nes_apu.c) produces NES_APU_SAMPLE_PER_SYNC = 735
 * samples of 8 bit unsigned mono audio, 60 times per second, i.e. the
 * equivalent of 44100 Hz, and hands them to nes_sound_output()
 * (nes/nes_port.c).  That call happens in the LVGL thread, because the
 * emulator is driven by an lv_timer, so it must not block:
 *
 *   - nes_audio_write_mono8() resamples the block to the output clock and
 *     appends it to a lock free single producer / single consumer ring
 *     buffer.  Samples are only dropped if the consumer falls far behind, so
 *     the game never stalls;
 *   - a dedicated thread converts the queued samples to 16 bit signed stereo
 *     and writes them to the board's audio device ("sound0").
 *     rt_device_write() blocks while the replay buffer is full, which paces
 *     the thread to the DMA and keeps the device fed with silence when the
 *     emulator is not producing.
 *
 * Why the resampling: the demo drives the emulator with a 16 ms LVGL timer
 * (62.5 fps), so the APU produces about 45900 samples per second while the
 * audio device consumes exactly 44100.  A plain queue would overflow after a
 * few seconds.  The producer therefore runs a linear interpolating
 * resampler whose step is trimmed by the ring buffer fill level: it settles
 * at exactly the production rate, keeping the latency at the ring's half
 * full mark (about 90 ms) with no clicks.  If the emulator cannot keep up at
 * all, the ring runs dry and silence is played instead.
 *
 * The board's audio DSP path is fixed to 16 bit samples, hence the
 * conversion to S16 stereo here.
 */

#include <string.h>
#include <stdint.h>

#include <rtthread.h>
#include <rtdevice.h>

#include "aic_osal.h"

#include "nes_audio.h"

#define NES_AUDIO_DEVICE        "sound0"

// Output rate of the audio device.
#define NES_AUDIO_RATE          44100

#define NES_AUDIO_CHANNELS      2

// One replay pool block is 2048 bytes (RT_AUDIO_REPLAY_MP_BLOCK_SIZE), i.e.
// 512 stereo frames; writing exactly one block per call gives the smoothest
// pacing.
#define NES_AUDIO_CHUNK_FRAMES  512

// Ring buffer between the producer and the output thread.  8192 samples are
// about 186 ms of audio; the resampler keeps it at half full.
#define NES_AUDIO_RING_SIZE     8192
#define NES_AUDIO_RING_MASK     (NES_AUDIO_RING_SIZE - 1)
#define NES_AUDIO_RING_TARGET   (NES_AUDIO_RING_SIZE / 2)

#define NES_AUDIO_THREAD_STACK  4096

// The emulator runs in the LVGL thread (priority 20) and a frame can occupy
// it for a while, so the output thread has to run above it to feed the DMA in
// time.  It only needs about a millisecond per block.
#define NES_AUDIO_THREAD_PRIO   19

#define NES_AUDIO_PA_SETTLE_MS  200

// Resampler step (16.16 input samples per output sample) and its limits.
#define NES_AUDIO_STEP_ONE      65536
#define NES_AUDIO_STEP_MIN      39321   /* 0.60 */
#define NES_AUDIO_STEP_MAX      91750   /* 1.40 */
#define NES_AUDIO_STEP_GAIN     8       /* fill error (samples) -> step */

#if (NES_AUDIO_RING_SIZE & NES_AUDIO_RING_MASK) != 0
#error "NES_AUDIO_RING_SIZE must be a power of two"
#endif

//----------------------------------------------------------------------------
// state

static uint8_t ring[NES_AUDIO_RING_SIZE];
static volatile uint32_t ring_head;     // written by the producer
static volatile uint32_t ring_tail;     // written by the output thread

// Resampler state, carried from block to block (the APU blocks are a
// continuous stream, so only the fractional phase has to be kept).
static uint32_t res_pos;                // 16.16 phase inside the current block

static uint8_t mono_buf[NES_AUDIO_CHUNK_FRAMES];
static int16_t pcm_buf[NES_AUDIO_CHUNK_FRAMES * NES_AUDIO_CHANNELS];

static aicos_thread_t audio_thread;
static rt_device_t audio_dev;

static volatile int audio_quit;
static volatile int audio_running;

static uint32_t dropped_samples;
static int drop_logged;

//----------------------------------------------------------------------------
// ring buffer (single producer: the emulator, single consumer: the thread)

static void ring_push(uint8_t value)
{
    uint32_t head = ring_head;
    uint32_t tail = ring_tail;

    if ((uint32_t)(head - tail) >= NES_AUDIO_RING_SIZE)
    {
        dropped_samples++;

        if (!drop_logged)
        {
            drop_logged = 1;
            rt_kprintf("nes_audio: ring buffer full, dropped %u samples\n",
                       (unsigned int)dropped_samples);
        }

        return;
    }

    ring[head & NES_AUDIO_RING_MASK] = value;
    ring_head = head + 1;
}

static size_t ring_pop(uint8_t *dst, size_t max)
{
    uint32_t head = ring_head;
    uint32_t tail = ring_tail;
    uint32_t avail = head - tail;
    size_t i;

    if (avail > max)
        avail = max;

    for (i = 0; i < avail; i++)
        dst[i] = ring[(tail + i) & NES_AUDIO_RING_MASK];

    ring_tail = tail + (uint32_t)avail;

    return avail;
}

//----------------------------------------------------------------------------
// output thread

static void nes_audio_thread_entry(void *arg)
{
    (void)arg;

    while (!audio_quit)
    {
        size_t got = ring_pop(mono_buf, NES_AUDIO_CHUNK_FRAMES);
        size_t i;

        for (i = 0; i < NES_AUDIO_CHUNK_FRAMES; i++)
        {
            // 8 bit unsigned mono -> 16 bit signed, on both sides.
            int32_t s = (i < got) ? (((int32_t)mono_buf[i] - 128) * 256) : 0;

            pcm_buf[i * 2] = (int16_t)s;
            pcm_buf[i * 2 + 1] = (int16_t)s;
        }

        // Blocks until the audio framework has room for the block; this is
        // what paces the output to the DMA.
        rt_device_write(audio_dev, 0, pcm_buf, (rt_size_t)sizeof(pcm_buf));
    }

    audio_running = 0;
}

//----------------------------------------------------------------------------
// public API

int nes_audio_init(void)
{
    struct rt_audio_caps caps;
    int stream = AUDIO_STREAM_REPLAY;

    if (audio_dev != NULL)
        return 0;

    ring_head = 0;
    ring_tail = 0;
    res_pos = 0;
    dropped_samples = 0;
    drop_logged = 0;

    audio_dev = rt_device_find(NES_AUDIO_DEVICE);

    if (audio_dev == NULL)
    {
        rt_kprintf("nes_audio: audio device '%s' not found, running without "
                   "sound\n", NES_AUDIO_DEVICE);
        return -1;
    }

    if (rt_device_open(audio_dev, RT_DEVICE_OFLAG_WRONLY) != RT_EOK)
    {
        rt_kprintf("nes_audio: cannot open '%s'\n", NES_AUDIO_DEVICE);
        audio_dev = NULL;
        return -1;
    }

    memset(&caps, 0, sizeof(caps));
    caps.main_type = AUDIO_TYPE_OUTPUT;
    caps.sub_type = AUDIO_DSP_PARAM;
    caps.udata.config.samplerate = NES_AUDIO_RATE;
    caps.udata.config.channels = NES_AUDIO_CHANNELS;
    caps.udata.config.samplebits = 16;

    if (rt_device_control(audio_dev, AUDIO_CTL_CONFIGURE, &caps) != RT_EOK)
    {
        rt_kprintf("nes_audio: audio configure failed (%d Hz)\n",
                   NES_AUDIO_RATE);
    }

    // Starts the DMA transfer and enables the power amplifier.
    if (rt_device_control(audio_dev, AUDIO_CTL_START, (void *)&stream) != RT_EOK)
    {
        rt_kprintf("nes_audio: cannot start the audio stream\n");
        rt_device_close(audio_dev);
        audio_dev = NULL;
        return -1;
    }

    // The amplifier needs a moment before it is audible (the SDK's aplay
    // waits the same).
    aicos_msleep(NES_AUDIO_PA_SETTLE_MS);

    audio_quit = 0;
    audio_running = 1;
    audio_thread = aicos_thread_create("nes_audio", NES_AUDIO_THREAD_STACK,
                                       NES_AUDIO_THREAD_PRIO,
                                       nes_audio_thread_entry, NULL);

    if (audio_thread == NULL)
    {
        audio_running = 0;
        rt_kprintf("nes_audio: cannot create the output thread\n");
        rt_device_close(audio_dev);
        audio_dev = NULL;
        return -1;
    }

    rt_kprintf("nes_audio: %s, %d Hz, 16 bit stereo\n",
               NES_AUDIO_DEVICE, NES_AUDIO_RATE);

    return 0;
}

void nes_audio_deinit(void)
{
    int i;

    if (audio_dev == NULL)
        return;

    audio_quit = 1;

    for (i = 0; i < 100 && audio_running; i++)
        aicos_msleep(10);

    if (audio_running)
    {
        // Never close the device under the writer's feet.
        rt_kprintf("nes_audio: output thread did not stop, audio left on\n");
        return;
    }

    rt_device_close(audio_dev);
    audio_dev = NULL;
}

int nes_audio_is_running(void)
{
    return audio_dev != NULL;
}

// Called by the APU (nes/nes_port.c) with 8 bit unsigned mono samples.
// Never blocks: the block is resampled into the ring buffer and the output
// thread picks it up.

int nes_audio_write_mono8(const uint8_t *samples, size_t count)
{
    uint32_t limit;
    uint32_t step;
    int32_t fill;
    int32_t s;

    if (audio_dev == NULL || samples == NULL || count == 0)
        return 0;

    // Trim the resampling step from the ring buffer fill level: when the
    // producer is faster than the device the buffer fills up, so consume
    // more input per output sample (and the other way round).
    fill = (int32_t)(ring_head - ring_tail);
    s = NES_AUDIO_STEP_ONE +
        (fill - NES_AUDIO_RING_TARGET) * NES_AUDIO_STEP_GAIN;

    if (s < NES_AUDIO_STEP_MIN)
        s = NES_AUDIO_STEP_MIN;
    else if (s > NES_AUDIO_STEP_MAX)
        s = NES_AUDIO_STEP_MAX;

    step = (uint32_t)s;

    // Emit the block as a continuous 16.16 stream: res_pos is the phase
    // inside this block, carried over from the previous one so that the
    // resampled stream stays seamless across block boundaries.
    limit = (uint32_t)count << 16;

    while (res_pos < limit)
    {
        uint32_t idx = res_pos >> 16;
        uint32_t frac = res_pos & 0xffff;
        int32_t a = (int32_t)samples[idx];
        int32_t b = (idx + 1 < (uint32_t)count) ? (int32_t)samples[idx + 1] : a;

        ring_push((uint8_t)(a + (((b - a) * (int32_t)frac) >> 16)));

        res_pos += step;
    }

    res_pos -= limit;

    return (int)count;
}
