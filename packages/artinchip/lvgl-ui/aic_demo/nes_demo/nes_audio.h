/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * NES demo - audio output interface.
 *
 * The emulator core (nes/) stays free of any OS dependency: the APU only
 * hands its 8 bit unsigned mono samples to nes_sound_output() in
 * nes/nes_port.c, which forwards them to nes_audio_write_mono8() below.
 */

#ifndef NES_AUDIO_H
#define NES_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Open the audio device and start the output thread.
 * Returns 0 on success, -1 when no usable audio device exists (the emulator
 * then keeps running silent). */
int  nes_audio_init(void);

/* Stop the output thread and close the device. */
void nes_audio_deinit(void);

/* Non-zero while audio output is active. */
int  nes_audio_is_running(void);

/* Queue 8 bit unsigned mono samples (NES APU format, 44100 Hz).
 * Never blocks; returns the number of samples that were queued. */
int  nes_audio_write_mono8(const uint8_t *samples, size_t count);

#ifdef __cplusplus
}
#endif

#endif /* NES_AUDIO_H */
