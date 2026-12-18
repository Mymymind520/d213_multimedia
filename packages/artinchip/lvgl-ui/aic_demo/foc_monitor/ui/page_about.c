/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * About page with build and link information.
 */

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "fm_pages.h"
#include "fm_ui.h"
#include "fm_widgets.h"
#include "fm_theme.h"
#include "fm_logo.h"
#include "fm_model.h"
#include "fm_link.h"
#include "fm_param_ids.h"
#include "fm_util.h"

#define FM_VERSION "1.0.0"

static lv_obj_t *s_root;
static lv_obj_t *s_logo;
static lv_obj_t *s_fw;
static lv_obj_t *s_proto;
static lv_obj_t *s_rx;
static lv_obj_t *s_tx;
static lv_obj_t *s_crc;
static lv_obj_t *s_timeout;
static lv_obj_t *s_reconnect;
static lv_obj_t *s_uptime;
static lv_obj_t *s_res;

static lv_obj_t *kv_row(lv_obj_t *parent, const char *key, lv_obj_t **val)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_t *k;
    lv_obj_t *v;

    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    k = fm_label_create(row, key, FM_FONT_SMALL, p->text_dim);
    lv_obj_set_style_text_font(k, fm_font(FM_FONT_SMALL), 0);
    v = fm_label_create(row, "--", FM_FONT_SMALL, p->text);
    lv_obj_set_style_text_font(v, fm_font(FM_FONT_SMALL), 0);
    *val = v;
    return row;
}

static void reset_cb(void *user)
{
    (void)user;
    fm_client_reset_device();
}

static void settings_cb(void *user)
{
    (void)user;
    fm_ui_go_page(FM_PAGE_SETTINGS);
}

static lv_obj_t *about_create(lv_obj_t *parent)
{
    const fm_palette_t *p = fm_theme();
    lv_obj_t *card;
    lv_obj_t *label;
    char buf[160];

    s_root = lv_obj_create(parent);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_scroll_dir(s_root, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_root, LV_SCROLLBAR_MODE_AUTO);

    card = lv_obj_create(s_root);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    fm_style_card(card);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_style_pad_row(card, 8, 0);

    s_logo = fm_logo_create(card, 96);
    lv_obj_align(s_logo, LV_ALIGN_TOP_MID, 0, 0);

    label = fm_label_create(card, "FOC Monitor", FM_FONT_LARGE, p->text);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_LARGE), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    label = fm_label_create(card, fm_tr(FM_S_APP_SUB), FM_FONT_SMALL, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    snprintf(buf, sizeof(buf), "v%s", FM_VERSION);
    label = fm_label_create(card, buf, FM_FONT_SMALL, p->accent);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_SMALL), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    label = fm_label_create(card, fm_tr(FM_S_ABOUT_TEXT), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    label = fm_label_create(card, "", FM_FONT_TINY, p->text_dim);

    kv_row(card, fm_tr(FM_S_FIRMWARE_VERSION), &s_fw);
    kv_row(card, fm_tr(FM_S_PROTOCOL), &s_proto);
    kv_row(card, fm_tr(FM_S_SCREEN), &s_res);
    kv_row(card, fm_tr(FM_S_UPTIME), &s_uptime);
    kv_row(card, fm_tr(FM_S_FRAMES_RX), &s_rx);
    kv_row(card, fm_tr(FM_S_FRAMES_TX), &s_tx);
    kv_row(card, fm_tr(FM_S_CRC_ERRORS), &s_crc);
    kv_row(card, fm_tr(FM_S_TIMEOUTS), &s_timeout);
    kv_row(card, fm_tr(FM_S_RECONNECTS), &s_reconnect);

    label = fm_label_create(card, "", FM_FONT_TINY, p->text_dim);
    lv_obj_set_width(label, LV_PCT(100));

    snprintf(buf, sizeof(buf), "MCU: D13x RISC-V\nLVGL-9.1 / Luban-Lite\nBuild: %s %s",
             __DATE__, __TIME__);
    label = fm_label_create(card, buf, FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    label = fm_label_create(card, fm_tr(FM_S_CREDITS), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    label = fm_label_create(card, fm_tr(FM_S_LICENSE), FM_FONT_TINY, p->text_dim);
    lv_obj_set_style_text_font(label, fm_font(FM_FONT_TINY), 0);
    lv_obj_set_width(label, LV_PCT(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    {
        lv_obj_t *btn;

        btn = fm_button_create(card, LV_SYMBOL_SETTINGS, fm_tr(FM_S_SETTINGS), false,
                               settings_cb, NULL);
        lv_obj_set_width(btn, LV_PCT(100));

        btn = fm_button_create(card, LV_SYMBOL_POWER, fm_tr(FM_S_RESET_DEVICE), false,
                               reset_cb, NULL);
        lv_obj_set_width(btn, LV_PCT(100));
    }

    return s_root;
}

static void about_update(const fm_state_t *st)
{
    char buf[64];

    if (s_root == NULL)
        return;

    fm_logo_tick(s_logo);

    {
        int32_t fw = fm_param_value(FM_PID_S_FW_VERSION, -1);
        if (fw >= 0)
            snprintf(buf, sizeof(buf), "%ld", (long)fw);
        else
            snprintf(buf, sizeof(buf), "--");
        fm_set_text(s_fw, buf);
    }

    snprintf(buf, sizeof(buf), "v%u", st->proto_ver);
    fm_set_text(s_proto, buf);

    snprintf(buf, sizeof(buf), "%dx%d", fm_ui_width(), fm_ui_height());
    fm_set_text(s_res, buf);

    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu",
             (unsigned long)(st->uptime_s / 3600),
             (unsigned long)((st->uptime_s / 60) % 60),
             (unsigned long)(st->uptime_s % 60));
    fm_set_text(s_uptime, buf);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->rx_frames);
    fm_set_text(s_rx, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->tx_frames);
    fm_set_text(s_tx, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->crc_errors);
    fm_set_text(s_crc, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->timeouts);
    fm_set_text(s_timeout, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->reconnects);
    fm_set_text(s_reconnect, buf);
}

static void about_destroy(void)
{
    s_root = NULL;
    s_logo = NULL;
    s_fw = NULL;
    s_proto = s_rx = s_tx = s_crc = s_timeout = s_reconnect = s_uptime = s_res = NULL;
}

const fm_page_desc_t fm_page_about = {
    .icon = LV_SYMBOL_LIST,
    .title = FM_S_ABOUT,
    .create = about_create,
    .update = about_update,
    .destroy = about_destroy,
};
