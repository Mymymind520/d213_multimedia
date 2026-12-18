/*
 * Copyright (C) 2020-2025 ArtInChip Technology Co. Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 *  Author: <jun.ma@artinchip.com>
 *  Desc: middle media audio render component
 */

#include "mm_audio_render_component.h"
#include <pthread.h>
#include <malloc.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <inttypes.h>

#include "mpp_log.h"
#include "mpp_list.h"
#include "mpp_mem.h"
#include "aic_message.h"
#include "mpp_decoder.h"
#include "aic_audio_render_manager.h"
#include "aic_audio_decoder.h"

#define AUDIO_RENDER_INPORT_SEND_ALL_FRAME_FLAG  0x02
#define AUDIO_RENDER_WAIT_FRAME_INTERVAL (10 * 1000 * 1000)
#define AUDIO_RENDER_WAIT_FRAME_MAX_TIME (8 * 1000 * 1000)

//#define AUDIO_RENDRE_DUMP_ENABLE
#ifdef AUDIO_RENDRE_DUMP_ENABLE
#define AUDIO_RENDRE_DUMP_FILEPATH "/sdcard/audio.pcm"
#endif


typedef struct mm_audio_render_data {
    MM_STATE_TYPE state;
    pthread_mutex_t state_lock;
    mm_callback *p_callback;
    void *p_app_data;
    mm_handle h_self;

    mm_port_param port_param;
    mm_param_port_def in_port_def[2];
    mm_param_port_def out_port_def[2];

    mm_bind_info in_port_bind[2];
    mm_bind_info out_port_bind[2];

    pthread_t thread_id;
    struct aic_message_queue s_msg;

    struct aic_audio_render *render;
    struct aic_audio_render_attr audio_render_attr;
    struct aic_audio_frame frame;
    s32 volume;
    s32 volume_change;
    s32 layer_id;
    s32 dev_id;

    MM_TIME_CLOCK_STATE clock_state;

    MM_BOOL audio_render_init_flag;
    MM_BOOL frame_end_flag;
    MM_BOOL flags;
    MM_BOOL frame_fisrt_show_flag;
    MM_BOOL wait_ready_frame_flag;
    MM_BOOL debug_en;

    u32 receive_frame_num;
    u32 show_frame_ok_num;
    u32 show_frame_fail_num;
    u32 giveback_frame_fail_num;
    u32 giveback_frame_ok_num;
    u32 drop_frame_num;
    u32 disp_frame_num;

    s64 pre_frame_pts;
    s64 first_frame_pts;
    s64 pre_correct_media_time;
    s64 cur_correct_media_time;

#ifdef AUDIO_RENDRE_DUMP_ENABLE
    s32 dump_audio_fd;
    s8  *p_dump_audio_file_path;
#endif

} mm_audio_render_data;

static void *mm_audio_render_component_thread(void *p_thread_data);
static void mm_audio_render_show_debug_info(mm_audio_render_data *p_audio_render_data);


static s32 mm_audio_render_send_command(mm_handle h_component,
                                        MM_COMMAND_TYPE cmd, u32 param1,
                                        void *p_cmd_data)
{
    s32 error = MM_ERROR_NONE;
    mm_audio_render_data *p_audio_render_data;
    struct aic_message s_msg;

    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);
    s_msg.message_id = cmd;
    s_msg.param = param1;
    s_msg.data_size = 0;

    //now not use always NULL
    if (p_cmd_data != NULL) {
        s_msg.data = p_cmd_data;
        s_msg.data_size = strlen((char *)p_cmd_data);
    }
    if (MM_COMMAND_EOS == (s32)cmd) {
        p_audio_render_data->frame_end_flag = MM_TRUE;
    }
    aic_msg_put(&p_audio_render_data->s_msg, &s_msg);
    return error;
}

static s32 mm_audio_render_get_parameter(mm_handle h_component,
                                         MM_INDEX_TYPE index, void *p_param)
{
    mm_audio_render_data *p_audio_render_data;
    s32 error = MM_ERROR_NONE;

    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);

    switch (index) {
        case MM_INDEX_VENDOR_AUDIO_RENDER_VOLUME: {
            aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_GET_VOL,
                &((mm_param_audio_volume *)p_param)->volume);
            break;
        }
        default:
            error = MM_ERROR_UNSUPPORT;
            break;
    }

    return error;
}

static s32 mm_audio_render_set_parameter(mm_handle h_component,
                                         MM_INDEX_TYPE index, void *p_param)
{
    mm_audio_render_data *p_audio_render_data;
    s32 error = MM_ERROR_NONE;

    mm_param_frame_end *p_frame_end;
    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);
    if (p_param == NULL) {
        loge("param error!!!\n");
        return MM_ERROR_BAD_PARAMETER;
    }
    switch ((s32)index) {
        case MM_INDEX_VENDOR_STREAM_FRAME_END:
            p_frame_end = (mm_param_frame_end *)p_param;
            if (p_frame_end->b_frame_end == MM_TRUE) {
                p_audio_render_data->frame_end_flag = MM_TRUE;
                logi("setup frame_end_flag\n");
            } else {
                p_audio_render_data->frame_end_flag = MM_FALSE;
                logi("cancel frame_end_flag\n");
            }
            break;

        case MM_INDEX_VENDOR_AUDIO_RENDER_VOLUME: {
            s32 vol = ((mm_param_audio_volume *)p_param)->volume;
            if (vol < 0) {
                p_audio_render_data->volume = 0;
            } else if (vol < 101) {
                p_audio_render_data->volume = vol;
            } else {
                p_audio_render_data->volume = 100;
            }
            p_audio_render_data->volume_change = 1;

            logd("volume:%d,change:%d\n",
                 p_audio_render_data->volume,
                 p_audio_render_data->volume_change);

            break;
        }

        case MM_INDEX_PARAM_PRINT_DEBUG_INFO:
            p_audio_render_data->debug_en = ((mm_param_u32 *)p_param)->u32;
            mm_audio_render_show_debug_info(p_audio_render_data);
            break;

        default:
            break;
    }
    return error;
}

static s32 mm_audio_render_get_config(mm_handle h_component,
                                      MM_INDEX_TYPE index,
                                      void *p_config)
{
    s32 error = MM_ERROR_NONE;
    mm_audio_render_data *p_audio_render_data;

    if (!h_component || !p_config) {
        loge("h_component or p_config is null.\n");
        return MM_ERROR_NULL_POINTER;
    }

    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);

    switch (index) {
        case MM_INDEX_CONFIG_TIME_CUR_MEDIA_TIME:
            ((mm_time_config_timestamp*)p_config)->timestamp =
                p_audio_render_data->cur_correct_media_time;
            break;

        default:
            break;
    }
    return error;
}

static s32 mm_audio_render_set_config(mm_handle h_component,
                                      MM_INDEX_TYPE index, void *p_config)
{
    s32 error = MM_ERROR_NONE;
    mm_audio_render_data *p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);

    switch (index) {
        case MM_INDEX_CONFIG_TIME_POSITION:
            //1 reset flag
            p_audio_render_data->frame_fisrt_show_flag = MM_TRUE;
            p_audio_render_data->flags = 0;
            p_audio_render_data->clock_state =
                MM_TIME_CLOCK_STATE_WAITING_FOR_START_TIME;
            // 2 reset render
            //aic_audio_render_reset(p_audio_render_data->render);
            aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_CLEAR_CACHE, NULL);
            break;

        case MM_INDEX_CONFIG_TIME_CLOCK_STATE: {
            mm_time_config_clock_state *p_state =
                (mm_time_config_clock_state *)p_config;
            p_audio_render_data->clock_state = p_state->state;
            logi("[%s:%d]p_audio_render_data->clock_state:%d\n", __FUNCTION__,
                   __LINE__, p_audio_render_data->clock_state);
            break;
        }

        case MM_INDEX_VENDOR_AUDIO_RENDER_INIT:
#if !defined(AIC_USING_I2S0) && !defined(AIC_USING_I2S1) && !defined(AIC_USING_AUDIO)
            loge("Not config audio device\n");
            error = MM_ERROR_UNDEFINED;
#endif
            break;

        default:
            break;
    }
    return error;
}

static s32 mm_audio_render_get_state(mm_handle h_component,
                                     MM_STATE_TYPE *p_state)
{
    mm_audio_render_data *p_audio_render_data;
    s32 error = MM_ERROR_NONE;
    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);

    pthread_mutex_lock(&p_audio_render_data->state_lock);
    *p_state = p_audio_render_data->state;
    pthread_mutex_unlock(&p_audio_render_data->state_lock);

    return error;
}

static s32 mm_audio_render_bind_request(mm_handle h_comp, u32 port,
                                        mm_handle h_bind_comp, u32 bind_port)
{
    s32 error = MM_ERROR_NONE;
    mm_param_port_def *p_port;
    mm_bind_info *p_bind_info;

    mm_audio_render_data *p_audio_render_data;
    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_comp)->p_comp_private);
    if (p_audio_render_data->state != MM_STATE_LOADED) {
        loge(
            "Component is not in MM_STATE_LOADED,it is in%d,it can not tunnel\n",
            p_audio_render_data->state);
        return MM_ERROR_INVALID_STATE;
    }

    if (port == AUDIO_RENDER_PORT_IN_AUDIO_INDEX) {
        p_port =
            &p_audio_render_data->in_port_def[AUDIO_RENDER_PORT_IN_AUDIO_INDEX];
        p_bind_info =
            &p_audio_render_data->in_port_bind[AUDIO_RENDER_PORT_IN_AUDIO_INDEX];

    } else if (port == AUDIO_RENDER_PORT_IN_CLOCK_INDEX) {
        p_port =
            &p_audio_render_data->in_port_def[AUDIO_RENDER_PORT_IN_CLOCK_INDEX];
        p_bind_info =
            &p_audio_render_data->in_port_bind[AUDIO_RENDER_PORT_IN_CLOCK_INDEX];
    } else {
        loge("component can not find port:%u\n", port);
        return MM_ERROR_BAD_PARAMETER;
    }

    // cancle setup tunnel
    if (NULL == h_bind_comp && 0 == bind_port) {
        p_bind_info->flag = MM_FALSE;
        p_bind_info->port_index = bind_port;
        p_bind_info->p_bind_comp = h_bind_comp;
        return MM_ERROR_NONE;
    }

    if (p_port->dir == MM_DIR_OUTPUT) {
        p_bind_info->port_index = bind_port;
        p_bind_info->p_bind_comp = h_bind_comp;
        p_bind_info->flag = MM_TRUE;
    } else if (p_port->dir == MM_DIR_INPUT) {
        mm_param_port_def bind_port_def;
        bind_port_def.port_index = bind_port;

        mm_get_parameter(h_bind_comp, MM_INDEX_PARAM_PORT_DEFINITION,
                         &bind_port_def);

        if (bind_port_def.dir != MM_DIR_OUTPUT) {
            loge("both ports are input.\n");
            return MM_ERROR_PORT_NOT_COMPATIBLE;
        }

        p_bind_info->port_index = bind_port;
        p_bind_info->p_bind_comp = h_bind_comp;
        p_bind_info->flag = MM_TRUE;
    } else {
        loge("port is neither output nor input.\n");
        return MM_ERROR_PORT_NOT_COMPATIBLE;
    }
    return error;
}

static s32 mm_audio_render_set_callback(mm_handle h_component,
                                        mm_callback *p_cb, void *p_app_data)
{
    s32 error = MM_ERROR_NONE;
    mm_audio_render_data *p_audio_render_data;
    p_audio_render_data =
        (mm_audio_render_data *)(((mm_component *)h_component)->p_comp_private);
    p_audio_render_data->p_callback = p_cb;
    p_audio_render_data->p_app_data = p_app_data;
    return error;
}

s32 mm_audio_render_component_deinit(mm_handle h_component)
{
    s32 error = MM_ERROR_NONE;
    mm_component *p_comp;
    struct aic_message s_msg;
    mm_audio_render_data *p_audio_render_data;

    p_comp = (mm_component *)h_component;

    p_audio_render_data = (mm_audio_render_data *)p_comp->p_comp_private;

    pthread_mutex_lock(&p_audio_render_data->state_lock);
    if (p_audio_render_data->state != MM_STATE_LOADED) {
        loge(
            "compoent is in %d,but not in MM_STATE_LOADED(1),can ont FreeHandle.\n",
            p_audio_render_data->state);
        pthread_mutex_unlock(&p_audio_render_data->state_lock);
        return MM_ERROR_UNSUPPORT;
    }
    pthread_mutex_unlock(&p_audio_render_data->state_lock);

    s_msg.message_id = MM_COMMAND_STOP;
    s_msg.data_size = 0;
    aic_msg_put(&p_audio_render_data->s_msg, &s_msg);
    pthread_join(p_audio_render_data->thread_id, (void *)&error);

    pthread_mutex_destroy(&p_audio_render_data->state_lock);

    aic_msg_destroy(&p_audio_render_data->s_msg);

    mpp_free(p_audio_render_data);
    p_audio_render_data = NULL;

    logi("mm_audio_render_component_deinit\n");
    return error;
}

static int audio_thread_attr_init(pthread_attr_t *attr)
{
    // default stack size is 2K, it is not enough for decode thread
    if (attr == NULL) {
        return EINVAL;
    }
    pthread_attr_init(attr);
    attr->stacksize = 32 * 1024;
    attr->schedparam.sched_priority = MM_COMPONENT_AUDIO_RENDER_THREAD_PRIORITY;
    return 0;
}

s32 mm_audio_render_component_init(mm_handle h_component)
{
    mm_component *p_comp;
    mm_audio_render_data *p_audio_render_data;
    s32 error = MM_ERROR_NONE;
    u32 err = MM_ERROR_NONE;
    s32 port_index = 0;
    s8 msg_create = 0;
    s8 state_lock_init = 0;

    pthread_attr_t attr;
    audio_thread_attr_init(&attr);

    logi("mm_audio_render_component_init....\n");

    p_comp = (mm_component *)h_component;

    p_audio_render_data =
        (mm_audio_render_data *)mpp_alloc(sizeof(mm_audio_render_data));

    if (NULL == p_audio_render_data) {
        loge("mpp_alloc(sizeof(mm_audio_render_data) fail!");
        return MM_ERROR_INSUFFICIENT_RESOURCES;
    }

    memset(p_audio_render_data, 0x0, sizeof(mm_audio_render_data));
    p_comp->p_comp_private = (void *)p_audio_render_data;
    p_audio_render_data->frame_fisrt_show_flag = MM_TRUE;
    p_audio_render_data->state = MM_STATE_LOADED;
    p_audio_render_data->h_self = p_comp;

    p_comp->set_callback = mm_audio_render_set_callback;
    p_comp->send_command = mm_audio_render_send_command;
    p_comp->get_state = mm_audio_render_get_state;
    p_comp->get_parameter = mm_audio_render_get_parameter;
    p_comp->set_parameter = mm_audio_render_set_parameter;
    p_comp->get_config = mm_audio_render_get_config;
    p_comp->set_config = mm_audio_render_set_config;
    p_comp->bind_request = mm_audio_render_bind_request;
    p_comp->deinit = mm_audio_render_component_deinit;

    port_index = AUDIO_RENDER_PORT_IN_AUDIO_INDEX;
    p_audio_render_data->in_port_def[port_index].port_index = port_index;
    p_audio_render_data->in_port_def[port_index].enable = MM_TRUE;
    p_audio_render_data->in_port_def[port_index].dir = MM_DIR_INPUT;
    port_index = AUDIO_RENDER_PORT_IN_CLOCK_INDEX;
    p_audio_render_data->in_port_def[port_index].port_index = port_index;
    p_audio_render_data->in_port_def[port_index].enable = MM_TRUE;
    p_audio_render_data->in_port_def[port_index].dir = MM_DIR_INPUT;

    if (aic_msg_create(&p_audio_render_data->s_msg) < 0) {
        loge("aic_msg_create fail!\n");
        error = MM_ERROR_INSUFFICIENT_RESOURCES;
        goto _EXIT;
    }
    msg_create = 1;

    p_audio_render_data->clock_state = MM_TIME_CLOCK_STATE_STOPPED;

    if (pthread_mutex_init(&p_audio_render_data->state_lock, NULL)) {
        loge("pthread_mutex_init fail!\n");
        error = MM_ERROR_INSUFFICIENT_RESOURCES;
        goto _EXIT;
    }
    state_lock_init = 1;

    // Create the component thread
    err = pthread_create(&p_audio_render_data->thread_id, &attr,
                         mm_audio_render_component_thread, p_audio_render_data);
    if (err) {
        loge("pthread_create fail!\n");
        error = MM_ERROR_INSUFFICIENT_RESOURCES;
        goto _EXIT;
    }

    logi("mm_audio_render_component_init OK\n");

#ifdef AUDIO_RENDRE_DUMP_ENABLE
    p_audio_render_data->p_dump_audio_file_path = (s8 *)AUDIO_RENDRE_DUMP_FILEPATH;
    p_audio_render_data->dump_audio_fd = 0;
#endif

    return error;

_EXIT:
    if (state_lock_init) {
        pthread_mutex_destroy(&p_audio_render_data->state_lock);
    }

    if (msg_create) {
        aic_msg_destroy(&p_audio_render_data->s_msg);
    }

    if (p_audio_render_data) {
        mpp_free(p_audio_render_data);
        p_audio_render_data = NULL;
    }
    return error;
}

static void
mm_audio_render_event_notify(mm_audio_render_data *p_audio_render_data,
                             MM_EVENT_TYPE event, u32 data1, u32 data2,
                             void *p_event_data)
{
    if (p_audio_render_data && p_audio_render_data->p_callback &&
        p_audio_render_data->p_callback->event_handler) {
        p_audio_render_data->p_callback->event_handler(
            p_audio_render_data->h_self, p_audio_render_data->p_app_data, event,
            data1, data2, p_event_data);
    }
}

static void mm_audio_render_state_change_to_invalid(
    mm_audio_render_data *p_audio_render_data)
{
    p_audio_render_data->state = MM_STATE_INVALID;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                 MM_ERROR_INVALID_STATE, 0, NULL);
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_CMD_COMPLETE,
                                 MM_COMMAND_STATE_SET,
                                 p_audio_render_data->state, NULL);
}
static void mm_audio_render_state_change_to_loaded(
    mm_audio_render_data *p_audio_render_data)
{
    if (p_audio_render_data->state == MM_STATE_IDLE) {
    } else if (p_audio_render_data->state == MM_STATE_EXECUTING) {
    } else if (p_audio_render_data->state == MM_STATE_PAUSE) {
    } else {
        mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                     MM_ERROR_INCORRECT_STATE_TRANSITION,
                                     p_audio_render_data->state, NULL);
        loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
        return;
    }
    p_audio_render_data->state = MM_STATE_LOADED;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_CMD_COMPLETE,
                                 MM_COMMAND_STATE_SET,
                                 p_audio_render_data->state, NULL);
}

static void
mm_audio_render_state_change_to_idle(mm_audio_render_data *p_audio_render_data)
{
    int ret = 0;
    if (p_audio_render_data->state == MM_STATE_LOADED) {
        //create Audio_handle
        if (!p_audio_render_data->render) {
            struct audio_render_create_params create_params;
            create_params.dev_id = 0;
            create_params.mix_enable = 1;
            create_params.scene_type = AUDIO_RENDER_SCENE_DEFAULT;
            ret = aic_audio_render_create(&p_audio_render_data->render, &create_params);
        }

        if (ret != 0) {
            loge("aic_create_Audio_render fail\n");
            mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                         MM_ERROR_INCORRECT_STATE_TRANSITION,
                                         p_audio_render_data->state, NULL);

            loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
            return;
        }
    } else if (p_audio_render_data->state == MM_STATE_PAUSE) {
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_PAUSE, NULL);
    } else if (p_audio_render_data->state == MM_STATE_EXECUTING) {
    } else {
        mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                     MM_ERROR_INCORRECT_STATE_TRANSITION,
                                     p_audio_render_data->state, NULL);
        loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
        return;
    }
    p_audio_render_data->state = MM_STATE_IDLE;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_CMD_COMPLETE,
                                 MM_COMMAND_STATE_SET,
                                 p_audio_render_data->state, NULL);
}

static void mm_audio_render_state_change_to_excuting(
    mm_audio_render_data *p_audio_render_data)
{
    if (p_audio_render_data->state == MM_STATE_LOADED) {
        mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                     MM_ERROR_INCORRECT_STATE_TRANSITION,
                                     p_audio_render_data->state, NULL);
        loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
        return;
    } else if (p_audio_render_data->state == MM_STATE_IDLE) {
    } else if (p_audio_render_data->state == MM_STATE_PAUSE) {
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_PAUSE, NULL);
    } else {
        mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                     MM_ERROR_INCORRECT_STATE_TRANSITION,
                                     p_audio_render_data->state, NULL);
        loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
        return;
    }
    p_audio_render_data->state = MM_STATE_EXECUTING;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_CMD_COMPLETE,
                                 MM_COMMAND_STATE_SET,
                                 p_audio_render_data->state, NULL);
}

static void
mm_audio_render_state_change_to_pause(mm_audio_render_data *p_audio_render_data)
{
    if (p_audio_render_data->state == MM_STATE_LOADED) {
    } else if (p_audio_render_data->state == MM_STATE_IDLE) {
    } else if (p_audio_render_data->state == MM_STATE_EXECUTING) {
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_PAUSE, NULL);
    } else {
        mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_ERROR,
                                     MM_ERROR_INCORRECT_STATE_TRANSITION,
                                     p_audio_render_data->state, NULL);
        loge("MM_ERROR_INCORRECT_STATE_TRANSITION\n");
        return;
    }
    p_audio_render_data->state = MM_STATE_PAUSE;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_CMD_COMPLETE,
                                 MM_COMMAND_STATE_SET,
                                 p_audio_render_data->state, NULL);
}

#define CORRECT_REF_CLOCK_TIME (1 * 1000 * 1000)

static int mm_process_audio_sync(mm_audio_render_data *p_audio_render_data,
                                 struct aic_audio_frame *p_frame_info)
{
    s64 diff_time;
    s64 real_audio_time;
    s64 audio_cache_duration;
    mm_time_config_timestamp timestamp;
    s32 data1, data2;

    mm_bind_info *p_bind_clock =
        &p_audio_render_data->in_port_bind[AUDIO_RENDER_PORT_IN_CLOCK_INDEX];
    aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_GET_CACHE_TIME,
                             &audio_cache_duration);
    real_audio_time = p_frame_info->pts - audio_cache_duration;
    if (p_bind_clock->flag) {
        mm_get_config(p_bind_clock->p_bind_comp,
                      MM_INDEX_CONFIG_TIME_CUR_MEDIA_TIME, &timestamp);
        diff_time =
            timestamp.timestamp - p_audio_render_data->pre_correct_media_time;
        p_audio_render_data->cur_correct_media_time = real_audio_time;
        // correct ref clock per 10s
        if (diff_time > CORRECT_REF_CLOCK_TIME) { //correct ref time
            p_audio_render_data->pre_correct_media_time = timestamp.timestamp;
            timestamp.timestamp = real_audio_time;
            mm_set_config(p_bind_clock->p_bind_comp,
                          MM_INDEX_CONFIG_TIME_CUR_AUDIO_REFERENCE, &timestamp);
        }
    }
    data1 = (real_audio_time >> 32) & 0x00000000ffffffff;
    data2 = real_audio_time & 0x00000000ffffffff;
    mm_audio_render_event_notify(p_audio_render_data, MM_EVENT_AUDIO_RENDER_PTS,
                                 data1, data2, NULL);
    return 0;
}

#ifdef AUDIO_RENDRE_DUMP_ENABLE
static int mm_audio_render_dump(mm_audio_render_data *p_audio_render_data,
                                char *data, int len)
{
    int end = 0;
    if (p_audio_render_data->frame.flag & FRAME_FLAG_EOS) {
        end = 1;
        printf("[%s:%d]audio stream end \n", __FUNCTION__, __LINE__);
    }

    if (p_audio_render_data->dump_audio_fd == 0) {
        s32 fd;
        fd = open((char *)p_audio_render_data->p_dump_audio_file_path,
                  O_RDWR | O_CREAT);
        if (fd < 0) {
            loge("open %s failed!!!!!\n",
                 p_audio_render_data->p_dump_audio_file_path);
            return -1;
        } else {
            p_audio_render_data->dump_audio_fd = fd;
        }
    }
    write(p_audio_render_data->dump_audio_fd, data, len);
    if (end == 1) {
        close(p_audio_render_data->dump_audio_fd);
        p_audio_render_data->dump_audio_fd = 0;
    }

    return 0;
}
#endif

static s32 mm_audio_render_get_frame(mm_handle h_adec_comp,
                                     struct aic_audio_frame *p_frame)
{
    s32 ret = DEC_OK;
    struct aic_audio_decoder *p_decoder = NULL;
    mm_get_parameter(h_adec_comp, MM_INDEX_PARAM_AUDIO_DECODER_HANDLE,
                     (void *)&p_decoder);
    if (p_decoder == NULL) {
        return DEC_ERR_NULL_PTR;
    }

    ret = aic_audio_decoder_get_frame(p_decoder, p_frame);
    if (ret != DEC_OK) {
        return ret;
    }
    return ret;
}

static void mm_audio_render_wait_frame_timeout(mm_audio_render_data *p_audio_render_data)
{
    struct timespec before = { 0 }, after = { 0 };
    clock_gettime(CLOCK_REALTIME, &before);
    if (p_audio_render_data->frame_end_flag) {
        logi("[%s:%d]:receive audio frame end flag\n", __FUNCTION__, __LINE__);
        p_audio_render_data->flags |= AUDIO_RENDER_INPORT_SEND_ALL_FRAME_FLAG;
        return;
    }
    /*if no empty frame then goto sleep, wait wkup by vdec*/
    aic_msg_wait_new_msg(&p_audio_render_data->s_msg,
                         AUDIO_RENDER_WAIT_FRAME_INTERVAL);
    clock_gettime(CLOCK_REALTIME, &after);
    long diff = (after.tv_sec - before.tv_sec) * 1000 * 1000 +
                (after.tv_nsec - before.tv_nsec) / 1000;

    /*if the get frame diff time overange max wait time, then indicate fame end*/
    if (diff > AUDIO_RENDER_WAIT_FRAME_MAX_TIME) {
        logi("[%s:%d]:%ld\n", __FUNCTION__, __LINE__, diff);
        p_audio_render_data->flags |= AUDIO_RENDER_INPORT_SEND_ALL_FRAME_FLAG;
    }
}


static s32 mm_audio_render_put_frame(mm_handle h_adec_comp,
                                     struct aic_audio_frame *p_frame)
{
    s32 ret = DEC_OK;
    struct aic_audio_decoder *p_decoder = NULL;
    mm_get_parameter(h_adec_comp, MM_INDEX_PARAM_AUDIO_DECODER_HANDLE,
                     (void *)&p_decoder);
    if (p_decoder == NULL) {
        return DEC_ERR_NULL_PTR;
    }

    ret = aic_audio_decoder_put_frame(p_decoder, p_frame);
    if (ret != DEC_OK) {
        return ret;
    }
    return ret;
}

static int
mm_audio_render_component_process_cmd(mm_audio_render_data *p_audio_render_data)
{
    s32 cmd = MM_COMMAND_UNKNOWN;
    s32 cmd_data;
    struct aic_message message;

    if (aic_msg_get(&p_audio_render_data->s_msg, &message) == 0) {
        cmd = message.message_id;
        cmd_data = message.param;
        logi("cmd:%d, cmd_data:%d\n", cmd, cmd_data);
        if (MM_COMMAND_STATE_SET == cmd) {
            pthread_mutex_lock(&p_audio_render_data->state_lock);
            if (p_audio_render_data->state == (MM_STATE_TYPE)(cmd_data)) {
                logi("MM_ERROR_SAME_STATE\n");
                mm_audio_render_event_notify(p_audio_render_data,
                                             MM_EVENT_ERROR,
                                             MM_ERROR_SAME_STATE, 0, NULL);
                pthread_mutex_unlock(&p_audio_render_data->state_lock);
                goto CMD_EXIT;
            }
            switch (cmd_data) {
                case MM_STATE_INVALID:
                    mm_audio_render_state_change_to_invalid(
                        p_audio_render_data);
                    break;
                case MM_STATE_LOADED:
                    mm_audio_render_state_change_to_loaded(p_audio_render_data);
                    break;
                case MM_STATE_IDLE:
                    mm_audio_render_state_change_to_idle(p_audio_render_data);
                    break;
                case MM_STATE_EXECUTING:
                    mm_audio_render_state_change_to_excuting(
                        p_audio_render_data);
                    break;
                case MM_STATE_PAUSE:
                    mm_audio_render_state_change_to_pause(p_audio_render_data);
                    break;
                default:
                    break;
            }
            pthread_mutex_unlock(&p_audio_render_data->state_lock);
        } else if (MM_COMMAND_STOP == cmd) {
            logi("mm_audio_render_component_thread ready to exit!!!\n");
            goto CMD_EXIT;
        }
    }

CMD_EXIT:
    return cmd;
}


static void mm_audio_render_calc_frame_num(mm_audio_render_data *p_audio_render_data)
{
    static int render_frame_num = 0;
    static struct timespec pre = { 0 }, cur = { 0 };
    long diff;

    render_frame_num++;
    clock_gettime(CLOCK_REALTIME, &cur);
    diff = (cur.tv_sec - pre.tv_sec) * 1000 * 1000 +
           (cur.tv_nsec - pre.tv_nsec) / 1000;
    if (diff > 1 * 1000 * 1000) {
        pre = cur;
        render_frame_num = 0;
    }
}

static void mm_audio_render_set_attr(mm_audio_render_data *p_audio_render_data)
{
    s32 ret = 0;
    struct aic_audio_render_attr ao_attr;
    if (!p_audio_render_data->audio_render_init_flag) {
        aic_audio_render_init(p_audio_render_data->render);
    }

    if (p_audio_render_data->volume_change) {
        if (aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_SET_VOL,
                                     &p_audio_render_data->volume) == 0) {
            p_audio_render_data->volume_change = 0;
        } else {
            loge("set_volume error\n");
        }
    } else {
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_GET_VOL,
                                 &p_audio_render_data->volume);
        logd("volume :%d\n", p_audio_render_data->volume);
    }

    /*initial state and attr not changed need do set new attr, avoid cost too much time*/
    ret = aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_GET_ATTR, &ao_attr);
    ao_attr.bits_per_sample = p_audio_render_data->frame.bits_per_sample;
    if (ret || !p_audio_render_data->audio_render_init_flag) {
        ao_attr.channels = p_audio_render_data->frame.channels;
        ao_attr.sample_rate = p_audio_render_data->frame.sample_rate;
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_SET_ATTR, &ao_attr);
    } else if (ao_attr.channels != p_audio_render_data->frame.channels ||
               ao_attr.sample_rate != p_audio_render_data->frame.sample_rate) {
        ao_attr.channels = p_audio_render_data->frame.channels;
        ao_attr.sample_rate = p_audio_render_data->frame.sample_rate;
        aic_audio_render_control(p_audio_render_data->render, AUDIO_RENDER_CMD_SET_ATTR, &ao_attr);
    }
    /*need to define a member of struct*/
    ao_attr.smples_per_frame = 32 * 1024;
    p_audio_render_data->audio_render_attr = ao_attr;

    p_audio_render_data->audio_render_init_flag = 1;
    logd("[%s:%d]bits_per_sample:%d,channels:%d,sample_rate:%d,pts:"FMT_d64"\n",
           __FUNCTION__, __LINE__, p_audio_render_data->frame.bits_per_sample,
           p_audio_render_data->frame.channels,
           p_audio_render_data->frame.sample_rate,
           p_audio_render_data->frame.pts);
}


static void mm_audio_render_show_debug_info(mm_audio_render_data *p_audio_render_data)
{
    if (!p_audio_render_data->debug_en)
        return;
    printf("************************Audio_render comp info************************\n");
    printf("receive    show_ok    show_fail    give_ok    give_fail\n");
    printf("%7u    %7u    %9u    %7u   %9u\n",
           p_audio_render_data->receive_frame_num,
           p_audio_render_data->show_frame_ok_num,
           p_audio_render_data->show_frame_fail_num,
           p_audio_render_data->giveback_frame_ok_num,
           p_audio_render_data->giveback_frame_fail_num);
    printf("\nstate: %s\n\n", mm_component_sta_to_str(p_audio_render_data->state));
}

#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif


// FFT窗口大小，推荐使用1024或2048。
// 1024点FFT会产生512个有效频点，能很好地整除 64, 128, 256。
#define FFT_SIZE 512

// 环形缓冲区大小，设为 FFT_SIZE 的数倍，足以容纳多次读取
#define AUDIO_BUF_SIZE (FFT_SIZE * 4)

/**
 * @brief  内部静态历史环形缓冲区
 */
static float s_sample_fifo[AUDIO_BUF_SIZE] = {0};
static int s_fifo_count = 0;       // 缓存区当前有效浮点采样点数
static float s_history_fft[FFT_SIZE / 2] = {0}; // 用于视觉平滑滤波的历史频谱

/**
 * @brief  将解析后的单声道数据推入环形缓冲区
 */
static void push_to_fifo(float *samples, int count) {
    if (s_fifo_count + count > AUDIO_BUF_SIZE) {
        // 如果溢出，丢弃最老的数据
        int overflow = (s_fifo_count + count) - AUDIO_BUF_SIZE;
        memmove(s_sample_fifo, s_sample_fifo + overflow, (s_fifo_count - overflow) * sizeof(float));
        s_fifo_count -= overflow;
    }
    memcpy(s_sample_fifo + s_fifo_count, samples, count * sizeof(float));
    s_fifo_count += count;
}

/**
 * @brief  从环形缓冲区读取 1024 个点，但不清除（用于重叠滑动窗）
 */
static void peek_from_fifo(float *dest, int count) {
    memcpy(dest, s_sample_fifo, count * sizeof(float));
}

/**
 * @brief  从环形缓冲区移出指定数量的数据
 */
static void pop_from_fifo(int count) {
    if (count > s_fifo_count) count = s_fifo_count;
    memmove(s_sample_fifo, s_sample_fifo + count, (s_fifo_count - count) * sizeof(float));
    s_fifo_count -= count;
}

// 简单的基-2 FFT实现
static void compute_fft(float *re, float *im, int n) {
    int i, j, k;
    float temp_re, temp_im;

    // 比特反转排序
    j = 0;
    for (i = 0; i < n - 1; i++) {
        if (i < j) {
            temp_re = re[i]; re[i] = re[j]; re[j] = temp_re;
            temp_im = im[i]; im[i] = im[j]; im[j] = temp_im;
        }
        k = n / 2;
        while (k <= j) {
            j -= k;
            k /= 2;
        }
        j += k;
    }

    // Cooley-Tukey 蝶形运算
    for (int step = 1; step < n; step <<= 1) {
        float theta = -M_PI / step;
        float wtemp = sin(theta / 2.0f);
        float wpr = -2.0f * wtemp * wtemp;
        float wpi = sin(theta);
        float wr = 1.0f;
        float wi = 0.0f;

        for (int m = 0; m < step; m++) {
            for (i = m; i < n; i += 2 * step) {
                j = i + step;
                // 复数乘法: t = w * x[j]
                float tre = wr * re[j] - wi * im[j];
                float tim = wr * im[j] + wi * re[j];
                
                re[j] = re[i] - tre;
                im[j] = im[i] - tim;
                re[i] += tre;
                im[i] += tim;
            }
            wtemp = wr;
            wr = wtemp * wpr - wi * wpi + wr;
            wi = wi * wpr + wtemp * wpi + wi;
        }
    }
}

/**
 * @brief  计算音频频谱并映射为 0~100 的幅值
 * @param  frame       获取到的音频帧数据
 * @param  out_fft     输出的频谱数组，长度必须为 FFT_SIZE / 2 (512) 或 FFT_SIZE
 * 为了匹配你原代码的外部逻辑，这里会填满前 FFT_SIZE/2，后面补0
 * @return 0 成功，-1 失败
 */
int process_audio_to_spectrum_old(struct aic_audio_frame *frame, float *out_fft) {
    if (!frame || !frame->data || !out_fft) return -1;

    // 清空输出缓冲区
    memset(out_fft, 0, sizeof(float) * FFT_SIZE);

    float re[FFT_SIZE] = {0};
    float im[FFT_SIZE] = {0};

    // 1. 数据解析 (支持 16-bit PCM)
    int16_t *pcm_data = (int16_t *)frame->data;
    int bytes_per_sample = (frame->bits_per_sample > 0) ? (frame->bits_per_sample / 8) : 2;
    int channels = (frame->channels > 0) ? frame->channels : 2;
    
    // 计算当前帧包含的单声道采样点数
    int total_samples = frame->size / (bytes_per_sample * channels);
    int samples_to_read = total_samples > FFT_SIZE ? FFT_SIZE : total_samples;

    if (samples_to_read <= 0) return -1; // 帧内无有效数据

    for (int i = 0; i < FFT_SIZE; i++) {
        if (i < samples_to_read) {
            float sample_val = 0.0f;
            
            // 双声道取平均，单声道直接读取
            if (channels == 2) {
                sample_val = (pcm_data[i * 2] + pcm_data[i * 2 + 1]) / 2.0f;
            } else {
                sample_val = pcm_data[i];
            }

            // 归一化 PCM 16-bit 数据到 [-1.0, 1.0]
            sample_val /= 32768.0f;

            // 2. 加汉宁窗 (Hanning Window) 
            float window = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (FFT_SIZE - 1)));
            re[i] = sample_val * window;
        } else {
            re[i] = 0.0f; // 补零
        }
        im[i] = 0.0f;
    }

    // 3. 执行 FFT
    compute_fft(re, im, FFT_SIZE);

    // 4. 计算幅值并做对数 (dB) 映射
    // FFT 对称，有效频点为 FFT_SIZE / 2 (512个)
    int useful_bins = FFT_SIZE / 2; 

    for (int i = 0; i < useful_bins; i++) {
        // 计算复数模长
        float magnitude = sqrtf(re[i] * re[i] + im[i] * im[i]);

        // 转化为分贝 dB 
        float db = 20.0f * log10f(magnitude + 1e-6f);

        // 动态范围映射：通常静音在 -60dB，最大声在 0dB 左右
        float min_db = -60.0f;
        float max_db = 0.0f;
        
        float ui_val = (db - min_db) / (max_db - min_db) * 100.0f;
        
        // 裁剪到 0 - 100
        if (ui_val < 0.0f) ui_val = 0.0f;
        if (ui_val > 100.0f) ui_val = 100.0f;

        out_fft[i] = ui_val;
    }

    // 后半部分填 0（保持数据安全性）
    for (int i = useful_bins; i < FFT_SIZE; i++) {
        out_fft[i] = 0.0f;
    }

    return 0;
}

/**
 * @brief  计算音频频谱（支持多次采集滑窗重叠与时域平滑滤波）
 * @param  frame       外部传入的原始音频帧
 * @param  out_fft     输出 1024 长度的频谱数组
 */
int process_audio_to_spectrum_old3(struct aic_audio_frame *frame, float *out_fft) {
    if (!frame || !frame->data || !out_fft) return -1;

    // 1. 解析当前帧的配置
    int16_t *pcm_data = (int16_t *)frame->data;
    int bytes_per_sample = (frame->bits_per_sample > 0) ? (frame->bits_per_sample / 8) : 2;
    int channels = (frame->channels > 0) ? frame->channels : 2;
    int current_frame_samples = frame->size / (bytes_per_sample * channels);

    if (current_frame_samples <= 0) return -1;

    // 临时分配空间存放当前帧转化后的单声道浮点数据
    // 4608字节 / 4字节(16bit双声道) = 1152点 
    float temp_samples[2048]; 
    if (current_frame_samples > 2048) current_frame_samples = 2048;

    for (int i = 0; i < current_frame_samples; i++) {
        float sample_val = 0.0f;
        if (channels == 2) {
            sample_val = (pcm_data[i * 2] + pcm_data[i * 2 + 1]) / 2.0f;
        } else {
            sample_val = pcm_data[i];
        }
        temp_samples[i] = sample_val / 32768.0f; // 归一化
    }

    // 将新采集到的点推入 FIFO 环形队列
    push_to_fifo(temp_samples, current_frame_samples);

    // 2. 如果 FIFO 内部的数据不足一个 FFT_SIZE(1024)，先不计算，等待下一次采集
    if (s_fifo_count < FFT_SIZE) {
        // 返回上一次的历史频谱，防止界面刷 0 闪烁
        int useful_bins = FFT_SIZE / 2;
        for (int i = 0; i < useful_bins; i++) out_fft[i] = s_history_fft[i];
        for (int i = useful_bins; i < FFT_SIZE; i++) out_fft[i] = 0.0f;
        return 0;
    }

    // 3. 循环进行滑窗 FFT 运算（实现多次采集的无缝融合）
    float re[FFT_SIZE];
    float im[FFT_SIZE];
    float current_fft_mag[FFT_SIZE / 2] = {0};
    int fft_run_count = 0;

    // 每次推进 512 个点（即 50% 重叠率滑窗），只要富余数据大于 1024 就持续计算
    while (s_fifo_count >= FFT_SIZE) {
        float window_samples[FFT_SIZE];
        peek_from_fifo(window_samples, FFT_SIZE);

        // 加汉宁窗
        for (int i = 0; i < FFT_SIZE; i++) {
            float window = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (FFT_SIZE - 1)));
            re[i] = window_samples[i] * window;
            im[i] = 0.0f;
        }

        // 执行一轮 FFT
        compute_fft(re, im, FFT_SIZE);

        // 累加频点幅值
        for (int i = 0; i < FFT_SIZE / 2; i++) {
            float magnitude = sqrtf(re[i] * re[i] + im[i] * im[i]);
            current_fft_mag[i] += magnitude;
        }
        fft_run_count++;

        // 步进 512 个采样点（重叠滑动）
        pop_from_fifo(FFT_SIZE / 2);
    }

    // 4. 计算多轮 FFT 的平均值，并进行时域滤波（Smoothing）和 dB 映射
    int useful_bins = FFT_SIZE / 2;
    for (int i = 0; i < useful_bins; i++) {
        if (fft_run_count > 0) {
            current_fft_mag[i] /= fft_run_count; // 本次多轮的均值
        }

        // 转化为 dB
        float db = 20.0f * log10f(current_fft_mag[i] + 1e-6f);
        float min_db = -60.0f;
        float max_db = 0.0f;
        
        float ui_val = (db - min_db) / (max_db - min_db) * 100.0f;
        if (ui_val < 0.0f)  ui_val = 0.0f;
        if (ui_val > 100.0f) ui_val = 100.0f;

        // 【关键优化：时域平滑滤波】
        // 结合 70% 的历史数据和 30% 的当前新数据，彻底消除全 0 频柱和骤闪现象
        s_history_fft[i] = s_history_fft[i] * 0.70f + ui_val * 0.30f;
        out_fft[i] = s_history_fft[i];
    }

    // 高频无用部分填 0
    for (int i = useful_bins; i < FFT_SIZE; i++) {
        out_fft[i] = 0.0f;
    }

    return 0;
}

/**
 * @brief  计算音频频谱（带高频增益补偿与更广的dB动态范围）
 * @param  frame       外部传入的原始音频帧
 * @param  out_fft     输出 1024 长度的频谱数组
 */
int process_audio_to_spectrum_old2(struct aic_audio_frame *frame, float *out_fft) {
    if (!frame || !frame->data || !out_fft) return -1;

    // 1. 解析当前帧的配置
    int16_t *pcm_data = (int16_t *)frame->data;
    int bytes_per_sample = (frame->bits_per_sample > 0) ? (frame->bits_per_sample / 8) : 2;
    int channels = (frame->channels > 0) ? frame->channels : 2;
    int current_frame_samples = frame->size / (bytes_per_sample * channels);

    if (current_frame_samples <= 0) return -1;

    float temp_samples[2048]; 
    if (current_frame_samples > 2048) current_frame_samples = 2048;

    for (int i = 0; i < current_frame_samples; i++) {
        float sample_val = 0.0f;
        if (channels == 2) {
            sample_val = (pcm_data[i * 2] + pcm_data[i * 2 + 1]) / 2.0f;
        } else {
            sample_val = pcm_data[i];
        }
        temp_samples[i] = sample_val / 32768.0f; 
    }

    push_to_fifo(temp_samples, current_frame_samples);

    if (s_fifo_count < FFT_SIZE) {
        int useful_bins = FFT_SIZE / 2;
        for (int i = 0; i < useful_bins; i++) out_fft[i] = s_history_fft[i];
        for (int i = useful_bins; i < FFT_SIZE; i++) out_fft[i] = 0.0f;
        return 0;
    }

    float re[FFT_SIZE];
    float im[FFT_SIZE];
    float current_fft_mag[FFT_SIZE / 2] = {0};
    int fft_run_count = 0;

    while (s_fifo_count >= FFT_SIZE) {
        float window_samples[FFT_SIZE];
        peek_from_fifo(window_samples, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE; i++) {
            float window = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (FFT_SIZE - 1)));
            re[i] = window_samples[i] * window;
            im[i] = 0.0f;
        }

        compute_fft(re, im, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE / 2; i++) {
            float magnitude = sqrtf(re[i] * re[i] + im[i] * im[i]);
            current_fft_mag[i] += magnitude;
        }
        fft_run_count++;

        pop_from_fifo(FFT_SIZE / 2);
    }

    // ==================== 🛠️ 核心修改区域：dB 与高频补偿 ====================
    int useful_bins = FFT_SIZE / 2;
    for (int i = 0; i < useful_bins; i++) {
        if (fft_run_count > 0) {
            current_fft_mag[i] /= fft_run_count;
        }

        // 1. 高频能量增益补偿 (Equalization)
        // 索引 i 越高（频率越高），给予越大的系数放大，用于对抗高频能量衰减
        // 这里使用线性渐进增益：从 1.0 倍平滑过渡到 4.5 倍
        float eq_gain = 1.0f + 3.5f * ((float)i / useful_bins);
        current_fft_mag[i] *= eq_gain;

        // 2. 扩大 dB 动态范围
        // 将静音阈值下放到 -80dB，这样极其微弱的高频泛音也能被 UI 捕捉到
        float db = 20.0f * log10f(current_fft_mag[i] + 1e-6f);
        float min_db = -80.0f;  // 关键修改：从 -60.0f 改为 -80.0f
        float max_db = 0.0f;
        
        float ui_val = (db - min_db) / (max_db - min_db) * 100.0f;
        if (ui_val < 0.0f)  ui_val = 0.0f;
        if (ui_val > 100.0f) ui_val = 100.0f;

        // 3. 时域滤波
        s_history_fft[i] = s_history_fft[i] * 0.75f + ui_val * 0.25f;
        out_fft[i] = s_history_fft[i];
    }

    for (int i = useful_bins; i < FFT_SIZE; i++) {
        out_fft[i] = 0.0f;
    }

    return 0;
}

/**
 * @brief  计算音频频谱（带动态防爆、防过于饱满优化）
 * @param  frame       外部传入的原始音频帧
 * @param  out_fft     输出 1024 长度的频谱数组
 */
int process_audio_to_spectrum_old4(struct aic_audio_frame *frame, float *out_fft) {
    if (!frame || !frame->data || !out_fft) return -1;

    // 1. 解析当前帧的配置
    int16_t *pcm_data = (int16_t *)frame->data;
    int bytes_per_sample = (frame->bits_per_sample > 0) ? (frame->bits_per_sample / 8) : 2;
    int channels = (frame->channels > 0) ? frame->channels : 2;
    int current_frame_samples = frame->size / (bytes_per_sample * channels);

    if (current_frame_samples <= 0) return -1;

    float temp_samples[2048]; 
    if (current_frame_samples > 2048) current_frame_samples = 2048;

    for (int i = 0; i < current_frame_samples; i++) {
        float sample_val = 0.0f;
        if (channels == 2) {
            sample_val = (pcm_data[i * 2] + pcm_data[i * 2 + 1]) / 2.0f;
        } else {
            sample_val = pcm_data[i];
        }
        temp_samples[i] = sample_val / 32768.0f; 
    }

    push_to_fifo(temp_samples, current_frame_samples);

    if (s_fifo_count < FFT_SIZE) {
        int useful_bins = FFT_SIZE / 2;
        for (int i = 0; i < useful_bins; i++) out_fft[i] = s_history_fft[i];
        for (int i = useful_bins; i < FFT_SIZE; i++) out_fft[i] = 0.0f;
        return 0;
    }

    // 2. 循环滑窗进行 FFT 运算
    float re[FFT_SIZE];
    float im[FFT_SIZE];
    float current_fft_mag[FFT_SIZE / 2] = {0};
    int fft_run_count = 0;

    while (s_fifo_count >= FFT_SIZE) {
        float window_samples[FFT_SIZE];
        peek_from_fifo(window_samples, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE; i++) {
            float window = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (FFT_SIZE - 1)));
            re[i] = window_samples[i] * window;
            im[i] = 0.0f;
        }

        compute_fft(re, im, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE / 2; i++) {
            float magnitude = sqrtf(re[i] * re[i] + im[i] * im[i]);
            current_fft_mag[i] += magnitude;
        }
        fft_run_count++;

        pop_from_fifo(FFT_SIZE / 2);
    }

    // ==================== 🛠️ 核心修改区域：防止频谱过分饱满 ====================
    int useful_bins = FFT_SIZE / 2;
    for (int i = 0; i < useful_bins; i++) {
        if (fft_run_count > 0) {
            current_fft_mag[i] /= fft_run_count;
        }

        // 1. 频率倒梯形增益衰减 (视觉优化曲线)
        // 真实音乐的中频（人声、伴奏等）能量密集，极易集体冲顶
        // 我们根据频点位置做平滑衰减，低频保留，中高频适当压制，创造视觉错落感
        float factor = (float)i / useful_bins;
        float visual_gain = 1.0f;
        if (factor < 0.15f) {
            visual_gain = 1.2f; // 给低音鼓点轻微增益，保持震撼感
        } else if (factor >= 0.15f && factor < 0.6f) {
            // 中频核心区（容易集聚顶格的区域）进行线性微调压制：从 1.0 衰减到 0.45
            visual_gain = 1.0f - 1.22f * (factor - 0.15f); 
        } else {
            visual_gain = 0.45f; // 极高频保持一个基础比例
        }
        current_fft_mag[i] *= visual_gain;

        // 2. 提高 min_db 动态基准线
        // 从原来的 -60.0f 提高到 -42.0f
        // 这样可以切掉大量中等强度的背景混音，只有真正的大动态乐音才会冲高
        float db = 20.0f * log10f(current_fft_mag[i] + 1e-6f);
        float min_db = -42.0f;  // 关键修改：收紧动态范围，消除大面积整体抬升
        float max_db = -2.0f;
        
        float ui_val = (db - min_db) / (max_db - min_db) * 100.0f;

        // 3. 引入额外的非线性平滑（防止偶尔突发性暴冲）
        if (ui_val > 75.0f) {
            // 对 75% 高度以上的内容进行对数压缩，使其很难真正达到 100%
            ui_val = 75.0f + 25.0f * log10f(1.0f + 9.0f * (ui_val - 75.0f) / 25.0f);
        }

        if (ui_val < 0.0f)  ui_val = 0.0f;
        if (ui_val > 100.0f) ui_val = 100.0f;

        // 4. 时域平滑滤波（加快下降速度以增强灵动感）
        // 将旧数据的保留权重从 0.70 下调到 0.55，使柱子跌落更干脆，避免高位粘连
        s_history_fft[i] = s_history_fft[i] * 0.55f + ui_val * 0.45f;
        out_fft[i] = s_history_fft[i];
    }

    for (int i = useful_bins; i < FFT_SIZE; i++) {
        out_fft[i] = 0.0f;
    }

    return 0;
}

/**
 * @brief  计算音频频谱（带智能动态 AGC，彻底解决低频频繁顶头问题）
 * @param  frame       外部传入的原始音频帧
 * @param  out_fft     输出 1024 长度的频谱数组
 */
int process_audio_to_spectrum(struct aic_audio_frame *frame, float *out_fft) {
    if (!frame || !frame->data || !out_fft) return -1;

    // 1. 解析当前帧的配置
    int16_t *pcm_data = (int16_t *)frame->data;
    int bytes_per_sample = (frame->bits_per_sample > 0) ? (frame->bits_per_sample / 8) : 2;
    int channels = (frame->channels > 0) ? frame->channels : 2;
    int current_frame_samples = frame->size / (bytes_per_sample * channels);

    // rt_kprintf("bits_per_sample: %d\n", frame->bits_per_sample);
    // rt_kprintf("channels: %d\n", frame->channels);
    // rt_kprintf("frame size: %d\n", frame->size);
    // rt_kprintf("current_frame_samples: %d\n", current_frame_samples);

    /*
    bits_per_sample: 16
    channels: 2
    frame size: 4608
    current_frame_samples: 1152
    */

    if (current_frame_samples <= 0) return -1;

    float temp_samples[2048]; 
    if (current_frame_samples > 2048) current_frame_samples = 2048;

    for (int i = 0; i < current_frame_samples; i++) {
        float sample_val = 0.0f;
        if (channels == 2) {
            sample_val = (pcm_data[i * 2] + pcm_data[i * 2 + 1]) / 2.0f;
        } else {
            sample_val = pcm_data[i];
        }
        temp_samples[i] = sample_val / 32768.0f; 
    }

    push_to_fifo(temp_samples, current_frame_samples);

    if (s_fifo_count < FFT_SIZE) {
        int useful_bins = FFT_SIZE / 2;
        for (int i = 0; i < useful_bins; i++) out_fft[i] = s_history_fft[i];
        for (int i = useful_bins; i < FFT_SIZE; i++) out_fft[i] = 0.0f;
        return 0;
    }

    // 2. 循环滑窗进行 FFT 运算
    float re[FFT_SIZE];
    float im[FFT_SIZE];
    float current_fft_mag[FFT_SIZE / 2] = {0};
    int fft_run_count = 0;

    while (s_fifo_count >= FFT_SIZE) {
        float window_samples[FFT_SIZE];
        peek_from_fifo(window_samples, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE; i++) {
            float window = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (FFT_SIZE - 1)));
            re[i] = window_samples[i] * window;
            im[i] = 0.0f;
        }

        compute_fft(re, im, FFT_SIZE);

        for (int i = 0; i < FFT_SIZE / 2; i++) {
            float magnitude = sqrtf(re[i] * re[i] + im[i] * im[i]);
            current_fft_mag[i] += magnitude;
        }
        fft_run_count++;

        pop_from_fifo(FFT_SIZE / 2);
    }

    // ==================== 🛠️ 核心修改：动态 AGC 与防触顶机制 ====================
    int useful_bins = FFT_SIZE / 2;
    float frame_max_db = -100.0f; // 用来记录当前帧算出来的绝对全场最大 dB 

    // 用于跟踪历史最高峰值的静态变量 (AGC 核心)
    static float s_dynamic_max_db = -12.0f; 

    // 第一步：计算基础 dB，并找出当前帧的能量天花板
    float db_array[FFT_SIZE / 2];
    for (int i = 0; i < useful_bins; i++) {
        if (fft_run_count > 0) {
            current_fft_mag[i] /= fft_run_count;
        }

        // 倒梯形中低频衰减基数，防止前排低频轰炸
        float factor = (float)i / useful_bins;
        float visual_gain = 1.0f;
        if (factor < 0.05f) {
            visual_gain = 0.70f;  // 【精细微调】对最左边前几根极低频柱子，进行 30% 基础物理压制
        } else if (factor >= 0.05f && factor < 0.5f) {
            visual_gain = 1.0f - 1.0f * (factor - 0.05f);
        } else {
            visual_gain = 0.55f;    //高频增益
        }
        current_fft_mag[i] *= visual_gain;

        float db = 20.0f * log10f(current_fft_mag[i] + 1e-6f);
        db_array[i] = db;

        if (db > frame_max_db) {
            frame_max_db = db;
        }
    }

    // 第二步：更新全局智能动态天花板 (智能动态 AGC)
    if (frame_max_db > s_dynamic_max_db) {
        // 如果当前瞬间爆发了极强的低音（瞬间撞顶），天花板“立刻”跟着抬高，防止触顶卡死
        s_dynamic_max_db = s_dynamic_max_db * 0.2f + frame_max_db * 0.8f;
    } else {
        // 如果重低音过去了，天花板“缓慢”滑落，保持频谱饱满度
        s_dynamic_max_db = s_dynamic_max_db * 0.995f + frame_max_db * 0.005f;
    }

    // 限制天花板的安全边界，防止遇到极静音片段时缩放异常
    if (s_dynamic_max_db < -20.0f) s_dynamic_max_db = -20.0f;
    if (s_dynamic_max_db > 10.0f)  s_dynamic_max_db = 10.0f;

    // 第三步：根据动态天花板进行 UI 渲染归一化
    for (int i = 0; i < useful_bins; i++) {
        float max_db = s_dynamic_max_db;    // 动态可变上限
        float min_db = max_db - 36.0f;      // 保持固定的 36dB 最佳视觉动态范围

        float ui_val = (db_array[i] - min_db) / (max_db - min_db) * 100.0f;

        // 对超过 82% 高度的高能柱子做阻尼压缩，哪怕是重低音，也几乎不可能顶头
        if (ui_val > 82.0f) {
            ui_val = 82.0f + 18.0f * log10f(1.0f + 9.0f * (ui_val - 82.0f) / 18.0f);
        }

        if (ui_val < 0.0f)  ui_val = 0.0f;
        //if (ui_val > 100.0f) ui_val = 100.0f;

        // 时域平滑滤波（保持灵动）
        s_history_fft[i] = s_history_fft[i] * 0.60f + ui_val * 0.40f;
        out_fft[i] = s_history_fft[i];
    }
#if 1
    #define TOP_THRESHOLD   99.5f   // 触顶阈值
    #define TOP_COUNT_LIMIT 1       // 允许最多1根柱子触顶
    
    int top_count = 0;
    float max_value = 0.0f;
    
    // 统计触顶柱数量和最大值
    for (int i = 0; i < useful_bins; i++) {
        if (out_fft[i] >= TOP_THRESHOLD) {
            top_count++;
        }
        if (out_fft[i] > max_value) {
            max_value = out_fft[i];
        }
    }
    
    // 如果有2根或以上触顶，进行整体缩放
    if (top_count >= 2 && max_value > 0.0f) {
        // 计算缩放因子：让最高的一根刚好到100，其他按比例降低
        float scale_factor = max_value / (100.0f + top_count * 1.2f); // 轻微保留顶部余量，避免频繁触顶
        
        // 应用缩放，确保只有最高的一根触顶
        for (int i = 0; i < useful_bins; i++) {
            out_fft[i] *= scale_factor;
            
            // 限制在0~100范围内
            if (out_fft[i] > 100.0f) out_fft[i] = 100.0f;
            if (out_fft[i] < 0.0f) out_fft[i] = 0.0f;
        }
        
        // 可选：添加调试日志
        static int scale_log = 0;
        if (scale_log++ % 50 == 0) {
            //rt_kprintf("Multi-top scale: %d bars hit top, scale=%f\n", top_count, scale_factor);
        }
    }
#endif
    for (int i = useful_bins; i < FFT_SIZE; i++) {
        out_fft[i] = 0.0f;
    }

    return 0;
}

static float audio_fft_bar_buf[FFT_SIZE];

static void *mm_audio_render_component_thread(void *p_thread_data)
{
    s32 ret = MM_ERROR_NONE;
    s32 cmd = MM_COMMAND_UNKNOWN;
    MM_BOOL b_notify_frame_end = 0;

    mm_audio_render_data *p_audio_render_data =
        (mm_audio_render_data *)p_thread_data;
    mm_bind_info *p_bind_clock =
        &p_audio_render_data->in_port_bind[AUDIO_RENDER_PORT_IN_CLOCK_INDEX];
    mm_bind_info *p_bind_adec =
        &p_audio_render_data->in_port_bind[AUDIO_RENDER_PORT_IN_AUDIO_INDEX];
    p_audio_render_data->wait_ready_frame_flag = 1;

    while (1) {
    _AIC_MSG_GET_:

        /* process cmd and change state*/
        cmd = mm_audio_render_component_process_cmd(p_audio_render_data);
        if (MM_COMMAND_STATE_SET == cmd) {
            continue;
        } else if (MM_COMMAND_STOP == cmd) {
            goto _EXIT;
        }

        if (p_audio_render_data->state != MM_STATE_EXECUTING) {
            aic_msg_wait_new_msg(&p_audio_render_data->s_msg, 0);
            continue;
        }
        if (p_audio_render_data->flags &
            AUDIO_RENDER_INPORT_SEND_ALL_FRAME_FLAG) {
            if (!b_notify_frame_end) {
                mm_audio_render_event_notify(p_audio_render_data,
                                             MM_EVENT_BUFFER_FLAG, 0, 0, NULL);
                b_notify_frame_end = 1;
            }
            aic_msg_wait_new_msg(&p_audio_render_data->s_msg, 0);
            continue;
        }
        b_notify_frame_end = 0;

        /* get frame from audio decoder*/
        ret = mm_audio_render_get_frame(p_bind_adec->p_bind_comp,
                                        &p_audio_render_data->frame);
        if (ret != DEC_OK) {
            mm_audio_render_wait_frame_timeout(p_audio_render_data);
            continue;
        }

        //rt_kprintf("Audio render frame len:%d.\n", p_audio_render_data->frame.size);//4608bytes 24.2ms 41.32Hz
        process_audio_to_spectrum(&(p_audio_render_data->frame), (float *)audio_fft_bar_buf);
        extern  void copy_fft_data(float *buf, int len);
        //copy_fft_data(audio_fft_bar_buf, FFT_SIZE / 2);

        p_audio_render_data->receive_frame_num++;

        if (p_audio_render_data->frame_fisrt_show_flag) {
            /* first frame do init render and set attr*/
            mm_audio_render_set_attr(p_audio_render_data);

            if (p_bind_clock->flag) { // set clock start time
                mm_time_config_timestamp timestamp;
                timestamp.port_index = p_bind_clock->port_index;
                timestamp.timestamp = p_audio_render_data->frame.pts;
                p_audio_render_data->pre_frame_pts =
                    p_audio_render_data->frame.pts;
                p_audio_render_data->first_frame_pts =
                    p_audio_render_data->frame.pts;
                mm_set_config(p_bind_clock->p_bind_comp,
                              MM_INDEX_CONFIG_TIME_CLIENT_START_TIME,
                              &timestamp);
                p_audio_render_data->pre_correct_media_time =
                    p_audio_render_data->frame.pts;
                // whether need to wait????
                if (p_audio_render_data->clock_state !=
                    MM_TIME_CLOCK_STATE_RUNNING) {
                    ret = mm_audio_render_put_frame(
                        p_bind_adec->p_bind_comp, &p_audio_render_data->frame);
                    if (ret != DEC_OK) {
                        p_audio_render_data->giveback_frame_fail_num++;
                    } else {
                        p_audio_render_data->giveback_frame_ok_num++;
                    }
                    mm_send_command(p_bind_adec->p_bind_comp, MM_COMMAND_WKUP,
                                    0, NULL);
                    aic_msg_wait_new_msg(&p_audio_render_data->s_msg,
                                         10 * 1000);
                    goto _AIC_MSG_GET_;
                }
                logi("[%s:%d]video start time arrive\n", __FUNCTION__,
                       __LINE__);
            }

            ret = 0;
            if (p_audio_render_data->frame.size > 0) { // frame size maybe 0.
                ret = aic_audio_render_rend(p_audio_render_data->render,
                                            p_audio_render_data->frame.data,
                                            p_audio_render_data->frame.size);
            }
            if (ret == 0) {
                p_audio_render_data->show_frame_ok_num++;
                p_audio_render_data->frame_fisrt_show_flag = MM_FALSE;
                mm_audio_render_event_notify(p_audio_render_data,
                                             MM_EVENT_VIDEO_RENDER_FIRST_FRAME,
                                             0, 0, NULL);
#ifdef AUDIO_RENDRE_DUMP_ENABLE
                mm_audio_render_dump(p_audio_render_data,
                                     p_audio_render_data->frame.data,
                                     p_audio_render_data->frame.size);
#endif
            } else {
                /*how to do ,video can deal with  same success,drop this frame,but audio can not drop it.*/
                loge("first frame error,there is something wrong!!!!\n");
                p_audio_render_data->show_frame_fail_num++;
            }
            ret = mm_audio_render_put_frame(p_bind_adec->p_bind_comp,
                                            &p_audio_render_data->frame);
            if (ret != DEC_OK) {
                p_audio_render_data->giveback_frame_fail_num++;
            } else {
                p_audio_render_data->giveback_frame_ok_num++;
            }
        } else { // not first frame
            if (p_audio_render_data->volume_change) {
                if (aic_audio_render_control(p_audio_render_data->render,
                                             AUDIO_RENDER_CMD_SET_VOL,
                                             &p_audio_render_data->volume) == 0) {
                    p_audio_render_data->volume_change = 0;
                } else {
                    loge("set_volume error\n");
                }
            }
            mm_process_audio_sync(p_audio_render_data,
                                  &p_audio_render_data->frame);
            ret = 0;
            // last frame size maybe 0.
            if (p_audio_render_data->frame.size > 0) {
                ret = aic_audio_render_rend(p_audio_render_data->render,
                                            p_audio_render_data->frame.data,
                                            p_audio_render_data->frame.size);
            }
            if (ret == 0) {
                p_audio_render_data->show_frame_ok_num++;

#ifdef AUDIO_RENDRE_DUMP_ENABLE
                mm_audio_render_dump(p_audio_render_data,
                                     p_audio_render_data->frame.data,
                                     p_audio_render_data->frame.size);
#endif
                if (p_audio_render_data->frame.flag & FRAME_FLAG_EOS) {
                    p_audio_render_data->flags |=
                        AUDIO_RENDER_INPORT_SEND_ALL_FRAME_FLAG;
                    logi("[%s:%d]receive frame_end_flag\n", __FUNCTION__, __LINE__);
                }

                mm_audio_render_calc_frame_num(p_audio_render_data);
            } else {
                loge("frame erro!!!!\n");
                p_audio_render_data->show_frame_fail_num++;
            }

            ret = mm_audio_render_put_frame(p_bind_adec->p_bind_comp,
                                            &p_audio_render_data->frame);
            if (ret != DEC_OK) {
                p_audio_render_data->giveback_frame_fail_num++;
            } else {
                p_audio_render_data->giveback_frame_ok_num++;
            }
            mm_send_command(p_bind_adec->p_bind_comp, MM_COMMAND_WKUP, 0, NULL);
        }
    }

_EXIT:
    if (p_audio_render_data->render) {
        aic_audio_render_destroy(p_audio_render_data->render);
        p_audio_render_data->render = NULL;
    }
    mm_audio_render_show_debug_info(p_audio_render_data);
    return (void *)MM_ERROR_NONE;
}
