#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nes.h"
#include "nes_ui.h"
#include "nes_audio.h"

void *nes_malloc(int num)
{
    return malloc(num);
}

void nes_free(void *address)
{
    free(address);
}

void *nes_memcpy(void *str1, const void *str2, size_t n)
{
    return memcpy(str1, str2, n);
}

void *nes_memset(void *str, int c, size_t n)
{
    return memset(str, c, n);
}

int nes_memcmp(const void *str1, const void *str2, size_t n)
{
    return memcmp(str1, str2, n);
}

#if (NES_USE_FS == 1)
/* io */
FILE *nes_fopen(const char *filename, const char *mode)
{
    return fopen(filename, mode);
}

size_t nes_fread(void *ptr, size_t size, size_t nmemb, FILE *stream)
{
    return fread(ptr, size, nmemb, stream);
}

size_t nes_fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream)
{
    return fwrite(ptr, size, nmemb, stream);
}

int nes_fseek(FILE *stream, long int offset, int whence)
{
    return fseek(stream, offset, whence);
}

int nes_fclose(FILE *stream)
{
    return fclose(stream);
}
#endif

// Called by the APU 60 times per second with 735 samples of 8 bit unsigned
// mono audio (44100 Hz).  This runs in the LVGL thread (the emulator is
// driven by an lv_timer), so it only queues the samples; the audio thread
// started in nes_initex() does the conversion and the device I/O.
int nes_sound_output(uint8_t *buffer, size_t len)
{
    return nes_audio_write_mono8(buffer, len);
}

int nes_initex(nes_t *nes)
{
    (void)nes;
    nes_audio_init();
    return 0;
}

int nes_deinitex(nes_t *nes)
{
    (void)nes;
    nes_audio_deinit();
    return 0;
}

int nes_draw(int x1, int y1, int x2, int y2, nes_color_t *color_data)
{
    if (color_data == NULL || x1 < 0 || y1 < 0 ||
        x2 >= NES_WIDTH || y2 >= NES_HEIGHT || x1 > x2 || y1 > y2)
        return NES_ERROR;
    nes_ui_present_frame();
    return 0;
}

void nes_frame(nes_t *nes)
{
    (void)nes;
}
