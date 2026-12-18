/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * UART7 transport and high level FOC client.
 */

#ifndef FM_LINK_H
#define FM_LINK_H

#include "fm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*fm_resp_cb_t)(uint8_t cmd, int8_t status,
                             const uint8_t *payload, uint16_t len, void *user);

void fm_link_init(void);
void fm_link_deinit(void);

bool fm_link_request(uint8_t cmd, const void *payload, uint16_t len,
                     fm_resp_cb_t cb, void *user);
bool fm_link_send(uint8_t cmd, const void *payload, uint16_t len);
bool fm_link_ready(void);

void fm_link_set_baud(int baud);
int  fm_link_baud(void);

/* High level commands.  They enqueue and return immediately. */
void fm_client_ping(void);
void fm_client_refresh_all(void);
void fm_client_start(int motor);
void fm_client_stop(int motor);
void fm_client_clear_fault(int motor);
void fm_client_set_speed(int motor, int32_t rpm);
void fm_client_set_torque(int motor, int32_t ma);
void fm_client_set_position(int motor, int32_t counts);
void fm_client_hold(int motor, int32_t id_ma, int32_t iq_ma,
                    int angle_ddeg, int ms);
void fm_client_ol_test(int motor, int32_t ma, int32_t rev_ms);
void fm_client_set_param(uint16_t id, int32_t raw);
void fm_client_set_param_index(int index, uint16_t id, int32_t raw);
void fm_client_save(void);
void fm_client_defaults(void);
void fm_client_reload(void);
void fm_client_reset_device(void);
void fm_client_get_sense(void);
void fm_client_get_feedback(void);
void fm_client_capture(int motor, int count, int decim);
void fm_client_stream(int period_ms, bool on);

#ifdef __cplusplus
}
#endif

#endif /* FM_LINK_H */
