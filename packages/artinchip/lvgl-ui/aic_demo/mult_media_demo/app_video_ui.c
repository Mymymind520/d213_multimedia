/*
 * @Author: lovelessing 2773128204@qq.com
 * @Date: 2026-06-29 15:27:31
 * @LastEditors: lovelessing 2773128204@qq.com
 * @LastEditTime: 2026-07-07 13:05:47
 * @FilePath: \luban-lite-1.2.3\packages\artinchip\lvgl-ui\aic_demo\mult_media_demo\app_video_ui.c
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "lv_aic_player.h"
#include "start_ui.h"

static const char *paly_ctr_btn_src[4] = {
    SYS_IMG_PATH"app_music/btn_prev.png",
    SYS_IMG_PATH"app_music/btn_pause.png",
    SYS_IMG_PATH"app_music/btn_next.png",
    SYS_IMG_PATH"app_music/btn_play.png",
};

app_video_ui app_video_ui_obj;

static easy_player_t player;

static void video_adaptive_display(lv_obj_t *player_obj, int video_width, int video_height);

static app_video_ui *get_ui_obj(void)
{
    return &app_video_ui_obj;
}

static void show_control_cb(lv_event_t *e)
{
    static int show = 0;
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_CLICKED) {
        show = show == 0 ? 1 : 0;
        if (show) {
            lv_obj_clear_flag(get_ui_obj()->video_title, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(get_ui_obj()->status_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(get_ui_obj()->control_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(get_ui_obj()->volume_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(get_ui_obj()->home_btn, LV_OBJ_FLAG_HIDDEN);
            dropdown_setting_opa_set(0);
            lv_obj_invalidate(player.player);
        } 
        else {
            lv_obj_add_flag(get_ui_obj()->video_title, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(get_ui_obj()->status_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(get_ui_obj()->control_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(get_ui_obj()->volume_cont, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(get_ui_obj()->home_btn, LV_OBJ_FLAG_HIDDEN);
            dropdown_setting_opa_set(1);
            lv_obj_invalidate(player.player);
        }
    }
}

static void play_mode_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *play_mode = lv_event_get_target(e);

    if (code == LV_EVENT_CLICKED) {
        player.mode++;
        player.mode = player.mode > PLAY_MODE_CIRCLE_ONE ? PLAY_MODE_CIRCLE : player.mode;
        if (player.mode == PLAY_MODE_CIRCLE) {
            lv_img_set_src(play_mode, "loop.png");
            lv_aic_player_set_auto_restart(player.player, false);
        } else if (player.mode == PLAY_MODE_RANDOM) {
            lv_img_set_src(play_mode, "random.png");
            media_list_set_randomly(player.list);
            lv_aic_player_set_auto_restart(player.player, false);
        } else {
            lv_img_set_src(play_mode, "single_loop.png");
            lv_aic_player_set_auto_restart(player.player, true);
        }
    }
}

static void play_pause_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_CLICKED) {
        if (player.play_status == 0) {
            lv_timer_resume(get_ui_obj()->play_time_timer);
            lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_RESUME, NULL);
        } else {
            lv_timer_pause(get_ui_obj()->play_time_timer);
            lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_PAUSE, NULL);
        }
        player.play_status = player.play_status == 1 ? 0 : 1;
        if(player.play_status)
        lv_img_set_src(get_ui_obj()->play_ctr_btn[1], paly_ctr_btn_src[1]);
        else
        lv_img_set_src(get_ui_obj()->play_ctr_btn[1], paly_ctr_btn_src[3]);
    }
}

static void updata_ui_info(char *last_src)
{
    u64 seek_time = 0;
    media_list_get_info(player.list, &player.cur_info, player.cur_pos);
    lv_bar_set_range(get_ui_obj()->progress, 0, player.cur_info.duration_ms);
    lv_bar_set_value(get_ui_obj()->progress, 0, LV_ANIM_OFF);
    lv_label_set_text(get_ui_obj()->video_title, player.cur_info.name);
    lv_obj_align(get_ui_obj()->video_title, LV_ALIGN_TOP_MID, 0, 42);
    lv_label_set_text_fmt(get_ui_obj()->pass_time, "%02d:%02d", 0 ,0);
    lv_label_set_text_fmt(get_ui_obj()->full_time, "%02ld:%02ld", GET_MINUTES(player.cur_info.duration_ms), GET_SECONDS(player.cur_info.duration_ms));
    if (strcmp(last_src, player.cur_info.source) == 0) {
        lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_SET_PLAY_TIME, &seek_time);
    } else {
        lv_aic_player_set_src(player.player, player.cur_info.source);
        lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_START, NULL);
        struct av_media_info media_info;
        lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_GET_MEDIA_INFO, &media_info);
        rt_kprintf("media info: width:%d, height:%d, duration:%ld\n", media_info.video_stream.width, media_info.video_stream.height, media_info.duration);
        rt_kprintf("video src: %s\n", player.cur_info.name);
        video_adaptive_display(player.player, media_info.video_stream.width, media_info.video_stream.height);
    }
    player.play_status = 1;
    if(player.play_status)
    lv_img_set_src(get_ui_obj()->play_ctr_btn[1], paly_ctr_btn_src[1]);
}

static void play_next_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int info_num = media_list_get_info_num(player.list);
    char last_src[256] = {0};

    if (code == LV_EVENT_CLICKED) {
        player.cur_pos++;
        strcpy(last_src, player.cur_info.source);
        if (player.cur_pos >= info_num)
            player.cur_pos = 0;
        updata_ui_info(last_src);
    }
}

static void play_pre_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int info_num = media_list_get_info_num(player.list);
    char last_src[256] = {0};

    if (code == LV_EVENT_CLICKED) {
        player.cur_pos--;
        strcpy(last_src, player.cur_info.source);

        if (player.cur_pos < 0)
            player.cur_pos = info_num - 1;
        updata_ui_info(last_src);
    }
}

static void play_time_update_cb(lv_timer_t * timer)
{
    long escap_time = 0;
    bool play_end = false;

    static long last_escap_time = 0;
    static int no_change_count = 0;

    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_PLAY_END, &play_end);
    if (play_end == true && (player.mode != PLAY_MODE_CIRCLE_ONE)) 
    {
        no_change_count = 0;
        lv_obj_send_event(get_ui_obj()->play_ctr_btn[2], LV_EVENT_CLICKED, NULL);
    }

    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_GET_PLAY_TIME, &escap_time);

    escap_time = escap_time / 1000;
    lv_bar_set_value(get_ui_obj()->progress, escap_time, LV_ANIM_ON);
    lv_label_set_text_fmt(get_ui_obj()->pass_time, "%02ld:%02ld", GET_MINUTES(escap_time), GET_SECONDS(escap_time));

    if (player.play_status == 0)
    {
        // 重置检测计数器
        no_change_count = 0;
        last_escap_time = 0;
    }

    if (escap_time == last_escap_time) 
    {
        no_change_count++;
        if (no_change_count >= 8) 
        {
            rt_kprintf("Video playback stuck! No time change for %d ticks, current: %ld ms\n", no_change_count, escap_time);
            rt_kprintf("err video src: %s\n", player.cur_info.source);
            // 重置计数器
            no_change_count = 0;
            last_escap_time = 0;

            lv_obj_send_event(get_ui_obj()->play_ctr_btn[2], LV_EVENT_CLICKED, NULL);   //跳过当前错误视频
        }
    }
    else 
    {
        // 时间有变化，说明播放正常，重置计数器
        no_change_count = 0;
        last_escap_time = escap_time;
    }
}

static void app_video_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    app_video_ui * obj = &app_video_ui_obj;
    if (code == LV_EVENT_VALUE_CHANGED) 
    {
        if (target == get_ui_obj()->volume_bar)
        {
            int volume = lv_slider_get_value(target);
            lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_SET_VOLUME, &volume);
        }
    }
    else if (code == LV_EVENT_CLICKED)
    {
        if(target == obj->home_btn)
        {
            lv_timer_del(obj->play_time_timer);
            lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_STOP, NULL);
            load_desktop_ui();
        }
    }
}

static int adaptive_width(int width)
{
    float src_width = LV_HOR_RES;
    int align_width = (int)((src_width / 1024.0) * width);
    return BYTE_ALIGN(align_width, 2);
}

static int adaptive_height(int height)
{
    float scr_height = LV_VER_RES;
    int align_height = (int)((scr_height / 600.0) * height);
    return BYTE_ALIGN(align_height, 2);
}



// 扫描目录（可选，根据需求决定是否递归）
static int scan_directory(const char *path, easy_player_t *player, int *count) {
    lv_fs_dir_t dir;
    lv_fs_res_t res;
    char full_path[MAX_PATH_LEN];
    char entry_name[256];
    media_info_t info;
    
    // 打开目录
    res = lv_fs_dir_open(&dir, path);
    if (res != LV_FS_RES_OK) {
        rt_kprintf("Cannot open directory: %s\n", path);
        return -1;
    }
    
    while (1) 
    {
        if (*count >= MEDIA_INFO_MAX) {
            rt_kprintf("Reached maximum media files limit: %d\n", MEDIA_INFO_MAX);
            break;
        }
        res = lv_fs_dir_read(&dir, entry_name, sizeof(entry_name));
        if (res != LV_FS_RES_OK || strlen(entry_name) == 0) {
            break;
        }
        if (strcmp(entry_name, ".") == 0 || strcmp(entry_name, "..") == 0) {
            continue;
        }
        lv_snprintf(full_path, sizeof(full_path), "%s/%s", path, entry_name);
        if (is_video_file(entry_name)) 
        {
            lv_snprintf(info.source, sizeof(info.source), "%s", full_path);
            char *dot = strrchr(entry_name, '.');
            size_t name_len = (dot ? (size_t)(dot - entry_name) : strlen(entry_name));
            lv_snprintf(info.name, sizeof(info.name), "%.*s", (int)name_len, entry_name);
            
            get_media_info_from_src(player, info.source, &info);
            media_list_add_info(player->list, &info);
            (*count)++;
            rt_kprintf("Added media: %s\n", info.name);
        }
        // 如需递归子目录，可在此添加目录判断逻辑（需额外的文件类型检测）
    }
    lv_fs_dir_close(&dir);
    return 0;
}

static void media_list_init(easy_player_t *player, const char *dir_path)
{
    media_info_t info;
    int media_count = 0;
    if (!player || !player->list) {
        rt_kprintf("Invalid player or media list\n");
        return;
    }
    rt_kprintf("Scanning video files in: %s\n", dir_path);
    // 扫描目录
    scan_directory(dir_path, player, &media_count);
    rt_kprintf("Scanned %d video files.\n", media_count);
    if (media_count == 0) {
        rt_kprintf("No video files found in %s\n", dir_path);
    }
}

// 视频自适应显示函数
static void video_adaptive(lv_obj_t *player_obj, int video_width, int video_height)
{
    int screen_width = LV_HOR_RES;
    int screen_height = LV_VER_RES;
    
    int display_width = video_width;
    int display_height = video_height;
    
    // 判断是否需要缩放
    if (video_width > screen_width || video_height > screen_height) {
        // 需要缩放：按比例缩放到适合屏幕
        float scale_x = (float)screen_width / video_width;
        float scale_y = (float)screen_height / video_height;
        float scale = scale_x < scale_y ? scale_x : scale_y;
        
        display_width = (int)(video_width * scale);
        display_height = (int)(video_height * scale);
        
        // 确保宽高为偶数（避免像素对齐问题）
        if (display_width % 2 != 0) display_width--;
        if (display_height % 2 != 0) display_height--;
    }
    // 否则保持原始大小，不做缩放
    
    // 计算居中位置
    int offset_x = (screen_width - display_width) / 2;
    int offset_y = (screen_height - display_height) / 2;
    
    // 应用显示设置
    lv_aic_player_set_width(player_obj, display_width);
    lv_aic_player_set_height(player_obj, display_height);
    lv_obj_center(player_obj);
    
    rt_kprintf("Video display: %dx%d -> %dx%d (offset: %d,%d)\n", 
               video_width, video_height, display_width, display_height, offset_x, offset_y);
}

// 修正视频自适应显示 - 正确处理竖屏视频
static void video_adaptive_display(lv_obj_t *player_obj, int video_width, int video_height)
{
    int screen_width = LV_HOR_RES;
    int screen_height = LV_VER_RES;
    
    // 确保视频尺寸有效
    if (video_width <= 0 || video_height <= 0) {
        rt_kprintf("Invalid video size: %dx%d, using defaults\n", video_width, video_height);
        video_width = 640;
        video_height = 480;
    }
    
    int display_width, display_height;
    float scale;
    
    // 计算缩放比例（保持宽高比）
    float scale_x = (float)screen_width / video_width;
    float scale_y = (float)screen_height / video_height;
    
    // 如果视频小于屏幕，保持原始大小
    if (video_width <= screen_width && video_height <= screen_height) {
        display_width = video_width;
        display_height = video_height;
        rt_kprintf("Video smaller than screen, keep original: %dx%d\n", display_width, display_height);
    } else {
        // 需要缩放：选择较小的缩放比例，确保完全显示
        scale = scale_x < scale_y ? scale_x : scale_y;
        display_width = (int)(video_width * scale);
        display_height = (int)(video_height * scale);
        
        // 确保宽高为偶数（避免像素对齐问题）
        display_width = (display_width / 2) * 2;
        display_height = (display_height / 2) * 2;
        
        rt_kprintf("Video scaled: %dx%d -> %dx%d (scale: %.2f)\n", 
                   video_width, video_height, display_width, display_height, scale);
    }
    
    // 确保不超出屏幕
    if (display_width > screen_width) {
        display_width = screen_width;
    }
    if (display_height > screen_height) {
        display_height = screen_height;
    }
    
    // 计算居中位置
    int offset_x = (screen_width - display_width) / 2;
    int offset_y = (screen_height - display_height) / 2;
    
    // 应用显示设置
    lv_aic_player_set_width(player_obj, display_width);
    lv_aic_player_set_height(player_obj, display_height);
    lv_obj_set_pos(player_obj, offset_x, offset_y);
    
    rt_kprintf("Video display: %dx%d -> %dx%d (offset: %d,%d)\n", 
               video_width, video_height, display_width, display_height, offset_x, offset_y);
}

void app_video_ui_init(void)
{
    int i;
    rt_kprintf("app video create!\n");
    app_video_ui *obj = get_ui_obj();

    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100),lv_pct(100));
    lv_obj_add_flag(obj->main_bg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->main_bg, show_control_cb, LV_EVENT_ALL, NULL);

    player.player = lv_aic_player_create(obj->main_bg);

    player.list = media_list_create();
    media_list_init(&player, "L:/sdcard/video");
    media_list_get_info(player.list, &player.cur_info, MEDIA_TYPE_POS_OLDEST);
    player.mode = PLAY_MODE_CIRCLE;
    player.play_status = 1;

    obj->video_title = lv_label_create(obj->main_bg);
    lv_obj_set_style_text_font(obj->video_title, get_common_assets()->font_32, 0);
    lv_label_set_text(obj->video_title, player.cur_info.name);
    lv_obj_set_style_text_color(obj->video_title, lv_color_white(), 0);
    lv_obj_align(obj->video_title, LV_ALIGN_TOP_MID, 0, 42);

    obj->status_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->status_cont, LV_HOR_RES * 6 / 10, LV_HOR_RES / 20);
    lv_obj_set_style_border_width(obj->status_cont, 2, 0);
    lv_obj_set_style_border_color(obj->status_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->status_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->status_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->status_cont, LV_ALIGN_BOTTOM_MID, 0, -150);
    lv_obj_clear_flag(obj->status_cont, LV_OBJ_FLAG_SCROLLABLE);

    obj->progress = lv_bar_create(obj->status_cont);
    lv_bar_set_range(obj->progress, 0, player.cur_info.duration_ms);
    lv_bar_set_value(obj->progress, 0, LV_ANIM_OFF);
    lv_obj_set_size(obj->progress, LV_HOR_RES * 5 / 12, 26);
    lv_obj_align(obj->progress, LV_ALIGN_CENTER, 0, 0);

    obj->full_time = lv_label_create(obj->status_cont);
    lv_label_set_text_fmt(obj->full_time, "%02d:%02d", 0, 0);
    lv_obj_set_style_text_font(obj->full_time, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_color(obj->full_time, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(obj->full_time, LV_ALIGN_LEFT_MID, 10, 0);

    obj->pass_time = lv_label_create(obj->status_cont);
    lv_label_set_text_fmt(obj->pass_time, "%02d:%02d", 0, 0);
    lv_obj_set_style_text_font(obj->pass_time, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_color(obj->pass_time, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(obj->pass_time, LV_ALIGN_RIGHT_MID, -10, 0);

    obj->control_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->control_cont, LV_HOR_RES * 5 / 10, LV_HOR_RES * 1 / 10);
    lv_obj_set_style_border_width(obj->control_cont, 2, 0);
    lv_obj_set_style_border_color(obj->control_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->control_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->control_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->control_cont, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_clear_flag(obj->control_cont, LV_OBJ_FLAG_SCROLLABLE);
    // 设置弹性布局：水平排列，均匀分布
    lv_obj_set_flex_flow(obj->control_cont, LV_FLEX_FLOW_ROW);           // 水平行布局
    lv_obj_set_flex_align(obj->control_cont, LV_FLEX_ALIGN_SPACE_EVENLY, // 主轴：均匀分布
                                        LV_FLEX_ALIGN_CENTER,         // 交叉轴：居中
                                        LV_FLEX_ALIGN_CENTER);        // 留白：居中

    
    for(i=0;i<3;i++)
    {
        obj->play_ctr_btn[i] = lv_img_create(obj->control_cont);
        lv_img_set_src(obj->play_ctr_btn[i], paly_ctr_btn_src[i]);
        lv_obj_add_flag(obj->play_ctr_btn[i], LV_OBJ_FLAG_CLICKABLE);
        if (i == 0) {
            lv_obj_add_event_cb(obj->play_ctr_btn[i], play_pre_cb, LV_EVENT_CLICKED, &player);
        } 
        else if (i == 1) {
            lv_obj_add_event_cb(obj->play_ctr_btn[i], play_pause_cb, LV_EVENT_CLICKED, &player);
        }
        else if (i == 2) {
            lv_obj_add_event_cb(obj->play_ctr_btn[i], play_next_cb, LV_EVENT_CLICKED, &player);
        }
    }

    obj->volume_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->volume_cont, 50, 300);
    lv_obj_set_style_border_width(obj->volume_cont, 2, 0);
    lv_obj_set_style_border_color(obj->volume_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->volume_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->volume_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->volume_cont, LV_ALIGN_BOTTOM_LEFT, 20, -100);
    lv_obj_clear_flag(obj->volume_cont, LV_OBJ_FLAG_SCROLLABLE);

    obj->volume_bar = lv_slider_create(obj->volume_cont);
    lv_obj_set_size(obj->volume_bar, 20, 240);
    lv_obj_center(obj->volume_bar);
    lv_slider_set_range(obj->volume_bar, 5, 100);
    lv_slider_set_value(obj->volume_bar, 30, LV_ANIM_OFF);
    lv_obj_add_event_cb(obj->volume_bar, app_video_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_video_event_cb, LV_EVENT_CLICKED, NULL);

    obj->play_time_timer = lv_timer_create(play_time_update_cb, 200 , NULL);

    lv_aic_player_set_src(player.player, player.cur_info.source);
    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_START, NULL);

    int volume = 20;
    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_SET_VOLUME, &volume);
    
    struct av_media_info media_info;
    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_GET_MEDIA_INFO, &media_info);
    rt_kprintf("media info: width:%d, height:%d, duration:%ld\n", media_info.video_stream.width, media_info.video_stream.height, media_info.duration);
    rt_kprintf("video src: %s\n", player.cur_info.name);
    video_adaptive_display(player.player, media_info.video_stream.width, media_info.video_stream.height);
}

