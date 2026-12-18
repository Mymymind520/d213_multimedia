/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <rtthread.h>

#include "fm_model.h"
#include "fm_util.h"

static fm_state_t s_state;
static fm_param_t s_param[FM_PARAM_MAX];
static int s_param_count;
static bool s_params_ready;
static uint32_t s_serial;

static rt_mutex_t s_lock;

static fm_event_t s_ev[16];
static int s_ev_head;
static int s_ev_tail;

static fm_capture_sample_t s_cap[256];
static int s_cap_count;
static int s_cap_total;
static int s_cap_motor = -1;
static bool s_param_dirty;

static void lock(void)
{
    if (s_lock != NULL)
        rt_mutex_take(s_lock, RT_WAITING_FOREVER);
}

static void unlock(void)
{
    if (s_lock != NULL)
        rt_mutex_release(s_lock);
}

void fm_model_init(void)
{
    memset(&s_state, 0, sizeof(s_state));
    memset(s_param, 0, sizeof(s_param));
    s_param_count = 0;
    s_params_ready = false;
    s_param_dirty = false;
    s_serial = 1;
    s_ev_head = 0;
    s_ev_tail = 0;
    s_cap_count = 0;
    s_cap_total = 0;
    s_cap_motor = -1;

    if (s_lock == NULL)
        s_lock = rt_mutex_create("fm_model", RT_IPC_FLAG_PRIO);
}

void fm_model_snapshot(fm_state_t *out)
{
    lock();
    *out = s_state;
    unlock();
}

uint32_t fm_model_serial(void)
{
    uint32_t v;

    lock();
    v = s_serial;
    unlock();
    return v;
}

void fm_model_set_connected(uint8_t proto_ver, uint16_t param_count,
                            int32_t flash_seq)
{
    bool was;

    lock();
    was = s_state.connected;
    if (!was)
        s_state.reconnects++;
    s_state.connected = true;
    s_state.proto_ver = proto_ver;
    if (param_count > 0 && param_count <= FM_PARAM_MAX)
        s_state.param_count = param_count;
    s_state.flash_seq = flash_seq;
    s_state.last_rx_ms = fm_now_ms();
    s_serial++;
    unlock();
    if (!was)
        fm_model_post_event(FM_EV_CONNECTED, 0, 0, 0);
}

void fm_model_set_lost(void)
{
    bool was;

    lock();
    was = s_state.connected;
    s_state.connected = false;
    s_state.tele_valid = false;
    s_serial++;
    unlock();

    if (was)
        fm_model_post_event(FM_EV_LOST, 0, 0, 0);
}

void fm_model_set_tele(const fm_motor_tele_t *m,
                       int16_t vpsu_mv, int16_t vbus_mv, int16_t i12v_ma,
                       int16_t temp_dc, uint16_t board_fault,
                       uint16_t stream_div, uint16_t uptime_s)
{
    lock();
    memcpy(s_state.m, m, sizeof(s_state.m));
    s_state.vpsu_mv = vpsu_mv;
    s_state.vbus_mv = vbus_mv;
    s_state.i12v_ma = i12v_ma;
    s_state.temp_dc = temp_dc;
    s_state.board_fault = board_fault;
    s_state.stream_div = stream_div;
    s_state.uptime_s = uptime_s;
    s_state.tele_valid = true;
    s_state.tele_seq++;
    s_state.last_rx_ms = fm_now_ms();
    s_serial++;
    unlock();
}

void fm_model_set_feedback(int motor, const fm_feedback_t *fb)
{
    if (motor < 0 || motor >= FM_MOTOR_COUNT)
        return;
    lock();
    s_state.fb[motor] = *fb;
    s_serial++;
    unlock();
}

void fm_model_set_sense(const fm_sense_t *sense)
{
    lock();
    s_state.sense = *sense;
    s_serial++;
    unlock();
    fm_model_post_event(FM_EV_SENSE, 0, 0, 0);
}

void fm_model_set_stats(uint32_t rx, uint32_t tx, uint32_t crc,
                        uint32_t timeouts, uint32_t reconnects)
{
    lock();
    s_state.rx_frames = rx;
    s_state.tx_frames = tx;
    s_state.crc_errors = crc;
    s_state.timeouts = timeouts;
    s_state.reconnects = reconnects;
    unlock();
}

void fm_model_set_param_desc(int index, const fm_param_t *p)
{
    if (index < 0 || index >= FM_PARAM_MAX || p == NULL)
        return;
    lock();
    s_param[index] = *p;
    s_param[index].valid = true;
    if (index + 1 > s_param_count)
        s_param_count = index + 1;
    s_serial++;
    unlock();
}

void fm_model_param_placeholder(int index)
{
    fm_param_t *p;

    if (index < 0 || index >= FM_PARAM_MAX)
        return;
    lock();
    if (!s_param[index].valid) {
        p = &s_param[index];
        memset(p, 0, sizeof(*p));
        p->valid = true;
        p->flags = FM_PF_RO;
        p->max = 1;
        strncpy(p->label, "n/a", sizeof(p->label) - 1);
        strncpy(p->unit, "-", sizeof(p->unit) - 1);
        strncpy(p->group, "System", sizeof(p->group) - 1);
        if (index + 1 > s_param_count)
            s_param_count = index + 1;
        s_serial++;
    }
    unlock();
}

void fm_model_set_param_value(int index, int32_t value)
{
    if (index < 0 || index >= FM_PARAM_MAX)
        return;
    lock();
    s_param[index].value = value;
    s_param[index].valid = true;
    s_serial++;
    unlock();
}

void fm_model_set_all_values(const int32_t *values, int count)
{
    int i;

    if (values == NULL)
        return;
    if (count > FM_PARAM_MAX)
        count = FM_PARAM_MAX;

    lock();
    for (i = 0; i < count; i++)
        s_param[i].value = values[i];
    s_param_count = count;
    s_serial++;
    unlock();
}

int fm_model_param_count(void)
{
    int v;

    lock();
    v = s_param_count;
    if (v > FM_PARAM_MAX)
        v = FM_PARAM_MAX;
    unlock();
    return v;
}

bool fm_model_param_get(int index, fm_param_t *out)
{
    bool ok = false;

    if (out == NULL)
        return false;
    lock();
    if (index >= 0 && index < FM_PARAM_MAX) {
        *out = s_param[index];
        ok = s_param[index].valid;
    }
    unlock();
    return ok;
}

int fm_model_param_index_of_id(uint16_t id)
{
    int i;
    int found = -1;

    lock();
    for (i = 0; i < s_param_count; i++) {
        if (s_param[i].valid && s_param[i].id == id) {
            found = i;
            break;
        }
    }
    unlock();
    return found;
}

bool fm_model_param_get_id(uint16_t id, fm_param_t *out)
{
    int idx = fm_model_param_index_of_id(id);

    if (idx < 0)
        return false;
    return fm_model_param_get(idx, out);
}

bool fm_model_params_ready(void)
{
    int i;
    bool ok;

    lock();
    ok = (s_param_count > 0);
    if (ok) {
        for (i = 0; i < s_param_count; i++) {
            if (!s_param[i].valid) {
                ok = false;
                break;
            }
        }
    }
    unlock();
    return ok;
}

void fm_model_set_param_dirty(bool dirty)
{
    lock();
    s_param_dirty = dirty;
    unlock();
}

bool fm_model_param_dirty(void)
{
    bool v;

    lock();
    v = s_param_dirty;
    unlock();
    return v;
}

void fm_model_post_event(uint8_t kind, uint8_t cmd, int8_t status, int16_t arg)
{
    int next;

    lock();
    next = (s_ev_head + 1) % 16;
    if (next != s_ev_tail) {
        s_ev[s_ev_head].kind = kind;
        s_ev[s_ev_head].cmd = cmd;
        s_ev[s_ev_head].status = status;
        s_ev[s_ev_head].arg = arg;
        s_ev_head = next;
    }
    unlock();
}

bool fm_model_take_event(fm_event_t *ev)
{
    bool ok = false;

    lock();
    if (s_ev_tail != s_ev_head) {
        *ev = s_ev[s_ev_tail];
        s_ev_tail = (s_ev_tail + 1) % 16;
        ok = true;
    }
    unlock();
    return ok;
}

void fm_model_capture_reset(int motor, int total)
{
    lock();
    s_cap_motor = motor;
    s_cap_total = total;
    s_cap_count = 0;
    memset(s_cap, 0, sizeof(s_cap));
    unlock();
}

void fm_model_capture_chunk(int start, const int16_t *samples, int count, int total)
{
    int i;

    if (samples == NULL || count <= 0)
        return;
    if (start < 0)
        start = 0;

    lock();
    if (total > 0)
        s_cap_total = total;
    if (s_cap_total > 256)
        s_cap_total = 256;

    for (i = 0; i < count; i++) {
        int idx = start + i;
        int k;

        if (idx < 0 || idx >= 256)
            continue;
        for (k = 0; k < 8; k++)
            s_cap[idx].ch[k] = samples[i * 8 + k];
        if (idx + 1 > s_cap_count)
            s_cap_count = idx + 1;
    }
    unlock();
}

int fm_model_capture_count(void)
{
    int v;
    lock();
    v = s_cap_count;
    unlock();
    return v;
}

int fm_model_capture_total(void)
{
    int v;
    lock();
    v = s_cap_total;
    unlock();
    return v;
}

bool fm_model_capture_ready(void)
{
    bool ok;
    lock();
    ok = (s_cap_total > 0 && s_cap_count >= s_cap_total);
    unlock();
    return ok;
}

bool fm_model_capture_sample(int index, fm_capture_sample_t *out)
{
    bool ok = false;

    if (out == NULL)
        return false;
    lock();
    if (index >= 0 && index < s_cap_count) {
        *out = s_cap[index];
        ok = true;
    }
    unlock();
    return ok;
}
