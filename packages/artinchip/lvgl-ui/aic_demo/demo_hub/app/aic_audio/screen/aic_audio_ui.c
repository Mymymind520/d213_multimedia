/*
 * Copyright (c) 2023-2025, ArtInChip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors:  ArtInChip
 */

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include "lv_aic_player.h"
#include "media_list.h"
#include "aic_audio_ui.h"
#include "demo_hub.h"

#if LVGL_VERSION_MAJOR == 8
#define lv_img_header_t         lv_img_header_t
#else
#define lv_img_decoder_get_info lv_image_decoder_get_info
#define lv_img_header_t         lv_image_header_t
#define lv_img_t                lv_image_t
#endif

#define ANIMA_COVER_IN       0
#define ANIMA_COVER_OUT      1

#define PLAY_MODE_CIRCLE     0
#define PLAY_MODE_RANDOM     1
#define PLAY_MODE_CIRCLE_ONE 2

#define ANIMA_DELAY_TIME_MS  100

// ==================== FFT 频谱配置定义 ====================
#define FFT_BARS_NUM         64     // 频谱柱数量
static lv_obj_t *fft_bars[FFT_BARS_NUM];
static lv_timer_t *fft_timer;
// =========================================================

float fft_buf[1024];
__volatile int buf_len = 0;
void copy_fft_data(float *buf, int len)
{
    int i;
    buf_len = len;
    for (i = 0; i < buf_len; i++) 
    {
        fft_buf[i] = buf[i];
    }
}

typedef struct _easy_player {
    lv_obj_t *player;
    media_list_t *list;
    media_info_t cur_info;
    int cur_pos;
    int mode;
    int play_status;
} easy_player_t;

typedef struct _ui_anim_user_data_t {
    lv_obj_t *target;
    easy_player_t *player;
    int32_t val;
} ui_anim_user_data_t;

static void cover_move_anima(lv_obj_t *cover, int anima_in);
static void play_point_rotate_anima(lv_obj_t *play_point, easy_player_t *player);

static void media_list_init(easy_player_t *player, const char *dir_path);
static void aic_audio_ui_impl(lv_obj_t *parent, easy_player_t *player);

static void ui_aic_audio_cb(lv_event_t *e);
static void heart_switch_cb(lv_event_t *e);
static void play_mode_cb(lv_event_t *e);
static void play_continue_pause_cb(lv_event_t *e);
static void play_next_cb(lv_event_t *e);
static void play_last_cb(lv_event_t *e);

static void cover_rotate_cb(lv_timer_t * timer);
static void play_time_update_cb(lv_timer_t * timer);
static void fft_update_cb(lv_timer_t * timer); // FFT 定时器回调声明

static lv_obj_t *play_point;
static lv_obj_t *cover;
static lv_obj_t *progress;
static lv_obj_t *duration;
static lv_obj_t *name;
static lv_obj_t *album;
static lv_obj_t *author;
static lv_obj_t *introduce;
static lv_obj_t *text_file;
static lv_obj_t *play_control;
static lv_obj_t *play_control_next;

static lv_timer_t *cover_rotate_timer;
static lv_timer_t *play_time_timer;

static int cover_rotate_angle = 0;

// 改进版频谱更新函数
static void fft_update_cb_old(lv_timer_t * timer)
{
    static float prev_heights[FFT_BARS_NUM] = {0};
    static float max_avg = 1.0f;  // 自适应最大值
    static const float SMOOTH_FACTOR = 0.3f;  // 平滑系数
    static const float PEAK_DECAY = 0.98f;    // 峰值衰减
    
    int current_len = buf_len / 2;
    
    if (current_len <= 0) {
        for (int i = 0; i < FFT_BARS_NUM; i++) {
            if (fft_bars[i]) lv_obj_set_height(fft_bars[i], 0);
        }
        return;
    }

    int step = current_len / FFT_BARS_NUM;
    if (step <= 0) step = 1;
    
    float current_max = 0;
    float bar_avgs[FFT_BARS_NUM];
    
    // 第一步：计算各频段平均幅值
    for (int i = 0; i < FFT_BARS_NUM; i++) {
        float sum = 0;
        int count = 0;
        
        for (int j = 0; j < step && (i * step + j) < current_len; j++) {
            sum += fft_buf[i * step + j];
            count++;
        }
        
        float avg = count > 0 ? (sum / count) : 0;
        bar_avgs[i] = avg;
        
        if (avg > current_max) current_max = avg;
    }
    
    // 第二步：自适应动态范围调整（保持约10%的峰值余量）
    if (current_max > max_avg) {
        max_avg = current_max;  // 快速上升
    } else {
        max_avg = max_avg * PEAK_DECAY + current_max * (1 - PEAK_DECAY);  // 缓慢衰减
    }
    
    if (max_avg < 1.0f) max_avg = 1.0f;
    
    // 第三步：对数压缩 + 平滑过渡
    for (int i = 0; i < FFT_BARS_NUM; i++) {
        // 归一化
        float normalized = bar_avgs[i] / max_avg;
        
        // 对数压缩（模拟人耳感知）
        // 公式：display = log10(1 + 9 * normalized) / log10(10)
        // 效果：小信号放大，大信号压缩
        float log_value = log10f(1 + 9 * normalized);
        float target_height = log_value * 320;  // 映射到 0-320
        
        // 限制范围
        if (target_height > 320) target_height = 320;
        if (target_height < 0) target_height = 0;
        
        // 平滑过渡（低通滤波）
        float smooth_height = prev_heights[i] * SMOOTH_FACTOR + 
                              target_height * (1 - SMOOTH_FACTOR);
        
        // 添加余晖效果（峰值保持）
        if (target_height > prev_heights[i]) {
            smooth_height = target_height;  // 快速上升
        }
        
        prev_heights[i] = smooth_height;
        
        // 应用颜色渐变（根据高度改变颜色）
        if (fft_bars[i]) {
            lv_obj_set_height(fft_bars[i], (lv_coord_t)smooth_height);
            
            // 动态颜色：低-绿，中-黄，高-红
            if (smooth_height < 100) {
                lv_obj_set_style_bg_color(fft_bars[i], lv_color_hex(0x00FF00), LV_PART_MAIN);
            } else if (smooth_height < 220) {
                lv_obj_set_style_bg_color(fft_bars[i], lv_color_hex(0xFFD700), LV_PART_MAIN);
            } else {
                lv_obj_set_style_bg_color(fft_bars[i], lv_color_hex(0xFF0000), LV_PART_MAIN);
            }
        }
    }
}

// FFT 刷新定时器回调函数实现
static void fft_update_cb(lv_timer_t * timer)
{
    int current_len = buf_len / 2;
    
    // 如果没有数据或播放停止，清除所有频谱柱高度
    if (current_len <= 0) {
        for (int i = 0; i < FFT_BARS_NUM; i++) {
            if (fft_bars[i]) lv_obj_set_height(fft_bars[i], 0);
        }
        return;
    }

    // 计算每个频谱柱对应合并的 fft_buf 频段步长
    int step = current_len / FFT_BARS_NUM;
    if (step <= 0) step = 1;

    for (int i = 0; i < FFT_BARS_NUM; i++) {
        float sum = 0;
        int count = 0;
        
        // 计算当前频段的幅值平均值
        for (int j = 0; j < step && (i * step + j) < current_len; j++) {
            sum += fft_buf[i * step + j];
            count++;
        }
        float avg = count > 0 ? (sum / count) : 0;

        // 将幅值映射到 0~320 像素高度
        // 注：这里的 1000.0f 是动态缩放系数，根据你实际驱动传出的 FFT 数据幅值大小可以微调
        int height = (int)(avg * 3.0f);
        if (height > 320) height = 320;
        if (height < 2) height = 2;

        // 动态更新柱子高度
        if (fft_bars[i]) {
            lv_obj_set_height(fft_bars[i], height);
        }
    }
}

lv_obj_t *aic_audio_ui_init(void)
{
    static easy_player_t player;
    lv_obj_t *aic_audio_ui = lv_obj_create(NULL);
    lv_obj_clear_flag(aic_audio_ui, LV_OBJ_FLAG_SCROLLABLE);

    player.player = lv_aic_player_create(aic_audio_ui);

    player.list = media_list_create();

    media_list_init(&player, "L:/sdcard/music");
    media_list_get_info(player.list, &player.cur_info, MEDIA_TYPE_POS_OLDEST);

    aic_audio_ui_impl(aic_audio_ui, &player);

    lv_aic_player_set_src(player.player, player.cur_info.source);
    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_START, NULL);

    play_time_timer = lv_timer_create(play_time_update_cb, 100 , &player);
    cover_rotate_timer = lv_timer_create(cover_rotate_cb, 30 , &player);
    
    // 创建 FFT 刷新定时器，30ms 刷新一次
    fft_timer = lv_timer_create(fft_update_cb, 30, &player);

    lv_obj_add_event_cb(aic_audio_ui, ui_aic_audio_cb, LV_EVENT_ALL, &player);

    return aic_audio_ui;
}

static void get_media_info_from_src(easy_player_t *player, const char *src_path, media_info_t *info)
{
    struct av_media_info av_media;

    lv_aic_player_set_src(player->player, src_path);
    lv_aic_player_set_cmd(player->player, LV_AIC_PLAYER_CMD_GET_MEDIA_INFO, &av_media);

    info->duration_ms = av_media.duration / 1000;
    info->file_size_bytes = av_media.file_size;
    if (av_media.has_video)
        info->type = MEDIA_TYPE_VIDEO;
    else
        info->type = MEDIA_TYPE_AUDIO;
}

// 检查文件扩展名是否为支持的音频格式
static int is_audio_file(const char *filename) {
    const char *ext = strrchr(filename, '.');
    if (!ext) return 0;
    
    if (strcasecmp(ext, ".mp3") == 0 ||
        strcasecmp(ext, ".wav") == 0 ||
        strcasecmp(ext, ".flac") == 0) {
        return 1;
    }
    return 0;
}

// 递归扫描目录（可选，根据需求决定是否递归）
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
    
    while (1) {
        if (*count >= MEDIA_INFO_MAX) {
            rt_kprintf("Reached maximum media files limit: %d\n", MEDIA_INFO_MAX);
            break;
        }
        
        // 读取目录项
        res = lv_fs_dir_read(&dir, entry_name, sizeof(entry_name));
        if (res != LV_FS_RES_OK || strlen(entry_name) == 0) {
            break;
        }
        
        // 跳过当前目录和上级目录
        if (strcmp(entry_name, ".") == 0 || strcmp(entry_name, "..") == 0) {
            continue;
        }
        
        // 构造完整路径
        lv_snprintf(full_path, sizeof(full_path), "%s/%s", path, entry_name);
        
        // 判断是否为文件/目录（简化处理，通过扩展名判断）
        if (is_audio_file(entry_name)) {
            // 初始化媒体信息（使用默认占位图/描述）
            lv_snprintf(info.source, sizeof(info.source), "%s", full_path);
            
            // 从文件名生成默认名称（去除扩展名）
            char *dot = strrchr(entry_name, '.');
            size_t name_len = (dot ? (size_t)(dot - entry_name) : strlen(entry_name));
            lv_snprintf(info.name, sizeof(info.name), "%.*s", (int)name_len, entry_name);
            
            // 设置默认作者、专辑、封面等（可自定义或从文件读取ID3信息）
            strcpy(info.author, LVGL_PATH(aic_audio/singer_name_zhaodage.png));
            strcpy(info.album, LVGL_PATH(aic_audio/album_name_none.png));
            strcpy(info.cover, LVGL_PATH(aic_audio/song_img_leisure_time.png));
            strcpy(info.text_file, LVGL_PATH(aic_audio/lyric_enjoy.png));
            strcpy(info.introduce, LVGL_PATH(aic_audio/lyric_welcome.png));
            
            // 如果存在自定义媒体信息获取函数，可以调用
            // get_media_info_from_src(player, info.source, &info);
            
            // 添加到媒体列表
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
    
    // 清空现有媒体列表（假设存在清空方法，根据实际替换）
    // media_list_clear(player->list);
    
    rt_kprintf("Scanning audio files in: %s\n", dir_path);
    
    // 扫描目录
    scan_directory(dir_path, player, &media_count);
    
    rt_kprintf("Scanned %d audio files.\n", media_count);
    
    if (media_count == 0) {
        rt_kprintf("No audio files found in %s\n", dir_path);
    }

    // strcpy(info.name, LVGL_PATH(aic_audio/song_name_leisure_time.png));
    // lv_snprintf(info.source, sizeof(info.source), "L:/sdcard/music/爱你-陈芳语.mp3");
    // strcpy(info.author, LVGL_PATH(aic_audio/singer_name_zhaodage.png));
    // strcpy(info.album, LVGL_PATH(aic_audio/album_name_none.png));
    // strcpy(info.cover, LVGL_PATH(aic_audio/song_img_leisure_time.png));
    // strcpy(info.text_file, LVGL_PATH(aic_audio/lyric_enjoy.png));
    // strcpy(info.introduce, LVGL_PATH(aic_audio/lyric_welcome.png));

    // get_media_info_from_src(player, (const char *)info.source, &info);
    // media_list_add_info(player->list, &info);

    // strcpy(info.name, LVGL_PATH(aic_audio/song_name_deep_and_serene.png));
    // lv_snprintf(info.source, sizeof(info.source), "L:/sdcard/music/seve.mp3");
    // strcpy(info.author, LVGL_PATH(aic_audio/singer_name_zhaodage.png));
    // strcpy(info.album, LVGL_PATH(aic_audio/album_name_none.png));
    // strcpy(info.cover, LVGL_PATH(aic_audio/song_img_deep_serene.png));
    // strcpy(info.text_file, LVGL_PATH(aic_audio/lyric_enjoy.png));
    // strcpy(info.introduce, LVGL_PATH(aic_audio/lyric_welcome.png));

    // get_media_info_from_src(player, (const char *)info.source, &info);
    // media_list_add_info(player->list, &info);
}

static void aic_audio_ui_impl(lv_obj_t *parent, easy_player_t *player)
{
    lv_img_t *lv_img_head;
    cover = lv_img_create(parent);
    lv_img_set_src(cover, player->cur_info.cover);
    lv_obj_set_pos(cover, 36, 42);
    lv_img_head = (lv_img_t *)cover;
    lv_img_set_pivot(cover, lv_img_head->w / 2, lv_img_head->h / 2); /* set center */
    lv_img_set_angle(cover, 0);
    lv_img_set_antialias(cover, true);

    play_point = lv_img_create(parent);
    lv_obj_set_pos(play_point, 159, 30);
    lv_img_set_src(play_point, LVGL_PATH(aic_audio/play_point.png));
    lv_img_head = (lv_img_t *)play_point;
    lv_img_set_pivot(play_point, lv_img_head->w * 0.6, lv_img_head->h * 0.13);
    lv_img_set_angle(play_point, 0);
    lv_img_set_antialias(play_point, true);

    progress = lv_bar_create(parent);
    lv_obj_set_pos(progress, 0, -50);
    lv_bar_set_range(progress, 0, player->cur_info.duration_ms);
    lv_bar_set_value(progress, 0, LV_ANIM_OFF);
    lv_obj_set_size(progress, 418, 6);
    lv_obj_set_align(progress, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_style_width(progress, 418, LV_PART_INDICATOR);
    lv_obj_set_style_height(progress, 6, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(progress, lv_theme_get_color_emphasize(NULL), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(progress, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress, lv_theme_get_color_emphasize(NULL), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(progress, LV_OPA_100, LV_PART_INDICATOR);

    duration = lv_label_create(parent);
    lv_label_set_text_fmt(duration, "%02d:%02d", 0, 0);
    lv_obj_set_pos(duration, 410, 224);
    lv_obj_set_style_text_color(duration, lv_theme_get_color_emphasize(NULL), LV_PART_MAIN);

    lv_obj_t *heart = lv_img_create(parent);
    lv_img_set_src(heart, LVGL_PATH(aic_audio/love.png));
    lv_obj_set_pos(heart, 343, 231);
    lv_obj_t *play_mode = lv_img_create(parent);
    lv_img_set_src(play_mode, LVGL_PATH(aic_audio/circle.png));
    lv_obj_set_pos(play_mode, 130, 230);
    play_control = lv_img_create(parent);
    lv_img_set_src(play_control, LVGL_PATH(aic_audio/pause.png));
    lv_obj_set_pos(play_control, 231, 232);
    play_control_next = lv_img_create(parent);
    lv_img_set_src(play_control_next, LVGL_PATH(aic_audio/next.png));
    lv_obj_set_pos(play_control_next, 283, 239);
    lv_obj_t *play_control_last = lv_img_create(parent);
    lv_img_set_src(play_control_last, LVGL_PATH(aic_audio/last.png));
    lv_obj_set_pos(play_control_last, 182, 239);

    lv_obj_t *song_container = lv_obj_create(parent);
    lv_obj_remove_style_all(song_container);
    lv_obj_set_size(song_container, 270, 150);
    lv_obj_set_pos(song_container, 203, 20);
    name = lv_img_create(song_container);
    lv_img_set_src(name, player->cur_info.name);
    lv_obj_set_pos(name, 0, 10);
    lv_obj_set_align(name, LV_ALIGN_TOP_MID);
    album = lv_img_create(song_container);
    lv_img_set_src(album, player->cur_info.album);
    lv_obj_set_pos(album, 20, 48);
    lv_obj_set_align(album, LV_ALIGN_TOP_LEFT);
    author = lv_img_create(song_container);
    lv_img_set_src(author, player->cur_info.author);
    lv_obj_set_pos(author, 159, 48);
    lv_obj_set_align(author, LV_ALIGN_TOP_LEFT);
    introduce = lv_img_create(song_container);
    lv_img_set_src(introduce, player->cur_info.introduce);
    lv_obj_set_pos(introduce, 0, 90);
    lv_obj_set_align(introduce, LV_ALIGN_TOP_MID);
    text_file = lv_img_create(song_container);
    lv_img_set_src(text_file, player->cur_info.text_file);
    lv_obj_set_pos(text_file, 0, 113);
    lv_obj_set_align(text_file, LV_ALIGN_TOP_MID);

    /* set img tgo be clickable */
    lv_obj_add_flag(heart, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(play_mode, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(play_control, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(play_control_next, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(play_control_last, LV_OBJ_FLAG_CLICKABLE);

    /* expand clickable areas */
    lv_obj_set_ext_click_area(heart, 10);
    lv_obj_set_ext_click_area(play_mode, 10);
    lv_obj_set_ext_click_area(play_control, 10);
    lv_obj_set_ext_click_area(play_control_next, 10);
    lv_obj_set_ext_click_area(play_control_last, 10);

    lv_obj_add_event_cb(heart, heart_switch_cb, LV_EVENT_ALL, player);
    lv_obj_add_event_cb(play_mode, play_mode_cb, LV_EVENT_ALL, player);
    lv_obj_add_event_cb(play_control, play_continue_pause_cb, LV_EVENT_ALL, player);
    lv_obj_add_event_cb(play_control_next, play_next_cb, LV_EVENT_ALL, player);
    lv_obj_add_event_cb(play_control_last, play_last_cb, LV_EVENT_ALL, player);

    // // ==================== FFT UI 渲染构建 ====================
    // // 创建底部 760 * 320 频谱容器，移除多余样式确保透明且不可滚动
    // lv_obj_t *fft_container = lv_obj_create(parent);
    // lv_obj_remove_style_all(fft_container);
    // lv_obj_set_size(fft_container, 760, 320);
    // lv_obj_align(fft_container, LV_ALIGN_BOTTOM_MID, 0, - 80);
    // lv_obj_clear_flag(fft_container, LV_OBJ_FLAG_SCROLLABLE);

    // int bar_width = 10;
    // // 自动计算间距: (760 - (16 * 32)) / 31 = 248 / 31 = 8 像素
    // int gap = (760 - (bar_width * FFT_BARS_NUM)) / (FFT_BARS_NUM - 1); 

    // for (int i = 0; i < FFT_BARS_NUM; i++) {
    //     fft_bars[i] = lv_obj_create(fft_container);
    //     lv_obj_set_size(fft_bars[i], bar_width, 0); // 初始高度设为 0
    //     lv_obj_set_pos(fft_bars[i], i * (bar_width + gap), 0);
    //     lv_obj_set_align(fft_bars[i], LV_ALIGN_BOTTOM_LEFT); // 对齐容器左下角，高度增加时往上长
        
    //     // 样式配置：抽取主题高亮色、移除黑边框、增加微弱圆角和半透明度
    //     lv_obj_set_style_bg_color(fft_bars[i], lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);
    //     lv_obj_set_style_border_width(fft_bars[i], 0, LV_PART_MAIN); 
    //     lv_obj_set_style_bg_opa(fft_bars[i], LV_OPA_80, LV_PART_MAIN);
    //     lv_obj_set_style_radius(fft_bars[i], 3, LV_PART_MAIN);
    //     lv_obj_remove_flag(fft_bars[i], LV_OBJ_FLAG_SCROLLABLE); // 确保频谱柱不可滚动
    // }
    // // =========================================================

    // ==================== FFT UI 渲染构建 ====================
    // 创建底部 760 * 320 频谱容器，移除多余样式确保透明且不可滚动
    lv_obj_t *fft_container = lv_obj_create(parent);
    lv_obj_remove_style_all(fft_container);
    lv_obj_set_size(fft_container, 1260, 320);
    lv_obj_set_style_border_width(fft_container, 2, LV_PART_MAIN);
    lv_obj_align(fft_container, LV_ALIGN_BOTTOM_MID, 0, -80);
    lv_obj_clear_flag(fft_container, LV_OBJ_FLAG_SCROLLABLE);

    // 弹性布局配置：水平平均分布，底端对齐
    lv_obj_set_flex_flow(fft_container, LV_FLEX_FLOW_ROW);  // 水平行布局
    lv_obj_set_flex_align(fft_container, LV_FLEX_ALIGN_SPACE_EVENLY,  // 主轴：平均分布
                                        LV_FLEX_ALIGN_END,         // 交叉轴：底端对齐
                                        LV_FLEX_ALIGN_END);      // 留白：居中

    // 计算每个频谱柱的宽度（弹性布局下自动分配，这里设置固定宽度）
    int bar_width = (1260 - 50) / FFT_BARS_NUM;

    for (int i = 0; i < FFT_BARS_NUM; i++) {
        fft_bars[i] = lv_obj_create(fft_container);
        lv_obj_set_size(fft_bars[i], bar_width, 0); // 初始高度设为 0
        
        // 样式配置：抽取主题高亮色、移除黑边框、增加微弱圆角和半透明度
        lv_obj_set_style_bg_color(fft_bars[i], lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);
        lv_obj_set_style_border_width(fft_bars[i], 0, LV_PART_MAIN); 
        lv_obj_set_style_bg_opa(fft_bars[i], LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_radius(fft_bars[i], 3, LV_PART_MAIN);
        lv_obj_clear_flag(fft_bars[i], LV_OBJ_FLAG_SCROLLABLE); // 确保频谱柱不可滚动
        
        // 设置柱的弹性增长因子（如果需要不均匀宽度可以调整）
        // lv_obj_set_flex_grow(fft_bars[i], 1);  // 取消注释可让所有柱均分宽度
    }
}

static void ui_aic_audio_cb(lv_event_t *e)
{
    lv_event_code_t code = (lv_event_code_t)lv_event_get_code(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_SCREEN_UNLOAD_START) {
        lv_anim_del_all();
        lv_timer_del(play_time_timer);
        lv_timer_del(cover_rotate_timer);
        lv_timer_del(fft_timer); // 界面卸载时销毁 FFT 定时器
        media_list_destroy(play_cb->list);
    }
    if (code == LV_EVENT_DELETE) {;}
    if (code == LV_EVENT_SCREEN_LOADED) {;}
}

static void heart_switch_cb(lv_event_t *e)
{
    static int heart_status = 0;

    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *heart = lv_event_get_target(e);

    if (code == LV_EVENT_CLICKED) {
        if (heart_status == 0)
            lv_img_set_src(heart, LVGL_PATH(aic_audio/love.png));
        else
            lv_img_set_src(heart, LVGL_PATH(aic_audio/love_red.png));
    }

    heart_status = heart_status == 0 ? 1: 0;
}

static void play_mode_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *play_mode = lv_event_get_target(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        play_cb->mode++;
        play_cb->mode = play_cb->mode > PLAY_MODE_CIRCLE_ONE ? PLAY_MODE_CIRCLE : play_cb->mode;
        if (play_cb->mode == PLAY_MODE_CIRCLE) {
            lv_img_set_src(play_mode, LVGL_PATH(aic_audio/circle.png));
            lv_aic_player_set_auto_restart(play_cb->player, false);
        } else if (play_cb->mode == PLAY_MODE_RANDOM) {
            lv_img_set_src(play_mode, LVGL_PATH(aic_audio/random.png));
            media_list_set_randomly(play_cb->list);
            lv_aic_player_set_auto_restart(play_cb->player, false);
        } else {
            lv_img_set_src(play_mode, LVGL_PATH(aic_audio/circle_one.png));
            lv_aic_player_set_auto_restart(play_cb->player, true);
        }
    }
}

static void play_continue_pause_cb(lv_event_t *e)
{
    const int status_resume = 0;
    const int status_pause = 1;

    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *play_control = lv_event_get_target(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        if (play_cb->play_status == 0) {
            lv_timer_resume(play_time_timer);
            lv_timer_resume(cover_rotate_timer);
            lv_timer_resume(fft_timer); // 恢复播放时开启频谱刷新
            lv_img_set_src(play_control, LVGL_PATH(aic_audio/pause.png));
            lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_RESUME, NULL);
        } else {
            lv_timer_pause(play_time_timer);
            lv_timer_pause(cover_rotate_timer);
            lv_timer_pause(fft_timer); // 暂停播放时挂起频谱刷新
            lv_img_set_src(play_control, LVGL_PATH(aic_audio/play.png));
            lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_PAUSE, NULL);
        }
    }

    play_cb->play_status = play_cb->play_status == status_resume ? status_pause : status_resume;
}

static void play_status_update(easy_player_t *play_cb, int anima_in)
{
    media_list_get_info(play_cb->list, &play_cb->cur_info, play_cb->cur_pos);

    lv_img_set_src(cover, play_cb->cur_info.cover);
    lv_bar_set_range(progress, 0, play_cb->cur_info.duration_ms);
    lv_bar_set_value(progress, 0, LV_ANIM_OFF);
    lv_label_set_text_fmt(duration, "%02d:%02d", 0, 0);
    lv_img_set_src(name, play_cb->cur_info.name);
    lv_img_set_src(album, play_cb->cur_info.album);
    lv_img_set_src(author, play_cb->cur_info.author);
    lv_img_set_src(introduce, play_cb->cur_info.introduce);
    lv_img_set_src(text_file, play_cb->cur_info.text_file);

    cover_rotate_angle = 0;
    lv_img_set_angle(cover, 0);

    lv_timer_pause(cover_rotate_timer);
    lv_timer_pause(play_time_timer);
    lv_timer_pause(fft_timer); // 切歌动画开始前挂起频谱

    lv_anim_del_all();

    cover_move_anima(cover, anima_in);
    /* the timer resume when play point anim has been deleted */
    play_point_rotate_anima(play_point, play_cb);
}

#define PLAYER_CMD_NEXT 1
#define PLAYER_CMD_PREV 2

void player_handle(easy_player_t *play_cb, uint8_t cmd)
{
    int info_num = media_list_get_info_num(play_cb->list);

    if (cmd == PLAYER_CMD_NEXT)
    {
        play_cb->cur_pos++;
        if (play_cb->cur_pos >= info_num)
        {
            play_cb->cur_pos = 0;
        }
    }
    else if (cmd == PLAYER_CMD_PREV)
    {
        play_cb->cur_pos--;
        if (play_cb->cur_pos < 0)
        {
            play_cb->cur_pos = info_num - 1;
        }
    }
    play_cb->cur_info.duration_ms = 0;
    play_status_update(play_cb, ANIMA_COVER_IN);
    lv_aic_player_set_src(play_cb->player, play_cb->cur_info.source);
}

static void play_next_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        player_handle(play_cb, PLAYER_CMD_NEXT);
    }
}

static void play_last_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        player_handle(play_cb, PLAYER_CMD_PREV);
    }
}

static void play_time_update_cb(lv_timer_t * timer)
{
    easy_player_t *play_cb = (easy_player_t *)timer->user_data;
    u64 escap_time = 0;
    int minute = 0;
    int seconds = 0;
    bool play_end = false;

    lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_PLAY_END, &play_end);
    
    if(play_end && (play_cb->mode != PLAY_MODE_CIRCLE_ONE))
    {
        player_handle(play_cb, PLAYER_CMD_NEXT);
    }
    lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_GET_PLAY_TIME, &escap_time);
    minute = (escap_time / (1000 * 1000)) / 60;
    seconds = (escap_time / (1000 * 1000)) % 60;

    lv_bar_set_value(progress, escap_time / 1000, LV_ANIM_ON);
    lv_label_set_text_fmt(duration, "%02d:%02d", minute, seconds);
}

static void cover_rotate_cb(lv_timer_t * timer)
{
    cover_rotate_angle += 5;

    if (cover_rotate_angle >= 3600)
        cover_rotate_angle = 0;
    lv_img_set_angle(cover, cover_rotate_angle);
}

static void lv_anim_set_x(lv_anim_t* a, int32_t v)
{
   lv_obj_t *obj = (lv_obj_t *)a->user_data;
   lv_obj_set_style_x(obj, v, 0);
}

static void cover_move_anima(lv_obj_t *cover, int anima_in)
{
    const int cover_x1 = 36;
    lv_anim_t ui_cover_anim;
    lv_img_t *img = (lv_img_t *)cover;
    lv_coord_t width = img->w;

    int32_t start_value, end_value;

    if (anima_in == ANIMA_COVER_IN) {
        start_value = cover_x1 - width;
        end_value = cover_x1;
    } else {
        start_value = cover_x1;
        end_value = cover_x1 + width;
    }

    lv_anim_init(&ui_cover_anim);
    lv_anim_set_time(&ui_cover_anim, 300);
    lv_anim_set_user_data(&ui_cover_anim, cover);
    lv_anim_set_custom_exec_cb(&ui_cover_anim, lv_anim_set_x);
    lv_anim_set_values(&ui_cover_anim, start_value, end_value);
    lv_anim_set_path_cb(&ui_cover_anim, lv_anim_path_linear);
    lv_anim_set_delay(&ui_cover_anim, ANIMA_DELAY_TIME_MS);
    lv_anim_set_deleted_cb(&ui_cover_anim, NULL);
    lv_anim_set_playback_time(&ui_cover_anim, 0);
    lv_anim_set_playback_delay(&ui_cover_anim, 0);
    lv_anim_set_repeat_count(&ui_cover_anim, 0);
    lv_anim_set_repeat_delay(&ui_cover_anim, 0);
    lv_anim_set_early_apply(&ui_cover_anim, false);

    lv_anim_start(&ui_cover_anim);
}

static void ui_anim_start_play_and_free(lv_anim_t *a)
{
    ui_anim_user_data_t *usr = (ui_anim_user_data_t *)a->user_data;
    easy_player_t *play_cb = (easy_player_t *)usr->player;

    play_cb->play_status = 0;
    lv_img_set_src(play_control, LVGL_PATH(aic_audio/pause.png));
    lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_START, NULL);
    lv_timer_resume(play_time_timer);
    lv_timer_resume(cover_rotate_timer);
    lv_timer_resume(fft_timer); // 动画播放完毕，正式开始音频流时恢复频谱刷新

    lv_mem_free(a->user_data);
}

static void lv_anim_set_rotate(lv_anim_t* a, int32_t v)
{
    ui_anim_user_data_t *usr = (ui_anim_user_data_t *)a->user_data;
    lv_img_set_angle(usr->target, v);
}

static void play_point_rotate_anima(lv_obj_t *play_point, easy_player_t *player)
{
    lv_anim_t ui_point_up_anim;
    lv_anim_t ui_point_down_anim;

    const int up_anim_time = 300;
    const int wait_time = 200;

    ui_anim_user_data_t *anim_user_data = lv_mem_alloc(sizeof(ui_anim_user_data_t));
    anim_user_data->target = play_point;
    anim_user_data->player = player;

    lv_anim_init(&ui_point_up_anim);
    lv_anim_set_time(&ui_point_up_anim, up_anim_time);
    lv_anim_set_user_data(&ui_point_up_anim, anim_user_data);
    lv_anim_set_custom_exec_cb(&ui_point_up_anim, lv_anim_set_rotate);
    lv_anim_set_values(&ui_point_up_anim, 0, -300);
    lv_anim_set_path_cb(&ui_point_up_anim, lv_anim_path_linear);
    lv_anim_set_delay(&ui_point_up_anim, ANIMA_DELAY_TIME_MS);
    lv_anim_set_deleted_cb(&ui_point_up_anim, NULL);
    lv_anim_set_playback_time(&ui_point_up_anim, 0);
    lv_anim_set_playback_delay(&ui_point_up_anim, 0);
    lv_anim_set_repeat_count(&ui_point_up_anim, 0);
    lv_anim_set_repeat_delay(&ui_point_up_anim, 0);
    lv_anim_set_early_apply(&ui_point_up_anim, false);

    lv_anim_init(&ui_point_down_anim);
    lv_anim_set_time(&ui_point_down_anim, up_anim_time);
    lv_anim_set_user_data(&ui_point_down_anim, anim_user_data);
    lv_anim_set_custom_exec_cb(&ui_point_down_anim, lv_anim_set_rotate);
    lv_anim_set_values(&ui_point_down_anim, -300, 0);
    lv_anim_set_path_cb(&ui_point_down_anim, lv_anim_path_linear);
    lv_anim_set_delay(&ui_point_down_anim, ANIMA_DELAY_TIME_MS + up_anim_time + wait_time);
    lv_anim_set_deleted_cb(&ui_point_down_anim, ui_anim_start_play_and_free);
    lv_anim_set_playback_time(&ui_point_down_anim, 0);
    lv_anim_set_playback_delay(&ui_point_down_anim, 0);
    lv_anim_set_repeat_count(&ui_point_down_anim, 0);
    lv_anim_set_repeat_delay(&ui_point_down_anim, 0);
    lv_anim_set_early_apply(&ui_point_down_anim, false);

    lv_anim_start(&ui_point_up_anim);
    lv_anim_start(&ui_point_down_anim);
}