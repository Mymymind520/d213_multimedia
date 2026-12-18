/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <rtthread.h>
#include <rtdevice.h>

#ifdef RT_USING_PWM
#include <drivers/rt_drv_pwm.h>
#endif

#include "fm_util.h"

static int s_brightness = 80;

void fm_backlight_set(int percent)
{
    percent = (int)fm_clamp(percent, 0, 100);
    s_brightness = percent;

#ifdef RT_USING_PWM
    {
        struct rt_device_pwm *pwm = (struct rt_device_pwm *)rt_device_find("pwm");
        if (pwm != RT_NULL) {
            /* 1 ms period, 100 % == 1 ms high time */
            rt_pwm_set(pwm, AIC_PWM_BACKLIGHT_CHANNEL, 1000000,
                       10000 * (rt_uint32_t)percent);
        }
    }
#endif
}

int fm_backlight_get(void)
{
    return s_brightness;
}

void fm_fmt_int(char *buf, size_t len, int32_t raw, int decimals)
{
    int32_t scale = 1;
    int i;

    if (buf == NULL || len == 0)
        return;

    if (decimals < 0)
        decimals = 0;
    if (decimals > 6)
        decimals = 6;
    for (i = 0; i < decimals; i++)
        scale *= 10;

    if (decimals == 0) {
        snprintf(buf, len, "%ld", (long)raw);
        return;
    }

    if (raw < 0) {
        int32_t v = -raw;
        snprintf(buf, len, "-%ld.%0*ld", (long)(v / scale), decimals,
                 (long)(v % scale));
    } else {
        snprintf(buf, len, "%ld.%0*ld", (long)(raw / scale), decimals,
                 (long)(raw % scale));
    }
}

void fm_fmt_signed(char *buf, size_t len, int32_t value, const char *unit)
{
    if (buf == NULL || len == 0)
        return;
    if (unit != NULL && unit[0] != '\0')
        snprintf(buf, len, "%ld %s", (long)value, unit);
    else
        snprintf(buf, len, "%ld", (long)value);
}

void fm_fmt_milli(char *buf, size_t len, int32_t milli, int decimals)
{
    fm_fmt_int(buf, len, milli, 3 - decimals > 0 ? 0 : 0);
    (void)decimals;
}

int32_t fm_clamp(int32_t v, int32_t lo, int32_t hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

int32_t fm_lerp(int32_t from, int32_t to, int32_t num, int32_t den)
{
    if (den <= 0)
        return to;
    return from + (int32_t)(((int64_t)(to - from) * num) / den);
}

uint32_t fm_now_ms(void)
{
    return (uint32_t)rt_tick_get_millisecond();
}

uint32_t fm_uptime_s(void)
{
    return (uint32_t)(rt_tick_get() / RT_TICK_PER_SECOND);
}

const char *fm_fault_short(int bits, char *buf, size_t len)
{
    static const struct {
        int bit;
        const char *name;
    } map[] = {
        { 0x0001, "OC" }, { 0x0002, "OV" }, { 0x0004, "UV" },
        { 0x0008, "OT" }, { 0x0010, "HALL" }, { 0x0020, "ENC" },
        { 0x0040, "HW" }, { 0x0080, "START" }, { 0x0100, "PARAM" },
    };
    unsigned i;
    size_t used = 0;

    if (buf == NULL || len == 0)
        return "";
    buf[0] = '\0';
    if (bits == 0)
        return "-";

    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t n;

        if ((bits & map[i].bit) == 0)
            continue;
        n = strlen(map[i].name);
        if (used + n + 2 >= len)
            break;
        if (used)
            buf[used++] = '|';
        memcpy(&buf[used], map[i].name, n);
        used += n;
        buf[used] = '\0';
    }
    return buf;
}

const char *fm_dir_text(int dir)
{
    if (dir > 0)
        return "+";
    if (dir < 0)
        return "-";
    return "0";
}
