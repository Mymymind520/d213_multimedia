/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * UART7 transport to the AT32F435 FOC_FAN board.
 *
 * A single RT-Thread worker owns the UART: it drains the receive FIFO,
 * decodes frames, runs one outstanding request at a time (with retries) and
 * refreshes the parameter descriptors / telemetry in the background.  UI
 * threads only enqueue requests, so a slow or missing board can never block
 * the LVGL render loop.
 */

#include <string.h>
#include <rtthread.h>
#include <rtdevice.h>

#include "fm_link.h"
#include "fm_proto.h"
#include "fm_model.h"
#include "fm_util.h"

#define FM_UART_NAME        "uart7"
#define FM_REQ_QUEUE        16
#define FM_REQ_PAYLOAD      32
#define FM_REQ_TIMEOUT_MS   320
#define FM_REQ_RETRIES      2
#define FM_READ_CHUNK       256
#define FM_THREAD_STACK     8192
#define FM_THREAD_PRIO      16

typedef struct {
    uint8_t      cmd;
    uint8_t      seq;
    uint8_t      len;
    uint8_t      data[FM_REQ_PAYLOAD];
    uint8_t      notify;
    int16_t      index;
    fm_resp_cb_t cb;
    void        *user;
} fm_req_t;

static rt_device_t      s_dev;
static rt_thread_t      s_thread;
static struct rt_mutex *s_q_lock;
static fm_parser_t      s_parser;

static fm_req_t s_q[FM_REQ_QUEUE];
static int      s_q_head, s_q_tail;

static fm_req_t s_pending;
static bool     s_has_pending;
static uint32_t s_deadline;
static int      s_retries;
static uint8_t  s_seq;

static bool     s_open;
static bool     s_connected;
static int      s_baud = 115200;
static int      s_want_baud = 115200;
static bool     s_reopen;
static uint32_t s_open_retry_ms;

static uint32_t s_last_rx;
static uint32_t s_last_tele;
static uint32_t s_last_ping;
static uint32_t s_last_sense;
static uint32_t s_last_fb;
static uint32_t s_last_stats;

static int      s_param_count;
static int      s_desc_idx;
static bool     s_desc_done;
static bool     s_get_all_done;

static int      s_cap_motor;
static int      s_cap_total;
static int      s_cap_decim;
static bool     s_cap_active;

static uint32_t s_rx_frames;
static uint32_t s_tx_frames;
static uint32_t s_crc_errors;
static uint32_t s_timeouts;
static uint32_t s_reconnects;

/* ------------------------------------------------------------------ queue */
static bool queue_push(const fm_req_t *r)
{
    bool ok = false;

    if (s_q_lock == NULL)
        return false;

    rt_mutex_take(s_q_lock, RT_WAITING_FOREVER);
    if (((s_q_head + 1) % FM_REQ_QUEUE) != s_q_tail) {
        s_q[s_q_head] = *r;
        s_q_head = (s_q_head + 1) % FM_REQ_QUEUE;
        ok = true;
    }
    rt_mutex_release(s_q_lock);
    return ok;
}

static bool queue_pop(fm_req_t *r)
{
    bool ok = false;

    if (s_q_lock == NULL)
        return false;

    rt_mutex_take(s_q_lock, RT_WAITING_FOREVER);
    if (s_q_tail != s_q_head) {
        *r = s_q[s_q_tail];
        s_q_tail = (s_q_tail + 1) % FM_REQ_QUEUE;
        ok = true;
    }
    rt_mutex_release(s_q_lock);
    return ok;
}

static bool queue_empty(void)
{
    bool empty;

    rt_mutex_take(s_q_lock, RT_WAITING_FOREVER);
    empty = (s_q_tail == s_q_head);
    rt_mutex_release(s_q_lock);
    return empty;
}

bool fm_link_request(uint8_t cmd, const void *payload, uint16_t len,
                     fm_resp_cb_t cb, void *user)
{
    fm_req_t r;

    if (len > FM_REQ_PAYLOAD)
        return false;
    memset(&r, 0, sizeof(r));
    r.cmd = cmd;
    r.len = (uint8_t)len;
    if (len && payload != NULL)
        memcpy(r.data, payload, len);
    r.cb = cb;
    r.user = user;
    return queue_push(&r);
}

bool fm_link_send(uint8_t cmd, const void *payload, uint16_t len)
{
    return fm_link_request(cmd, payload, len, NULL, NULL);
}

bool fm_link_ready(void)
{
    return s_open && s_connected;
}

int fm_link_baud(void)
{
    return s_baud;
}

void fm_link_set_baud(int baud)
{
    if (baud <= 0)
        baud = 115200;
    if (baud == s_baud && s_open)
        return;
    s_want_baud = baud;
    s_reopen = true;
    if (s_connected) {
        s_connected = false;
        fm_model_set_lost();
    }
}

/* ------------------------------------------------------------------- uart */
static void uart_close(void)
{
    if (s_dev != NULL) {
        rt_device_close(s_dev);
        s_dev = NULL;
    }
    s_open = false;
}

static bool uart_open(int baud)
{
    struct serial_configure cfg = RT_SERIAL_CONFIG_DEFAULT;

    s_dev = rt_device_find(FM_UART_NAME);
    if (s_dev == NULL) {
        rt_kprintf("foc_monitor: %s not found\n", FM_UART_NAME);
        return false;
    }

    rt_device_control(s_dev, RT_SERIAL_GET_CONFIG, &cfg);
    cfg.baud_rate = baud;
    cfg.data_bits = DATA_BITS_8;
    cfg.stop_bits = STOP_BITS_1;
    cfg.parity    = PARITY_NONE;
    cfg.bufsz     = 2048;
    rt_device_control(s_dev, RT_DEVICE_CTRL_CONFIG, &cfg);

    if (rt_device_open(s_dev,
#ifdef AIC_UART7_DMA_ENABLE_FLAG
                       RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_DMA_RX
#else
                       RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX
#endif
                       ) != RT_EOK) {
        rt_kprintf("foc_monitor: open %s failed\n", FM_UART_NAME);
        s_dev = NULL;
        return false;
    }

    fm_parser_init(&s_parser);
    s_baud = baud;
    s_open = true;
    s_connected = false;
    s_last_rx = fm_now_ms();
    rt_kprintf("foc_monitor: %s open at %d bps\n", FM_UART_NAME, baud);
    return true;
}

static void uart_write(const uint8_t *data, uint16_t len)
{
    if (!s_open || s_dev == NULL)
        return;
    if (rt_device_write(s_dev, 0, data, len) == len)
        s_tx_frames++;
}

/* --------------------------------------------------------------- requests */
static uint8_t next_seq(void)
{
    s_seq++;
    return s_seq;
}

static void send_pending(void)
{
    uint8_t frame[FM_REQ_PAYLOAD + 8];
    uint16_t n;

    n = fm_frame_build(frame, s_pending.cmd, s_seq, s_pending.data, s_pending.len);
    if (n == 0)
        return;
    uart_write(frame, n);
}

static void start_pending(const fm_req_t *r)
{
    s_pending = *r;
    s_seq = next_seq();
    s_pending.seq = s_seq;
    s_has_pending = true;
    s_deadline = fm_now_ms() + FM_REQ_TIMEOUT_MS;
    s_retries = 0;
    send_pending();
}

static bool notify_req(uint8_t cmd, const uint8_t *data, uint16_t len,
                       fm_resp_cb_t cb, void *user, int16_t index)
{
    fm_req_t r;

    if (len > FM_REQ_PAYLOAD)
        return false;
    memset(&r, 0, sizeof(r));
    r.cmd = cmd;
    r.len = (uint8_t)len;
    if (len && data != NULL)
        memcpy(r.data, data, len);
    r.notify = 1;
    r.index = index;
    r.cb = cb;
    r.user = user;
    return queue_push(&r);
}

static bool cmd_has_status(uint8_t cmd)
{
    switch (cmd) {
    case FM_CMD_SET_PARAM:
    case FM_CMD_SAVE:
    case FM_CMD_DEFAULTS:
    case FM_CMD_RELOAD:
    case FM_CMD_START:
    case FM_CMD_STOP:
    case FM_CMD_SET_SPEED:
    case FM_CMD_SET_TORQUE:
    case FM_CMD_CLEAR_FAULT:
    case FM_CMD_OL_TEST:
    case FM_CMD_HOLD:
    case FM_CMD_CAPTURE:
    case FM_CMD_SET_POS:
    case FM_CMD_RESET:
    case FM_CMD_STREAM:
        return true;
    default:
        return false;
    }
}

static void refresh_all_internal(void)
{
    s_desc_idx = 0;
    s_desc_done = false;
    s_get_all_done = false;
}

static void on_ping(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    uint16_t count;
    int32_t seq;
    bool was_connected;

    (void)cmd;
    (void)user;
    if (status != 0 || len < 7) {
        return;
    }

    was_connected = s_connected;
    count = fm_get_u16(&p[1]);
    seq = fm_get_i32(&p[3]);
    s_param_count = count;
    if (count > FM_PARAM_MAX)
        s_param_count = FM_PARAM_MAX;

    fm_model_set_connected(p[0], count, seq);
    s_connected = true;
    s_last_rx = fm_now_ms();

    if (!was_connected)
        refresh_all_internal();

    /* start the 50 ms telemetry stream */
    {
        uint8_t body[3];
        fm_put_u16(&body[0], 50);
        body[2] = 1;
        fm_link_request(FM_CMD_STREAM, body, 3, NULL, NULL);
    }
}

static void on_get_all(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    uint16_t count;
    int32_t values[FM_PARAM_MAX];
    int i;

    (void)cmd;
    (void)user;
    if (status != 0 || len < 2)
        return;

    count = fm_get_u16(p);
    if (count > FM_PARAM_MAX)
        count = FM_PARAM_MAX;
    if (len < 2 + count * 4)
        return;

    for (i = 0; i < (int)count; i++)
        values[i] = fm_get_i32(&p[2 + i * 4]);

    if (count > 0)
        s_param_count = count;
    fm_model_set_all_values(values, (int)count);
    s_get_all_done = true;
}

static void on_desc(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    fm_param_t desc;
    int index = (int)(intptr_t)user;

    (void)cmd;
    if (status == 0 && len > 1) {
        if (fm_decode_desc(p, len, &desc))
            fm_model_set_param_desc(index, &desc);
        else
            fm_model_param_placeholder(index);
    } else {
        fm_model_param_placeholder(index);
    }
    if (index + 1 >= s_desc_idx)
        s_desc_idx = index + 1;
    if (s_desc_idx >= s_param_count)
        s_desc_done = true;
}

static void on_set_param(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    int index = (int)(intptr_t)user;

    (void)cmd;
    if (status == 0 && len >= 5 && index >= 0) {
        fm_model_set_param_value(index, fm_get_i32(&p[1]));
        fm_model_set_param_dirty(true);
    }
}

static void on_get_sense(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    fm_sense_t sense;

    (void)cmd;
    (void)user;
    if (status != 0)
        return;
    memset(&sense, 0, sizeof(sense));
    if (fm_decode_sense(p, len, &sense))
        fm_model_set_sense(&sense);
}

static void on_feedback(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    fm_feedback_t fb[FM_MOTOR_COUNT];
    int i;

    (void)cmd;
    (void)user;
    if (status != 0 || len < FM_MOTOR_COUNT * FM_FEEDBACK_SIZE)
        return;
    if (!fm_decode_feedback(p, len, fb))
        return;
    for (i = 0; i < FM_MOTOR_COUNT; i++)
        fm_model_set_feedback(i, &fb[i]);
}

static void on_defaults(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    (void)cmd;
    (void)p;
    (void)len;
    (void)user;
    if (status == 0) {
        fm_model_set_param_dirty(false);
        refresh_all_internal();
    }
}

static void on_save(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    (void)cmd;
    (void)p;
    (void)len;
    (void)user;
    if (status == 0)
        fm_model_set_param_dirty(false);
}

static void on_capture_armed(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user);
static void cap_read_next(int start);

static void on_cap_read(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    int start = (int)(intptr_t)user;
    int total;
    int n;
    int16_t samples[8 * 30];
    int i, k;

    (void)cmd;
    if (status != 0 || len < 2) {
        s_cap_active = false;
        fm_model_post_event(FM_EV_CAPTURE_DONE, 0, -1, 0);
        return;
    }

    total = fm_get_u16(p);
    n = (len - 2) / 16;
    if (n > 30)
        n = 30;

    for (i = 0; i < n; i++) {
        for (k = 0; k < 8; k++)
            samples[i * 8 + k] = (int16_t)fm_get_u16(&p[2 + i * 16 + k * 2]);
    }

    if (n > 0)
        fm_model_capture_chunk(start, samples, n, total);

    if (start + n < total && n > 0) {
        cap_read_next(start + n);
    } else {
        s_cap_active = false;
        fm_model_post_event(FM_EV_CAPTURE_DONE, 0, 0, total);
    }
}

static void cap_read_next(int start)
{
    uint8_t body[2];

    fm_put_u16(body, (uint16_t)start);
    if (!fm_link_request(FM_CMD_CAP_READ, body, 2, on_cap_read, (void *)(intptr_t)start))
        s_cap_active = false;
}

static void on_capture_armed(uint8_t cmd, int8_t status, const uint8_t *p, uint16_t len, void *user)
{
    (void)cmd;
    (void)p;
    (void)len;
    (void)user;

    if (status != 0) {
        s_cap_active = false;
        fm_model_post_event(FM_EV_CAPTURE_DONE, 0, status, 0);
        return;
    }

    fm_model_capture_reset(s_cap_motor, s_cap_total);
    s_cap_active = true;
    cap_read_next(0);
}

void fm_client_capture(int motor, int count, int decim)
{
    uint8_t body[4];

    if (motor < 0 || motor >= FM_MOTOR_COUNT)
        return;
    if (count <= 0)
        count = 256;
    if (count > 256)
        count = 256;
    if (decim < 1)
        decim = 1;
    if (decim > 255)
        decim = 255;

    s_cap_motor = motor;
    s_cap_total = count;
    s_cap_decim = decim;

    body[0] = (uint8_t)motor;
    fm_put_u16(&body[1], (uint16_t)count);
    body[3] = (uint8_t)decim;
    fm_link_request(FM_CMD_CAPTURE, body, 4, on_capture_armed, NULL);
}

/* --------------------------------------------------------------- decoder */
static void handle_frame(const fm_frame_t *f)
{
    s_last_rx = fm_now_ms();

    if (f->type == FM_CMD_TELE) {
        fm_motor_tele_t m[FM_MOTOR_COUNT];
        int16_t psu = 0, vbus = 0, i12v = 0, temp = 0;
        uint16_t bf = 0, div = 0, up = 0;

        if (fm_decode_tele(f->payload, f->len, m, &psu, &vbus, &i12v,
                           &temp, &bf, &div, &up)) {
            fm_model_set_tele(m, psu, vbus, i12v, temp, bf, div, up);
            s_last_tele = fm_now_ms();
            if (!s_connected) {
                s_connected = true;
                fm_model_set_connected(FM_PROTO_VERSION, s_param_count, 0);
                refresh_all_internal();
                fm_link_request(FM_CMD_PING, NULL, 0, on_ping, NULL);
            }
        }
        return;
    }

    if (f->type == FM_CMD_FEEDBACK) {
        on_feedback(f->type, 0, f->payload, f->len, NULL);
        /* still allow it to complete a pending request */
    }

    if (!s_has_pending)
        return;
    if (f->type != s_pending.cmd || f->seq != s_pending.seq)
        return;
    {
        int8_t status = 0;
        uint16_t len = f->len;

        if (cmd_has_status(f->type) && len >= 1)
            status = (int8_t)f->payload[0];

        if (s_pending.cb != NULL)
            s_pending.cb(f->type, status, f->payload, len, s_pending.user);

        if (s_pending.notify)
            fm_model_post_event(FM_EV_ACK, f->type, status, s_pending.index);

        s_has_pending = false;
    }
}

/* ---------------------------------------------------------- house keeping */
static void periodic(void)
{
    uint32_t now = fm_now_ms();

    if (!s_open) {
        if ((int32_t)(now - s_open_retry_ms) >= 0) {
            if (uart_open(s_want_baud)) {
                s_reopen = false;
            } else {
                s_open_retry_ms = now + 1000;
            }
        }
        return;
    }

    if (s_connected && (uint32_t)(now - s_last_rx) > 1800u) {
        s_connected = false;
        fm_model_set_lost();
    }

    if (!s_connected || (uint32_t)(now - s_last_tele) > 1500u) {
        if ((uint32_t)(now - s_last_ping) > 700u && queue_empty() && !s_has_pending) {
            s_last_ping = now;
            fm_link_request(FM_CMD_PING, NULL, 0, on_ping, NULL);
        }
    }

    if (s_connected) {
        if (!s_get_all_done && queue_empty() && !s_has_pending)
            fm_link_request(FM_CMD_GET_ALL, NULL, 0, on_get_all, NULL);

        if (!s_desc_done && s_param_count > 0 && s_desc_idx < s_param_count &&
            queue_empty() && !s_has_pending) {
            uint8_t body[2];
            fm_put_u16(body, (uint16_t)s_desc_idx);
            if (!fm_link_request(FM_CMD_GET_DESC, body, 2, on_desc,
                                 (void *)(intptr_t)s_desc_idx))
                s_desc_done = true;
        }

        if ((uint32_t)(now - s_last_sense) > 2500u && queue_empty() && !s_has_pending) {
            s_last_sense = now;
            fm_link_request(FM_CMD_GET_SENSE, NULL, 0, on_get_sense, NULL);
        }

        if ((uint32_t)(now - s_last_fb) > 450u && queue_empty() && !s_has_pending) {
            s_last_fb = now;
            fm_link_request(FM_CMD_FEEDBACK, NULL, 0, NULL, NULL);
        }
    }

    if ((uint32_t)(now - s_last_stats) > 1000u) {
        s_last_stats = now;
        s_crc_errors = s_parser.bad_crc;
        fm_model_set_stats(s_rx_frames, s_tx_frames, s_crc_errors,
                           s_timeouts, s_reconnects);
    }
}

static void link_thread(void *arg)
{
    uint8_t buf[FM_READ_CHUNK];
    fm_frame_t frames[3];
    uint32_t now;

    (void)arg;

    s_open_retry_ms = fm_now_ms();

    while (1) {
        if (s_reopen) {
            uart_close();
            s_reopen = false;
            s_open_retry_ms = fm_now_ms();
        }

        if (!s_open) {
            periodic();
            rt_thread_mdelay(20);
            continue;
        }

        while (1) {
            rt_size_t n = rt_device_read(s_dev, 0, buf, sizeof(buf));
            int i, got;

            if (n == 0)
                break;

            got = fm_parser_feed(&s_parser, buf, (int)n, frames, 3);
            for (i = 0; i < got; i++) {
                s_rx_frames++;
                handle_frame(&frames[i]);
            }
        }

        now = fm_now_ms();

        if (!s_has_pending) {
            fm_req_t r;
            if (queue_pop(&r))
                start_pending(&r);
        }

        if (s_has_pending) {
            if ((int32_t)(now - s_deadline) >= 0) {
                if (s_retries < FM_REQ_RETRIES) {
                    s_retries++;
                    s_deadline = now + FM_REQ_TIMEOUT_MS;
                    send_pending();
                } else {
                    s_timeouts++;
                    s_has_pending = false;
                    if (s_pending.notify)
                        fm_model_post_event(FM_EV_ACK, s_pending.cmd, -1, s_pending.index);
                    if (s_pending.cb != NULL)
                        s_pending.cb(s_pending.cmd, -1, NULL, 0, s_pending.user);
                }
            }
        }

        periodic();
        rt_thread_mdelay(2);
    }
}

void fm_link_init(void)
{
    if (s_thread != NULL)
        return;

    memset(&s_pending, 0, sizeof(s_pending));
    s_has_pending = false;
    s_q_head = s_q_tail = 0;
    s_param_count = 0;
    s_desc_idx = 0;
    s_desc_done = false;
    s_get_all_done = false;
    s_cap_active = false;

    s_q_lock = rt_mutex_create("fm_q", RT_IPC_FLAG_PRIO);
    if (s_q_lock == NULL) {
        rt_kprintf("foc_monitor: create queue mutex failed\n");
        return;
    }

    fm_parser_init(&s_parser);

    s_want_baud = s_baud;
    s_reopen = false;
    s_open_retry_ms = fm_now_ms();

    s_thread = rt_thread_create("fm_link", link_thread, NULL,
                                FM_THREAD_STACK, FM_THREAD_PRIO, 10);
    if (s_thread != NULL)
        rt_thread_startup(s_thread);
    else
        rt_kprintf("foc_monitor: create link thread failed\n");
}

void fm_link_deinit(void)
{
    if (s_thread != NULL) {
        rt_thread_delete(s_thread);
        s_thread = NULL;
    }
    uart_close();
}

/* ----------------------------------------------------------- high level */
void fm_client_ping(void)
{
    fm_link_request(FM_CMD_PING, NULL, 0, on_ping, NULL);
}

void fm_client_refresh_all(void)
{
    refresh_all_internal();
    fm_link_request(FM_CMD_PING, NULL, 0, on_ping, NULL);
}

void fm_client_start(int motor)
{
    uint8_t m = (uint8_t)motor;
    notify_req(FM_CMD_START, &m, 1, NULL, NULL, 0);
}

void fm_client_stop(int motor)
{
    uint8_t m = (uint8_t)motor;
    notify_req(FM_CMD_STOP, &m, 1, NULL, NULL, 0);
}

void fm_client_clear_fault(int motor)
{
    uint8_t m = (uint8_t)motor;
    notify_req(FM_CMD_CLEAR_FAULT, &m, 1, NULL, NULL, 0);
}

void fm_client_set_speed(int motor, int32_t rpm)
{
    uint8_t b[5];
    b[0] = (uint8_t)motor;
    fm_put_i32(&b[1], rpm);
    notify_req(FM_CMD_SET_SPEED, b, 5, NULL, NULL, 0);
}

void fm_client_set_torque(int motor, int32_t ma)
{
    uint8_t b[5];
    b[0] = (uint8_t)motor;
    fm_put_i32(&b[1], ma);
    notify_req(FM_CMD_SET_TORQUE, b, 5, NULL, NULL, 0);
}

void fm_client_set_position(int motor, int32_t counts)
{
    uint8_t b[5];
    b[0] = (uint8_t)motor;
    fm_put_i32(&b[1], counts);
    notify_req(FM_CMD_SET_POS, b, 5, NULL, NULL, 0);
}

void fm_client_hold(int motor, int32_t id_ma, int32_t iq_ma,
                    int angle_ddeg, int ms)
{
    uint8_t b[13];
    b[0] = (uint8_t)motor;
    fm_put_i32(&b[1], id_ma);
    fm_put_i32(&b[5], iq_ma);
    fm_put_u16(&b[9], (uint16_t)angle_ddeg);
    fm_put_u16(&b[11], (uint16_t)ms);
    notify_req(FM_CMD_HOLD, b, 13, NULL, NULL, 0);
}

void fm_client_ol_test(int motor, int32_t ma, int32_t rev_ms)
{
    uint8_t b[9];
    b[0] = (uint8_t)motor;
    fm_put_i32(&b[1], ma);
    fm_put_i32(&b[5], rev_ms);
    notify_req(FM_CMD_OL_TEST, b, 9, NULL, NULL, 0);
}

void fm_client_set_param(uint16_t id, int32_t raw)
{
    uint8_t b[6];
    fm_put_u16(&b[0], id);
    fm_put_i32(&b[2], raw);
    fm_link_request(FM_CMD_SET_PARAM, b, 6, NULL, NULL);
}

void fm_client_set_param_index(int index, uint16_t id, int32_t raw)
{
    uint8_t b[6];
    fm_req_t r;

    fm_put_u16(&b[0], id);
    fm_put_i32(&b[2], raw);

    memset(&r, 0, sizeof(r));
    r.cmd = FM_CMD_SET_PARAM;
    r.len = 6;
    memcpy(r.data, b, 6);
    r.index = (int16_t)index;
    r.cb = on_set_param;
    r.user = (void *)(intptr_t)index;
    r.notify = 1;
    queue_push(&r);
}

void fm_client_save(void)
{
    notify_req(FM_CMD_SAVE, NULL, 0, on_save, NULL, 0);
}

void fm_client_defaults(void)
{
    notify_req(FM_CMD_DEFAULTS, NULL, 0, on_defaults, NULL, 0);
}

void fm_client_reload(void)
{
    notify_req(FM_CMD_RELOAD, NULL, 0, on_defaults, NULL, 0);
}

void fm_client_reset_device(void)
{
    notify_req(FM_CMD_RESET, NULL, 0, NULL, NULL, 0);
}

void fm_client_get_sense(void)
{
    fm_link_request(FM_CMD_GET_SENSE, NULL, 0, on_get_sense, NULL);
}

void fm_client_get_feedback(void)
{
    fm_link_request(FM_CMD_FEEDBACK, NULL, 0, NULL, NULL);
}

void fm_client_stream(int period_ms, bool on)
{
    uint8_t b[3];
    fm_put_u16(&b[0], (uint16_t)period_ms);
    b[2] = on ? 1 : 0;
    notify_req(FM_CMD_STREAM, b, 3, NULL, NULL, 0);
}
