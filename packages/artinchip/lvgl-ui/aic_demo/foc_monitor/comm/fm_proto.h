/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Wire format of the AT32F435 FOC_FAN protocol (v11):
 *
 *   0xA5 0x5A | len(2) | type(1) | seq(1) | payload(len) | crc16(2)
 *
 * len and crc cover [len .. payload].  CRC is CRC-16/CCITT-FALSE.
 */

#ifndef FM_PROTO_H
#define FM_PROTO_H

#include "fm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FM_PROTO_SOF0        0xA5
#define FM_PROTO_SOF1        0x5A
#define FM_PROTO_MAX_PAYLOAD 512
#define FM_PROTO_VERSION     11

#define FM_CMD_PING          0x01
#define FM_CMD_GET_DESC      0x02
#define FM_CMD_GET_PARAM     0x03
#define FM_CMD_SET_PARAM     0x04
#define FM_CMD_SAVE          0x05
#define FM_CMD_DEFAULTS      0x06
#define FM_CMD_RELOAD        0x07
#define FM_CMD_TELE          0x08
#define FM_CMD_START         0x09
#define FM_CMD_STOP          0x0A
#define FM_CMD_SET_SPEED     0x0B
#define FM_CMD_SET_TORQUE    0x0C
#define FM_CMD_CLEAR_FAULT   0x0D
#define FM_CMD_GET_TELE      0x0E
#define FM_CMD_RESET         0x0F
#define FM_CMD_STREAM        0x10
#define FM_CMD_GET_ALL       0x11
#define FM_CMD_GET_SENSE     0x12
#define FM_CMD_OL_TEST       0x13
#define FM_CMD_FEEDBACK      0x14
#define FM_CMD_HOLD          0x15
#define FM_CMD_CAPTURE       0x16
#define FM_CMD_CAP_READ      0x17
#define FM_CMD_Z_EVENTS      0x18
#define FM_CMD_Z_RESET       0x19
#define FM_CMD_SET_POS       0x1A

#define FM_STATUS_OK         0
#define FM_ERR_UNKNOWN      (-1)
#define FM_ERR_READONLY     (-2)
#define FM_ERR_RANGE        (-3)
#define FM_ERR_STATE        (-4)
#define FM_ERR_CMD          (-5)

typedef struct {
    uint8_t  type;
    uint8_t  seq;
    uint16_t len;
    uint8_t  payload[FM_PROTO_MAX_PAYLOAD];
} fm_frame_t;

typedef struct {
    uint8_t  buf[FM_PROTO_MAX_PAYLOAD + 32];
    uint16_t len;
    uint32_t bad_crc;
} fm_parser_t;

uint16_t fm_crc16(const uint8_t *data, uint32_t len);
uint16_t fm_frame_build(uint8_t *out, uint8_t type, uint8_t seq,
                        const uint8_t *payload, uint16_t len);

void     fm_parser_init(fm_parser_t *p);
int      fm_parser_feed(fm_parser_t *p, const uint8_t *data, int len,
                        fm_frame_t *out, int max_out);

uint16_t fm_get_u16(const uint8_t *p);
uint32_t fm_get_u32(const uint8_t *p);
int32_t  fm_get_i32(const uint8_t *p);
void     fm_put_u16(uint8_t *p, uint16_t v);
void     fm_put_u32(uint8_t *p, uint32_t v);
void     fm_put_i32(uint8_t *p, int32_t v);

/* Decoders, all return false when the payload is malformed. */
bool fm_decode_tele(const uint8_t *p, uint16_t len, fm_motor_tele_t m[FM_MOTOR_COUNT],
                    int16_t *vpsu_mv, int16_t *vbus_mv, int16_t *i12v_ma,
                    int16_t *temp_dc, uint16_t *board_fault,
                    uint16_t *stream_div, uint16_t *uptime_s);
bool fm_decode_feedback(const uint8_t *p, uint16_t len, fm_feedback_t fb[FM_MOTOR_COUNT]);
bool fm_decode_sense(const uint8_t *p, uint16_t len, fm_sense_t *sense);
bool fm_decode_desc(const uint8_t *p, uint16_t len, fm_param_t *out);
bool fm_decode_motor_tele(const uint8_t *p, uint16_t len, fm_motor_tele_t *out);

const char *fm_status_text(int status);

#ifdef __cplusplus
}
#endif

#endif /* FM_PROTO_H */
