/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "fm_proto.h"

uint16_t fm_crc16(const uint8_t *data, uint32_t len)
{
    uint16_t crc = 0xFFFF;
    uint32_t i;

    for (i = 0; i < len; i++) {
        int b;

        crc ^= (uint16_t)data[i] << 8;
        for (b = 0; b < 8; b++) {
            if (crc & 0x8000)
                crc = (uint16_t)((crc << 1) ^ 0x1021);
            else
                crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

uint16_t fm_frame_build(uint8_t *out, uint8_t type, uint8_t seq,
                        const uint8_t *payload, uint16_t len)
{
    uint16_t pos = 0;
    uint16_t crc;

    if (out == NULL || len > FM_PROTO_MAX_PAYLOAD)
        return 0;

    out[pos++] = FM_PROTO_SOF0;
    out[pos++] = FM_PROTO_SOF1;
    fm_put_u16(&out[pos], len);
    pos += 2;
    out[pos++] = type;
    out[pos++] = seq;
    if (len && payload != NULL) {
        memcpy(&out[pos], payload, len);
        pos += len;
    }

    crc = fm_crc16(&out[2], (uint32_t)(4 + len));
    fm_put_u16(&out[pos], crc);
    pos += 2;
    return pos;
}

void fm_parser_init(fm_parser_t *p)
{
    if (p != NULL) {
        p->len = 0;
        p->bad_crc = 0;
    }
}

static void parser_consume(fm_parser_t *p, uint16_t n)
{
    if (n >= p->len) {
        p->len = 0;
        return;
    }
    memmove(p->buf, &p->buf[n], (size_t)(p->len - n));
    p->len = (uint16_t)(p->len - n);
}

int fm_parser_feed(fm_parser_t *p, const uint8_t *data, int len,
                   fm_frame_t *out, int max_out)
{
    int produced = 0;
    int i;

    if (p == NULL || data == NULL || len <= 0)
        return 0;

    for (i = 0; i < len; i++) {
        if (p->len >= sizeof(p->buf))
            parser_consume(p, 1);
        p->buf[p->len++] = data[i];
    }

    while (1) {
        uint16_t start = 0xFFFF;
        uint16_t plen;
        uint16_t total;
        uint16_t crc_rx;
        uint16_t crc_calc;
        uint16_t k;

        /* find SOF */
        for (k = 0; k + 1 < p->len; k++) {
            if (p->buf[k] == FM_PROTO_SOF0 && p->buf[k + 1] == FM_PROTO_SOF1) {
                start = k;
                break;
            }
        }
        if (start == 0xFFFF) {
            /* keep a trailing SOF0 */
            if (p->len > 0 && p->buf[p->len - 1] == FM_PROTO_SOF0) {
                p->buf[0] = FM_PROTO_SOF0;
                p->len = 1;
            } else {
                p->len = 0;
            }
            break;
        }
        if (start > 0)
            parser_consume(p, start);

        if (p->len < 6)
            break;

        plen = fm_get_u16(&p->buf[2]);
        if (plen > FM_PROTO_MAX_PAYLOAD) {
            parser_consume(p, 1);
            continue;
        }

        total = (uint16_t)(8 + plen);
        if (p->len < total)
            break;

        crc_rx = fm_get_u16(&p->buf[6 + plen]);
        crc_calc = fm_crc16(&p->buf[2], (uint32_t)(4 + plen));

        if (crc_rx == crc_calc) {
            if (produced < max_out && out != NULL) {
                out[produced].type = p->buf[4];
                out[produced].seq = p->buf[5];
                out[produced].len = plen;
                memcpy(out[produced].payload, &p->buf[6], plen);
                produced++;
            }
            parser_consume(p, total);
        } else {
            /* resynchronise one byte further */
            p->bad_crc++;
            parser_consume(p, 1);
        }
    }

    return produced;
}

uint16_t fm_get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

uint32_t fm_get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int32_t fm_get_i32(const uint8_t *p)
{
    return (int32_t)fm_get_u32(p);
}

void fm_put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

void fm_put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

void fm_put_i32(uint8_t *p, int32_t v)
{
    fm_put_u32(p, (uint32_t)v);
}

bool fm_decode_tele(const uint8_t *p, uint16_t len, fm_motor_tele_t m[FM_MOTOR_COUNT],
                    int16_t *vpsu_mv, int16_t *vbus_mv, int16_t *i12v_ma,
                    int16_t *temp_dc, uint16_t *board_fault,
                    uint16_t *stream_div, uint16_t *uptime_s)
{
    int i;

    if (p == NULL || len < FM_TELE_SIZE)
        return false;
    if (fm_get_u16(p) != 0x5445)
        return false;

    if (uptime_s)
        *uptime_s = fm_get_u16(&p[2]);

    for (i = 0; i < FM_MOTOR_COUNT; i++) {
        const uint8_t *b = &p[4 + i * 30];

        m[i].state     = fm_get_u16(&b[0]);
        m[i].fault     = fm_get_u16(&b[2]);
        m[i].speed     = (int16_t)fm_get_u16(&b[4]);
        m[i].speed_ref = (int16_t)fm_get_u16(&b[6]);
        m[i].i_u       = (int16_t)fm_get_u16(&b[8]);
        m[i].i_v       = (int16_t)fm_get_u16(&b[10]);
        m[i].i_w       = (int16_t)fm_get_u16(&b[12]);
        m[i].id        = (int16_t)fm_get_u16(&b[14]);
        m[i].iq        = (int16_t)fm_get_u16(&b[16]);
        m[i].id_ref    = (int16_t)fm_get_u16(&b[18]);
        m[i].iq_ref    = (int16_t)fm_get_u16(&b[20]);
        m[i].vd        = (int16_t)fm_get_u16(&b[22]);
        m[i].vq        = (int16_t)fm_get_u16(&b[24]);
        m[i].power_w10 = (int16_t)fm_get_u16(&b[26]);
        m[i].angle     = fm_get_u16(&b[28]);
    }

    if (vpsu_mv)
        *vpsu_mv = (int16_t)fm_get_u16(&p[64]);
    if (vbus_mv)
        *vbus_mv = (int16_t)fm_get_u16(&p[66]);
    if (i12v_ma)
        *i12v_ma = (int16_t)fm_get_u16(&p[68]);
    if (temp_dc)
        *temp_dc = (int16_t)fm_get_u16(&p[70]);
    if (board_fault)
        *board_fault = fm_get_u16(&p[72]);
    if (stream_div)
        *stream_div = fm_get_u16(&p[74]);
    return true;
}

bool fm_decode_motor_tele(const uint8_t *p, uint16_t len, fm_motor_tele_t *out)
{
    if (p == NULL || out == NULL || len < 30)
        return false;

    out->state     = fm_get_u16(&p[0]);
    out->fault     = fm_get_u16(&p[2]);
    out->speed     = (int16_t)fm_get_u16(&p[4]);
    out->speed_ref = (int16_t)fm_get_u16(&p[6]);
    out->i_u       = (int16_t)fm_get_u16(&p[8]);
    out->i_v       = (int16_t)fm_get_u16(&p[10]);
    out->i_w       = (int16_t)fm_get_u16(&p[12]);
    out->id        = (int16_t)fm_get_u16(&p[14]);
    out->iq        = (int16_t)fm_get_u16(&p[16]);
    out->id_ref    = (int16_t)fm_get_u16(&p[18]);
    out->iq_ref    = (int16_t)fm_get_u16(&p[20]);
    out->vd        = (int16_t)fm_get_u16(&p[22]);
    out->vq        = (int16_t)fm_get_u16(&p[24]);
    out->power_w10 = (int16_t)fm_get_u16(&p[26]);
    out->angle     = fm_get_u16(&p[28]);
    return true;
}

bool fm_decode_feedback(const uint8_t *p, uint16_t len, fm_feedback_t fb[FM_MOTOR_COUNT])
{
    int i;

    if (p == NULL || len < FM_MOTOR_COUNT * FM_FEEDBACK_SIZE)
        return false;

    for (i = 0; i < FM_MOTOR_COUNT; i++) {
        const uint8_t *b = &p[i * FM_FEEDBACK_SIZE];

        fb[i].enc_raw     = fm_get_i32(&b[0]);
        fb[i].enc_total   = fm_get_i32(&b[4]);
        fb[i].enc_delta   = fm_get_i32(&b[8]);
        fb[i].enc_speed   = fm_get_i32(&b[12]);
        fb[i].hall_bits   = (int16_t)fm_get_u16(&b[16]);
        fb[i].hall_sector = (int16_t)fm_get_u16(&b[18]);
        fb[i].dir         = (int16_t)fm_get_u16(&b[20]);
        fb[i].z_level     = (int16_t)fm_get_u16(&b[22]);
        fb[i].el_angle    = fm_get_u16(&b[24]);
        fb[i].hall_steps  = fm_get_u16(&b[26]);
        fb[i].z_count     = fm_get_i32(&b[28]);
    }
    return true;
}

bool fm_decode_sense(const uint8_t *p, uint16_t len, fm_sense_t *sense)
{
    if (p == NULL || sense == NULL || len < 21)
        return false;

    sense->psu_mv    = fm_get_i32(&p[0]);
    sense->vbus_mv   = fm_get_i32(&p[4]);
    sense->i12v_ma   = fm_get_i32(&p[8]);
    sense->temp_dc   = fm_get_i32(&p[12]);
    sense->errors    = fm_get_i32(&p[16]);
    sense->present   = p[20];
    sense->pin_mv[0] = 0;
    sense->pin_mv[1] = 0;
    sense->pin_mv[2] = 0;
    sense->pin_mv[3] = 0;
    if (len >= 37) {
        sense->pin_mv[0] = fm_get_i32(&p[21]);
        sense->pin_mv[1] = fm_get_i32(&p[25]);
        sense->pin_mv[2] = fm_get_i32(&p[29]);
        sense->pin_mv[3] = fm_get_i32(&p[33]);
    }
    sense->valid = true;
    return true;
}

static void copy_text(char *dst, size_t dst_len, const uint8_t *src, uint8_t n)
{
    size_t c = n;

    if (c >= dst_len)
        c = dst_len - 1;
    memcpy(dst, src, c);
    dst[c] = '\0';
}

bool fm_decode_desc(const uint8_t *p, uint16_t len, fm_param_t *out)
{
    uint16_t pos = 0;
    uint8_t n;

    if (p == NULL || out == NULL || len < 22)
        return false;
    if (p[0] != 1)
        return false;

    memset(out, 0, sizeof(*out));
    pos = 1;
    out->id    = fm_get_u16(&p[pos]); pos += 2;
    out->dec   = p[pos++];
    out->flags = p[pos++];
    out->min   = fm_get_i32(&p[pos]); pos += 4;
    out->max   = fm_get_i32(&p[pos]); pos += 4;
    out->def   = fm_get_i32(&p[pos]); pos += 4;
    out->value = fm_get_i32(&p[pos]); pos += 4;

    if (pos >= len)
        return false;
    n = p[pos++];
    if (pos + n > len)
        return false;
    copy_text(out->label, sizeof(out->label), &p[pos], n);
    pos += n;

    if (pos >= len)
        return false;
    n = p[pos++];
    if (pos + n > len)
        return false;
    copy_text(out->unit, sizeof(out->unit), &p[pos], n);
    pos += n;

    if (pos >= len)
        return false;
    n = p[pos++];
    if (pos + n > len)
        return false;
    copy_text(out->group, sizeof(out->group), &p[pos], n);
    pos += n;

    out->valid = true;
    return true;
}

const char *fm_status_text(int status)
{
    switch (status) {
    case FM_STATUS_OK:     return "ok";
    case FM_ERR_UNKNOWN:   return "unknown parameter";
    case FM_ERR_READONLY:  return "read only";
    case FM_ERR_RANGE:     return "out of range";
    case FM_ERR_STATE:     return "rejected: stop the motor first";
    case FM_ERR_CMD:       return "bad command";
    case 11:               return "flash erase failed";
    case 12:               return "flash program failed";
    case 13:               return "flash verify failed";
    case 14:               return "flash operation failed";
    default:               return "error";
    }
}
