/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Thread safe live model shared by the protocol thread and the UI.
 */

#ifndef FM_MODEL_H
#define FM_MODEL_H

#include "fm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FM_EV_ACK = 0,
    FM_EV_CONNECTED,
    FM_EV_LOST,
    FM_EV_PARAMS_READY,
    FM_EV_CAPTURE_DONE,
    FM_EV_SENSE,
    FM_EV_COUNT
};

typedef struct {
    uint8_t kind;
    uint8_t cmd;
    int8_t  status;
    int16_t arg;
} fm_event_t;

void     fm_model_init(void);

void     fm_model_snapshot(fm_state_t *out);
uint32_t fm_model_serial(void);

void     fm_model_set_connected(uint8_t proto_ver, uint16_t param_count,
                                int32_t flash_seq);
void     fm_model_set_lost(void);
void     fm_model_set_tele(const fm_motor_tele_t *m,
                           int16_t vpsu_mv, int16_t vbus_mv, int16_t i12v_ma,
                           int16_t temp_dc, uint16_t board_fault,
                           uint16_t stream_div, uint16_t uptime_s);
void     fm_model_set_feedback(int motor, const fm_feedback_t *fb);
void     fm_model_set_sense(const fm_sense_t *sense);
void     fm_model_set_stats(uint32_t rx, uint32_t tx, uint32_t crc,
                            uint32_t timeouts, uint32_t reconnects);

void     fm_model_set_param_desc(int index, const fm_param_t *p);
void     fm_model_param_placeholder(int index);
void     fm_model_set_param_value(int index, int32_t value);
void     fm_model_set_all_values(const int32_t *values, int count);
int      fm_model_param_count(void);
bool     fm_model_param_get(int index, fm_param_t *out);
bool     fm_model_param_get_id(uint16_t id, fm_param_t *out);
int      fm_model_param_index_of_id(uint16_t id);
bool     fm_model_params_ready(void);
void     fm_model_set_param_dirty(bool dirty);
bool     fm_model_param_dirty(void);

void     fm_model_post_event(uint8_t kind, uint8_t cmd, int8_t status, int16_t arg);
bool     fm_model_take_event(fm_event_t *ev);

void     fm_model_capture_reset(int motor, int total);
void     fm_model_capture_chunk(int start, const int16_t *samples, int count, int total);
int      fm_model_capture_count(void);
int      fm_model_capture_total(void);
bool     fm_model_capture_ready(void);
bool     fm_model_capture_sample(int index, fm_capture_sample_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FM_MODEL_H */
