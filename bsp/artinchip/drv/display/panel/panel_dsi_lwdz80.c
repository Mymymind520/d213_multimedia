/*
 * Copyright (c) 2024, ArtInChip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "panel_com.h"
#include "panel_dsi.h"
#include <aic_hal.h>

static int panel_enable(struct aic_panel *panel)
{
    int ret;

    panel_di_enable(panel, 0);
    panel_dsi_send_perpare(panel);

    panel_dsi_dcs_send_seq(panel, 0xE0, 0x00);
    panel_dsi_dcs_send_seq(panel, 0xE1, 0x93);
    panel_dsi_dcs_send_seq(panel, 0xE2, 0x65);
    panel_dsi_dcs_send_seq(panel, 0xE3, 0xF8);
    panel_dsi_dcs_send_seq(panel, 0x80, 0x03);
    panel_dsi_dcs_send_seq(panel, 0xE0, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x00, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x01, 0x32);
    panel_dsi_dcs_send_seq(panel, 0x03, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x04, 0x32);
    panel_dsi_dcs_send_seq(panel, 0x17, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x18, 0xE6);
    panel_dsi_dcs_send_seq(panel, 0x19, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x1A, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x1B, 0xE6);
    panel_dsi_dcs_send_seq(panel, 0x1C, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x24, 0xFE);
    panel_dsi_dcs_send_seq(panel, 0x35, 0x23);
    panel_dsi_dcs_send_seq(panel, 0x37, 0x09);
    panel_dsi_dcs_send_seq(panel, 0x38, 0x04);
    panel_dsi_dcs_send_seq(panel, 0x39, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x3A, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x3C, 0x70);
    panel_dsi_dcs_send_seq(panel, 0x3D, 0xFF);
    panel_dsi_dcs_send_seq(panel, 0x3E, 0xFF);
    panel_dsi_dcs_send_seq(panel, 0x3F, 0x7F);
    panel_dsi_dcs_send_seq(panel, 0x40, 0x06);
    panel_dsi_dcs_send_seq(panel, 0x41, 0xA0);
    panel_dsi_dcs_send_seq(panel, 0x43, 0x1E);
    panel_dsi_dcs_send_seq(panel, 0x44, 0x0B);
    panel_dsi_dcs_send_seq(panel, 0x45, 0x28);
    panel_dsi_dcs_send_seq(panel, 0x55, 0x02);
    panel_dsi_dcs_send_seq(panel, 0x57, 0xA8);
    panel_dsi_dcs_send_seq(panel, 0x59, 0x0A);
    panel_dsi_dcs_send_seq(panel, 0x5A, 0x2D);
    panel_dsi_dcs_send_seq(panel, 0x5B, 0x19);
    panel_dsi_dcs_send_seq(panel, 0x5C, 0x15);
    panel_dsi_dcs_send_seq(panel, 0x5D, 0x7F);
    panel_dsi_dcs_send_seq(panel, 0x5E, 0x6A);
    panel_dsi_dcs_send_seq(panel, 0x5F, 0x5B);
    panel_dsi_dcs_send_seq(panel, 0x60, 0x4E);
    panel_dsi_dcs_send_seq(panel, 0x61, 0x4A);
    panel_dsi_dcs_send_seq(panel, 0x62, 0x3B);
    panel_dsi_dcs_send_seq(panel, 0x63, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x64, 0x2C);
    panel_dsi_dcs_send_seq(panel, 0x65, 0x47);
    panel_dsi_dcs_send_seq(panel, 0x66, 0x46);
    panel_dsi_dcs_send_seq(panel, 0x67, 0x45);
    panel_dsi_dcs_send_seq(panel, 0x68, 0x61);
    panel_dsi_dcs_send_seq(panel, 0x69, 0x4F);
    panel_dsi_dcs_send_seq(panel, 0x6A, 0x58);
    panel_dsi_dcs_send_seq(panel, 0x6B, 0x4B);
    panel_dsi_dcs_send_seq(panel, 0x6C, 0x4A);
    panel_dsi_dcs_send_seq(panel, 0x6D, 0x3F);
    panel_dsi_dcs_send_seq(panel, 0x6E, 0x2F);
    panel_dsi_dcs_send_seq(panel, 0x6F, 0x25);
    panel_dsi_dcs_send_seq(panel, 0x70, 0x7F);
    panel_dsi_dcs_send_seq(panel, 0x71, 0x6A);
    panel_dsi_dcs_send_seq(panel, 0x72, 0x5B);
    panel_dsi_dcs_send_seq(panel, 0x73, 0x4E);
    panel_dsi_dcs_send_seq(panel, 0x74, 0x4A);
    panel_dsi_dcs_send_seq(panel, 0x75, 0x3B);
    panel_dsi_dcs_send_seq(panel, 0x76, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x77, 0x2C);
    panel_dsi_dcs_send_seq(panel, 0x78, 0x47);
    panel_dsi_dcs_send_seq(panel, 0x79, 0x46);
    panel_dsi_dcs_send_seq(panel, 0x7A, 0x45);
    panel_dsi_dcs_send_seq(panel, 0x7B, 0x61);
    panel_dsi_dcs_send_seq(panel, 0x7C, 0x4F);
    panel_dsi_dcs_send_seq(panel, 0x7D, 0x58);
    panel_dsi_dcs_send_seq(panel, 0x7E, 0x4B);
    panel_dsi_dcs_send_seq(panel, 0x7F, 0x4A);
    panel_dsi_dcs_send_seq(panel, 0x80, 0x3F);
    panel_dsi_dcs_send_seq(panel, 0x81, 0x2F);
    panel_dsi_dcs_send_seq(panel, 0x82, 0x0B);

    panel_dsi_dcs_send_seq(panel, 0xE0, 0x02);
    panel_dsi_dcs_send_seq(panel, 0x00, 0x50);
    panel_dsi_dcs_send_seq(panel, 0x01, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x02, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x03, 0x52);
    panel_dsi_dcs_send_seq(panel, 0x04, 0x77);
    panel_dsi_dcs_send_seq(panel, 0x05, 0x57);
    panel_dsi_dcs_send_seq(panel, 0x06, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x07, 0x4E);
    panel_dsi_dcs_send_seq(panel, 0x08, 0x4C);
    panel_dsi_dcs_send_seq(panel, 0x09, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x0A, 0x4A);
    panel_dsi_dcs_send_seq(panel, 0x0B, 0x48);
    panel_dsi_dcs_send_seq(panel, 0x0C, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x0D, 0x46);
    panel_dsi_dcs_send_seq(panel, 0x0E, 0x44);
    panel_dsi_dcs_send_seq(panel, 0x0F, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x10, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x11, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x12, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x13, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x14, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x15, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x16, 0x51);
    panel_dsi_dcs_send_seq(panel, 0x17, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x18, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x19, 0x53);
    panel_dsi_dcs_send_seq(panel, 0x1A, 0x77);
    panel_dsi_dcs_send_seq(panel, 0x1B, 0x57);
    panel_dsi_dcs_send_seq(panel, 0x1C, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x1D, 0x4F);
    panel_dsi_dcs_send_seq(panel, 0x1E, 0x4D);
    panel_dsi_dcs_send_seq(panel, 0x1F, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x20, 0x4B);
    panel_dsi_dcs_send_seq(panel, 0x21, 0x49);
    panel_dsi_dcs_send_seq(panel, 0x22, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x23, 0x47);
    panel_dsi_dcs_send_seq(panel, 0x24, 0x45);
    panel_dsi_dcs_send_seq(panel, 0x25, 0x41);
    panel_dsi_dcs_send_seq(panel, 0x26, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x27, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x28, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x29, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x2A, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x2B, 0x5F);
    panel_dsi_dcs_send_seq(panel, 0x2C, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x2D, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x2E, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x2F, 0x13);
    panel_dsi_dcs_send_seq(panel, 0x30, 0x17);
    panel_dsi_dcs_send_seq(panel, 0x31, 0x17);
    panel_dsi_dcs_send_seq(panel, 0x32, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x33, 0x0D);
    panel_dsi_dcs_send_seq(panel, 0x34, 0x0F);
    panel_dsi_dcs_send_seq(panel, 0x35, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x36, 0x05);
    panel_dsi_dcs_send_seq(panel, 0x37, 0x07);
    panel_dsi_dcs_send_seq(panel, 0x38, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x39, 0x09);
    panel_dsi_dcs_send_seq(panel, 0x3A, 0x0B);
    panel_dsi_dcs_send_seq(panel, 0x3B, 0x11);
    panel_dsi_dcs_send_seq(panel, 0x3C, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x3D, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x3E, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x3F, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x40, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x41, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x42, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x43, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x44, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x45, 0x12);
    panel_dsi_dcs_send_seq(panel, 0x46, 0x17);
    panel_dsi_dcs_send_seq(panel, 0x47, 0x17);
    panel_dsi_dcs_send_seq(panel, 0x48, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x49, 0x0C);
    panel_dsi_dcs_send_seq(panel, 0x4A, 0x0E);
    panel_dsi_dcs_send_seq(panel, 0x4B, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x4C, 0x04);
    panel_dsi_dcs_send_seq(panel, 0x4D, 0x06);
    panel_dsi_dcs_send_seq(panel, 0x4E, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x4F, 0x08);
    panel_dsi_dcs_send_seq(panel, 0x50, 0x0A);
    panel_dsi_dcs_send_seq(panel, 0x51, 0x10);
    panel_dsi_dcs_send_seq(panel, 0x52, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x53, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x54, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x55, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x56, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x57, 0x1F);
    panel_dsi_dcs_send_seq(panel, 0x58, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x5B, 0x10);
    panel_dsi_dcs_send_seq(panel, 0x5C, 0x06);
    panel_dsi_dcs_send_seq(panel, 0x5D, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x5E, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x5F, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x60, 0x40);
    panel_dsi_dcs_send_seq(panel, 0x61, 0x03);
    panel_dsi_dcs_send_seq(panel, 0x62, 0x04);
    panel_dsi_dcs_send_seq(panel, 0x63, 0x6C);
    panel_dsi_dcs_send_seq(panel, 0x64, 0x6C);
    panel_dsi_dcs_send_seq(panel, 0x65, 0x75);
    panel_dsi_dcs_send_seq(panel, 0x66, 0x08);
    panel_dsi_dcs_send_seq(panel, 0x67, 0xB4);
    panel_dsi_dcs_send_seq(panel, 0x68, 0x08);
    panel_dsi_dcs_send_seq(panel, 0x69, 0x6C);
    panel_dsi_dcs_send_seq(panel, 0x6A, 0x6C);
    panel_dsi_dcs_send_seq(panel, 0x6B, 0x0C);
    panel_dsi_dcs_send_seq(panel, 0x6D, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x6E, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x6F, 0x88);
    panel_dsi_dcs_send_seq(panel, 0x75, 0xBB);
    panel_dsi_dcs_send_seq(panel, 0x76, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x77, 0x05);
    panel_dsi_dcs_send_seq(panel, 0x78, 0x2A);

    panel_dsi_dcs_send_seq(panel, 0xE0, 0x03);
    panel_dsi_dcs_send_seq(panel, 0x9A, 0x01);
    panel_dsi_dcs_send_seq(panel, 0x9B, 0x02);

    panel_dsi_dcs_send_seq(panel, 0xE0, 0x04);
    panel_dsi_dcs_send_seq(panel, 0x09, 0x11);
    panel_dsi_dcs_send_seq(panel, 0x0E, 0x48);
    panel_dsi_dcs_send_seq(panel, 0x96, 0x0A);

    panel_dsi_dcs_send_seq(panel, 0xE0, 0x00);
    panel_dsi_dcs_send_seq(panel, 0x51, 0x80);
    panel_dsi_dcs_send_seq(panel, 0x53, 0x2C);
    panel_dsi_dcs_send_seq(panel, 0x55, 0x00);

    ret = panel_dsi_dcs_exit_sleep_mode(panel);
    if (ret < 0) {
        printf("Failed to exit sleep mode: %d\n", ret);
        return ret;
    }
    aic_delay_ms(120);

    ret = panel_dsi_dcs_set_display_on(panel);
    if (ret < 0) {
        printf("Failed to set display on: %d\n", ret);
        return ret;
    }
    aic_delay_ms(20);

    panel_dsi_setup_realmode(panel);

    panel_de_timing_enable(panel, 0);
    panel_backlight_enable(panel, 0);
    return 0;
}

static struct aic_panel_funcs panel_funcs = {
    .disable = panel_default_disable,
    .unprepare = panel_default_unprepare,
    .prepare = panel_default_prepare,
    .enable = panel_enable,
    .register_callback = panel_register_callback,
};

static struct display_timing lwdz80_timing = {
    .pixelclock = 74250000,
    .hactive = 800,
    .hfront_porch = 80,
    .hback_porch = 80,
    .hsync_len = 20,
    .vactive = 1280,
    .vfront_porch = 38,
    .vback_porch = 4,
    .vsync_len = 4,
};

struct panel_dsi dsi = {
    .mode = DSI_MOD_VID_BURST | DSI_CLOCK_NON_CONTINUOUS,
    .format = DSI_FMT_RGB888,
    .lane_num = 4,
};

struct aic_panel dsi_lwdz80 = {
    .name = "panel-lwdz80",
    .timings = &lwdz80_timing,
    .funcs = &panel_funcs,
    .dsi = &dsi,
    .connector_type = AIC_MIPI_COM,
};
