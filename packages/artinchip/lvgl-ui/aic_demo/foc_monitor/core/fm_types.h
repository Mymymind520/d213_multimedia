/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Shared data types of the FOC dual motor monitor.
 * This header is deliberately free of LVGL and RT-Thread dependencies so the
 * protocol layer can be unit tested on a host.
 */

#ifndef FM_TYPES_H
#define FM_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FM_MOTOR_COUNT       2
#define FM_PARAM_MAX         96
#define FM_FEEDBACK_SIZE     32
#define FM_TELE_SIZE         76

/* Motor states, mirror of foc_motor.h */
enum {
    FM_ST_IDLE = 0,
    FM_ST_ALIGN,
    FM_ST_RUN,
    FM_ST_STOP,
    FM_ST_FAULT,
    FM_ST_OLTEST,
    FM_ST_HOLD,
    FM_ST_COUNT
};

/* Fault bits, mirror of foc_motor.h */
#define FM_FAULT_OC     0x0001
#define FM_FAULT_OV     0x0002
#define FM_FAULT_UV     0x0004
#define FM_FAULT_OT     0x0008
#define FM_FAULT_HALL   0x0010
#define FM_FAULT_ENC    0x0020
#define FM_FAULT_HW     0x0040
#define FM_FAULT_START  0x0080
#define FM_FAULT_PARAM  0x0100

/* Parameter flags */
#define FM_PF_RW        0x01
#define FM_PF_SAVE      0x02
#define FM_PF_RO        0x04

/* Control modes (mX_ctrl_mode) */
enum {
    FM_MODE_IF = 0,
    FM_MODE_VF,
    FM_MODE_COAST,
    FM_MODE_DQ,
    FM_MODE_CURRENT,
    FM_MODE_SPEED,
    FM_MODE_POSITION,
    FM_MODE_COUNT
};

/* Position source (mX_pos_src) */
enum {
    FM_POS_OPEN = 0,
    FM_POS_HALL,
    FM_POS_ENCODER
};

typedef struct {
    uint16_t state;
    uint16_t fault;
    int16_t  speed;         /* rpm */
    int16_t  speed_ref;     /* rpm */
    int16_t  i_u, i_v, i_w; /* mA */
    int16_t  id, iq;        /* mA */
    int16_t  id_ref, iq_ref;
    int16_t  vd, vq;        /* mV */
    int16_t  power_w10;     /* 0.1 W */
    uint16_t angle;         /* electrical angle, 0..65535 */
} fm_motor_tele_t;

typedef struct {
    int32_t  enc_raw;
    int32_t  enc_total;
    int32_t  enc_delta;
    int32_t  enc_speed;
    int16_t  hall_bits;
    int16_t  hall_sector;
    int16_t  dir;
    int16_t  z_level;
    uint16_t el_angle;
    uint16_t hall_steps;
    int32_t  z_count;
} fm_feedback_t;

typedef struct {
    bool     valid;
    int32_t  psu_mv;
    int32_t  vbus_mv;
    int32_t  i12v_ma;
    int32_t  temp_dc;
    int32_t  errors;
    uint8_t  present;
    int32_t  pin_mv[4];
} fm_sense_t;

/* Snapshot handed to the UI.  Values are copied under the model lock. */
typedef struct {
    bool     connected;
    bool     tele_valid;
    uint8_t  proto_ver;
    uint16_t param_count;
    int32_t  flash_seq;
    uint16_t uptime_s;
    uint16_t stream_div;
    uint16_t board_fault;
    uint32_t tele_seq;
    int16_t  vpsu_mv;
    int16_t  vbus_mv;
    int16_t  i12v_ma;
    int16_t  temp_dc;
    uint32_t last_rx_ms;
    uint32_t rx_frames;
    uint32_t tx_frames;
    uint32_t crc_errors;
    uint32_t timeouts;
    uint32_t reconnects;
    fm_motor_tele_t m[FM_MOTOR_COUNT];
    fm_feedback_t   fb[FM_MOTOR_COUNT];
    fm_sense_t      sense;
} fm_state_t;

typedef struct {
    bool     valid;
    uint16_t id;
    uint8_t  dec;
    uint8_t  flags;
    int32_t  min;
    int32_t  max;
    int32_t  def;
    int32_t  value;
    char     label[28];
    char     unit[12];
    char     group[14];
} fm_param_t;

/* One capture sample: 8 channels, see foc_motor.c */
typedef struct {
    int16_t ch[8];          /* iu, iv, iw, angle, duty_u, duty_v, duty_w, iq */
} fm_capture_sample_t;

#ifdef __cplusplus
}
#endif

#endif /* FM_TYPES_H */
