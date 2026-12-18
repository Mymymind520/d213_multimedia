#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "lv_aic_player.h"
#include "start_ui.h"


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
            strcpy(info.author, SYS_IMG_PATH"app_music/singer_name_zhaodage.png");
            strcpy(info.album, SYS_IMG_PATH"app_music/album_name_none.png");
            strcpy(info.cover, SYS_IMG_PATH"app_music/song_img_leisure_time.png");
            strcpy(info.text_file, SYS_IMG_PATH"app_music/lyric_enjoy.png");
            strcpy(info.introduce, SYS_IMG_PATH"app_music/lyric_welcome.png");
            
            get_media_info_from_src(player, info.source, &info);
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
#if 1
    // 清空现有媒体列表（假设存在清空方法，根据实际替换）
    // media_list_clear(player->list);
    
    rt_kprintf("Scanning audio files in: %s\n", dir_path);
    
    // 扫描目录
    scan_directory(dir_path, player, &media_count);
    
    rt_kprintf("Scanned %d audio files.\n", media_count);
    
    if (media_count == 0) {
        rt_kprintf("No audio files found in %s\n", dir_path);
    }
#else
    strcpy(info.name, SYS_IMG_PATH"app_music/song_name_leisure_time.png");
    //lv_snprintf(info.source, sizeof(info.source), "L:/sdcard/music/爱你-陈芳语.mp3");
    lv_snprintf(info.source, sizeof(info.source), "L:/sdcard/sin.mp3");
    strcpy(info.author, SYS_IMG_PATH"app_music/singer_name_zhaodage.png");
    strcpy(info.album, SYS_IMG_PATH"app_music/album_name_none.png");
    strcpy(info.cover, SYS_IMG_PATH"app_music/song_img_leisure_time.png");
    strcpy(info.text_file, SYS_IMG_PATH"app_music/lyric_enjoy.png");
    strcpy(info.introduce, SYS_IMG_PATH"app_music/lyric_welcome.png");
    get_media_info_from_src(player, (const char *)info.source, &info);
    media_list_add_info(player->list, &info);
#endif
}

static float fft_buf[1024];
__volatile int fft_buf_len = 0;
void copy_fft_data(float *buf, int len)
{
    if (len > 1024) len = 1024;
    if (len <= 0) return;
    memcpy(fft_buf, buf, len * sizeof(float));
    fft_buf_len = len;
}

#define BAR_CNT_VERTICAL    64  // 竖直频谱柱数量
#define BAR_WIDTH           8   // 每个频谱柱的宽度
#define BAR_GAP             2   // 频谱柱间隔

// 竖直频谱绘制事件回调
static void spectrum_vertical_draw_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if(code == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        // 无需额外扩展绘制区域
        lv_event_set_ext_draw_size(e, 0);
    }
    else if(code == LV_EVENT_COVER_CHECK) {
        lv_event_set_cover_res(e, LV_COVER_RES_NOT_COVER);
    }
    else if(code == LV_EVENT_DRAW_MAIN_BEGIN) {
        lv_obj_t * obj = lv_event_get_target(e);
        lv_layer_t * layer = lv_event_get_layer(e);

        lv_opa_t opa = lv_obj_get_style_opa_recursive(obj, LV_PART_MAIN);
        if(opa <= LV_OPA_MIN) return;

        if(fft_buf_len <= 0) return;

        // 获取控件坐标和尺寸
        lv_area_t obj_coords;
        lv_obj_get_coords(obj, &obj_coords);
        int32_t width = lv_obj_get_width(obj);
        int32_t height = lv_obj_get_height(obj);
        
        // 计算频谱柱的布局
        int32_t total_width = BAR_CNT_VERTICAL * BAR_WIDTH + (BAR_CNT_VERTICAL - 1) * BAR_GAP;
        int32_t start_x = (width - total_width) / 2;
        
        // 创建矩形绘制描述符
        lv_draw_rect_dsc_t rect_dsc;
        lv_draw_rect_dsc_init(&rect_dsc);
        rect_dsc.bg_opa = LV_OPA_COVER;
        rect_dsc.radius = 0;
        rect_dsc.border_width = 0;
        
        int current_len = fft_buf_len;
        // 计算每个频谱柱对应合并的 fft_buf 频段步长
        int step = current_len / BAR_CNT_VERTICAL;
        if (step < 1) step = 1;

        // 绘制每个频谱柱
        for(uint32_t i = 0; i < BAR_CNT_VERTICAL; i++) 
        {
            float sum = 0.f;
            int count = 0;
            
            // 计算当前频段的幅值平均值
            for (int j = 0; j < step && (i * step + j) < current_len; j++) {
                sum += fft_buf[i * step + j];
                count++;
            }
            float avg = count > 0 ? (sum / count) : 0;

            // 将幅值映射到 0~320 像素高度
            // 注：这里的 1000.0f 是动态缩放系数，根据你实际驱动传出的 FFT 数据幅值大小可以微调
            int bar_height = (int)(avg * 3.2f);
            if(0)
            {
                bar_height = (int)(fft_buf[i*step*3/4] * 3.2f);
            }
            if(bar_height > height) bar_height = height;
            if(bar_height < 5) bar_height = 5;
            
            // 计算位置
            int32_t x = start_x + i * (BAR_WIDTH + BAR_GAP) + obj_coords.x1;
            int32_t y = obj_coords.y1 + height - bar_height;
            
            // 根据高度设置颜色渐变
            float ratio = (float)bar_height / height;
            if(ratio < 0.33f) {
                // 低频段：蓝色到青色
                uint8_t blue = 255;
                uint8_t green = (uint8_t)(ratio * 3 * 255);
                rect_dsc.bg_color = lv_color_make(0, green, blue);
            } else if(ratio < 0.66f) {
                // 中频段：青色到黄色
                float r = (ratio - 0.33f) * 3;
                uint8_t red = (uint8_t)(r * 255);
                uint8_t green = 255;
                uint8_t blue = (uint8_t)((1 - r) * 255);
                rect_dsc.bg_color = lv_color_make(red, green, blue);
            } else {
                // 高频段：黄色到红色
                float r = (ratio - 0.66f) * 3;
                uint8_t red = 255;
                uint8_t green = (uint8_t)((1 - r) * 255);
                uint8_t blue = 0;
                rect_dsc.bg_color = lv_color_make(red, green, blue);
            }
            
            // 绘制矩形柱
            lv_area_t bar_area;
            bar_area.x1 = x;
            bar_area.y1 = y;
            bar_area.x2 = x + BAR_WIDTH - 1;
            bar_area.y2 = obj_coords.y1 + height - 1;
            
            lv_draw_rect(layer, &rect_dsc, &bar_area);
            
            // 绘制顶部高光
            if(bar_height > 5) {
                lv_draw_rect_dsc_t highlight_dsc;
                lv_draw_rect_dsc_init(&highlight_dsc);
                highlight_dsc.bg_opa = LV_OPA_50;
                highlight_dsc.bg_color = lv_color_white();
                highlight_dsc.radius = 0;
                highlight_dsc.border_width = 0;
                
                lv_area_t hl_area;
                hl_area.x1 = x + 1;
                hl_area.y1 = y;
                hl_area.x2 = x + BAR_WIDTH - 2;
                hl_area.y2 = y + 2;
                
                lv_draw_rect(layer, &highlight_dsc, &hl_area);
            }
        }

        // char buf[16];
        // lv_snprintf(buf, sizeof(buf), "fft:%4d", fft_buf_len);

        // lv_point_t label_size;
        // lv_text_get_size(&label_size, buf, LV_FONT_DEFAULT, 0, 0, LV_COORD_MAX, 0);
        // lv_area_t label_area;
        // label_area.x1 = 0;
        // label_area.x2 = label_size.x - 1;
        // label_area.y1 = 0;
        // label_area.y2 = label_size.y - 1;

        // lv_area_align(&label_area, &obj_coords, LV_ALIGN_TOP_LEFT, 10, 10);

        // lv_draw_label_dsc_t label_draw_dsc;
        // lv_draw_label_dsc_init(&label_draw_dsc);
        // label_draw_dsc.color = lv_color_white();
        // label_draw_dsc.font = LV_FONT_DEFAULT;
        // label_draw_dsc.text = buf;
        // label_draw_dsc.text_local = true;
        // lv_draw_label(layer, &label_draw_dsc, &label_area);
    }
}


app_music_ui app_music_ui_obj;

static app_music_ui *get_ui_obj(void)
{
    return &app_music_ui_obj;
}

easy_player_t player;

static void lv_anim_set_offset_x(lv_anim_t* a, int32_t v)
{
   lv_obj_t *obj = (lv_obj_t *)a->user_data;
   lv_obj_align(obj, LV_ALIGN_CENTER, v, 0);
}

static void cover_move_anima(lv_obj_t *cover, int anima_in)
{
    const int cover_x1 = 36;
    lv_anim_t ui_cover_anim;
    lv_image_t *img = (lv_image_t *)cover;
    lv_coord_t width = img->w;

    int32_t start_value, end_value;

    start_value = -80;
    end_value = 0;

    lv_anim_init(&ui_cover_anim);
    lv_anim_set_time(&ui_cover_anim, 300);
    lv_anim_set_user_data(&ui_cover_anim, cover);
    lv_anim_set_custom_exec_cb(&ui_cover_anim, lv_anim_set_offset_x);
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
    app_music_ui * obj = &app_music_ui_obj;
    ui_anim_user_data_t *usr = (ui_anim_user_data_t *)a->user_data;
    easy_player_t *play_cb = (easy_player_t *)usr->player;

    play_cb->play_status = 0;
    lv_img_set_src(obj->play_ctr_btn[1], SYS_IMG_PATH"app_music/btn_pause.png");
    lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_START, NULL);
    lv_timer_resume(obj->play_time_timer);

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

/**
 * 解析LRC时间标签
 * @param line 歌词行文本
 * @return 时间（毫秒），失败返回-1
 */
static int parse_lrc_time(const char *line) {
    int min = 0, sec = 0, ms = 0;
    if (sscanf(line, "[%d:%d.%d]", &min, &sec, &ms) == 3) {
        return (min * 60 + sec) * 1000 + ms * 10;
    }
    if (sscanf(line, "[%d:%d]", &min, &sec) == 2) {
        return (min * 60 + sec) * 1000;
    }
    return -1;
}

/**
 * 加载并解析LRC文件
 * @param parser 歌词解析器
 * @param lrc_path LRC文件路径
 * @return 成功返回0，失败返回-1
 */
static int lrc_load_file1(lrc_parser_t *parser, const char *lrc_path) {
    lv_fs_file_t file;
    lv_fs_res_t res;
    char line[512];
    char text[LRC_LINE_MAX];
    int time_ms;
    uint32_t bytes_read;
    
    // 初始化解析器
    memset(parser, 0, sizeof(lrc_parser_t));
    parser->current_line = -1;
    parser->valid = false;
    
    // 打开文件
    res = lv_fs_open(&file, lrc_path, LV_FS_MODE_RD);
    if (res != LV_FS_RES_OK) {
        rt_kprintf("Cannot open LRC file: %s\n", lrc_path);
        return -1;
    }
    
    // 逐行读取解析
    while (parser->line_count < LRC_LINES_MAX) {
        memset(line, 0, sizeof(line));
        res = lv_fs_read(&file, line, sizeof(line) - 1, &bytes_read);
        if (res != LV_FS_RES_OK || bytes_read == 0) {
            break;
        }
        
        // 去除换行符
        char *newline = strchr(line, '\r');
        if (newline) *newline = '\0';
        newline = strchr(line, '\n');
        if (newline) *newline = '\0';
        
        // 解析时间标签
        time_ms = parse_lrc_time(line);
        if (time_ms >= 0) {
            // 提取歌词文本（在最后一个']'之后）
            char *text_start = strrchr(line, ']');
            if (text_start) {
                text_start++; // 跳过']'
                // 去除前导空格
                while (*text_start == ' ') text_start++;
                
                strncpy(parser->lines[parser->line_count].text, text_start, LRC_LINE_MAX - 1);
                parser->lines[parser->line_count].time_ms = time_ms;
                parser->line_count++;
            }
        }
    }
    
    lv_fs_close(&file);
    
    if (parser->line_count > 0) {
        parser->valid = true;
        rt_kprintf("LRC file loaded: %s, %d lines\n", lrc_path, parser->line_count);
        return 0;
    }
    
    return -1;
}

static int lrc_load_file(lrc_parser_t *parser, const char *lrc_path) {
    lv_fs_file_t file;
    lv_fs_res_t res;
    char line[512];
    uint32_t bytes_read;
    char *line_ptr;
    size_t line_len;
    
    // 初始化解析器
    memset(parser, 0, sizeof(lrc_parser_t));
    parser->current_line = -1;
    parser->valid = false;
    
    // 检查路径有效性
    if (!lrc_path || strlen(lrc_path) == 0) {
        rt_kprintf("Invalid LRC path\n");
        return -1;
    }
    
    rt_kprintf("Trying to open LRC file: %s\n", lrc_path);
    
    // 打开文件
    res = lv_fs_open(&file, lrc_path, LV_FS_MODE_RD);
    if (res != LV_FS_RES_OK) {
        rt_kprintf("Cannot open LRC file: %s (error code: %d)\n", lrc_path, res);
        return -1;
    }
    
    rt_kprintf("LRC file opened successfully: %s\n", lrc_path);
    
    // 重置文件指针到开头
    lv_fs_seek(&file, 0, LV_FS_SEEK_SET);
    
    // 逐行读取解析
    char file_buffer[4096]; // 文件读取缓冲区
    uint32_t total_bytes = 0;
    
    res = lv_fs_read(&file, file_buffer, sizeof(file_buffer) - 1, &total_bytes);
    if (res != LV_FS_RES_OK) {
        rt_kprintf("Failed to read LRC file\n");
        lv_fs_close(&file);
        return -1;
    }
    
    file_buffer[total_bytes] = '\0';
    
    rt_kprintf("Read %lu bytes from LRC file\n", (unsigned long)total_bytes);
    
    // 按行分割处理
    char *save_ptr;
    char *line_token = strtok_r(file_buffer, "\r\n", &save_ptr);
    
    while (line_token != NULL && parser->line_count < LRC_LINES_MAX) {
        // 解析时间标签
        int time_ms = parse_lrc_time(line_token);
        if (time_ms >= 0) {
            // 提取歌词文本（在最后一个']'之后）
            char *text_start = strrchr(line_token, ']');
            if (text_start) {
                text_start++; // 跳过']'
                // 去除前导空格
                while (*text_start == ' ' || *text_start == '\t') text_start++;
                
                // 如果文本不为空，添加到列表
                if (*text_start != '\0') {
                    strncpy(parser->lines[parser->line_count].text, text_start, LRC_LINE_MAX - 1);
                    parser->lines[parser->line_count].text[LRC_LINE_MAX - 1] = '\0';
                    parser->lines[parser->line_count].time_ms = time_ms;
                    
                    rt_kprintf("LRC line %d: [%d] %s\n", parser->line_count, time_ms, parser->lines[parser->line_count].text);
                    parser->line_count++;
                }
            }
        }
        
        line_token = strtok_r(NULL, "\r\n", &save_ptr);
    }
    
    lv_fs_close(&file);
    
    if (parser->line_count > 0) {
        parser->valid = true;
        rt_kprintf("LRC file loaded successfully: %s, %d lines\n", lrc_path, parser->line_count);
        return 0;
    }
    
    rt_kprintf("No valid LRC lines found in: %s\n", lrc_path);
    return -1;
}

/**
 * 根据播放时间查找当前歌词行
 * @param parser 歌词解析器
 * @param play_time_ms 当前播放时间（毫秒）
 * @return 当前歌词行索引，-1表示未找到
 */
static int lrc_find_current_line(lrc_parser_t *parser, uint32_t play_time_ms) {
    if (!parser->valid || parser->line_count == 0) {
        return -1;
    }
    
    // 查找最后一个时间戳小于等于当前播放时间的行
    int found = -1;
    for (int i = 0; i < parser->line_count; i++) {
        if (parser->lines[i].time_ms <= play_time_ms) {
            found = i;
        } else {
            break;
        }
    }
    
    return found;
}

/**
 * 更新歌词显示
 * @param obj UI对象
 * @param play_time_ms 当前播放时间（毫秒）
 */
static void lrc_update_display1(app_music_ui *obj, uint32_t play_time_ms) {
    lrc_parser_t *parser = &obj->lrc_parser;
    int current = lrc_find_current_line(parser, play_time_ms);
    
    // 如果歌词没有变化，不需要更新
    if (current == parser->current_line) {
        return;
    }
    parser->current_line = current;
    
    if (!parser->valid || current < 0) {
        // 无歌词或未找到对应行
        for (int i = 0; i < LRC_DISPLAY_LINES; i++) {
            if (i == 0) {
                lv_label_set_text(obj->lrc_labels[i], "无歌词文件");
                lv_obj_set_style_text_color(obj->lrc_labels[i], lv_color_hex(0xFF8800), 0); // 橙色
            } else {
                lv_label_set_text(obj->lrc_labels[i], "");
            }
        }
        return;
    }
    
    // 设置三行歌词显示
    // 第0行：上一句（当前行的上一句）
    int prev_index = current > 0 ? current - 1 : -1;
    if (prev_index >= 0) {
        lv_label_set_text(obj->lrc_labels[0], parser->lines[prev_index].text);
        lv_obj_set_style_text_color(obj->lrc_labels[0], lv_color_hex(0x666666), 0); // 灰色
    } else {
        lv_label_set_text(obj->lrc_labels[0], "");
    }
    
    // 第1行：当前句（橙色高亮）
    lv_label_set_text(obj->lrc_labels[1], parser->lines[current].text);
    lv_obj_set_style_text_color(obj->lrc_labels[1], lv_color_hex(0xFF8800), 0); // 橙色
    
    // 第2行：下一句
    int next_index = current + 1 < parser->line_count ? current + 1 : -1;
    if (next_index >= 0) {
        lv_label_set_text(obj->lrc_labels[2], parser->lines[next_index].text);
        lv_obj_set_style_text_color(obj->lrc_labels[2], lv_color_hex(0x666666), 0); // 灰色
    } else {
        lv_label_set_text(obj->lrc_labels[2], "");
    }
}

static void lrc_update_display(app_music_ui *obj, uint32_t play_time_ms) {
    lrc_parser_t *parser = &obj->lrc_parser;
    int current = lrc_find_current_line(parser, play_time_ms);
    
    // 如果歌词没有变化，不需要更新
    if (current == parser->current_line && parser->valid) {
        return;
    }
    parser->current_line = current;
    
    // 检查歌词是否有效
    if (!parser->valid || parser->line_count == 0) {
        // 无歌词或歌词文件无效，清空所有行
        for (int i = 0; i < LRC_DISPLAY_LINES; i++) {
            if (i == 1) {
                // 中间行显示"无歌词文件"
                lv_label_set_text(obj->lrc_labels[i], "无歌词文件");
                lv_obj_set_style_text_color(obj->lrc_labels[i], lv_color_hex(0xFF8800), 0); // 橙色
            } else {
                // 其他行清空
                lv_label_set_text(obj->lrc_labels[i], "");
            }
        }
        return;
    }
    
    // 检查是否找到当前播放位置对应的歌词
    if (current < 0) {
        // 未找到对应行，可能歌曲刚开始
        for (int i = 0; i < LRC_DISPLAY_LINES; i++) {
            if (i == 1) {
                lv_label_set_text(obj->lrc_labels[i], "即将开始...");
                lv_obj_set_style_text_color(obj->lrc_labels[i], lv_color_hex(0xFF8800), 0); // 橙色
            } else {
                lv_label_set_text(obj->lrc_labels[i], "");
            }
        }
        return;
    }
    
    // 设置三行歌词显示
    // 第0行：上一句（当前行的上一句）
    int prev_index = current > 0 ? current - 1 : -1;
    if (prev_index >= 0) {
        lv_label_set_text(obj->lrc_labels[0], parser->lines[prev_index].text);
        lv_obj_set_style_text_color(obj->lrc_labels[0], lv_color_hex(0x666666), 0); // 灰色
    } else {
        lv_label_set_text(obj->lrc_labels[0], "");
    }
    
    // 第1行：当前句（橙色高亮）
    lv_label_set_text(obj->lrc_labels[1], parser->lines[current].text);
    lv_obj_set_style_text_color(obj->lrc_labels[1], lv_color_hex(0xFF8800), 0); // 橙色
    
    // 第2行：下一句
    int next_index = current + 1 < parser->line_count ? current + 1 : -1;
    if (next_index >= 0) {
        lv_label_set_text(obj->lrc_labels[2], parser->lines[next_index].text);
        lv_obj_set_style_text_color(obj->lrc_labels[2], lv_color_hex(0x666666), 0); // 灰色
    } else {
        lv_label_set_text(obj->lrc_labels[2], "");
    }
}

/**
 * 根据音频文件路径获取对应的LRC文件路径
 * @param audio_path 音频文件路径
 * @param lrc_path 输出的LRC文件路径
 * @param max_len 输出缓冲区大小
 */
static void get_lrc_path1(const char *audio_path, char *lrc_path, int max_len) {
    // 复制路径
    strncpy(lrc_path, audio_path, max_len);
    
    // 查找最后一个'.'
    char *dot = strrchr(lrc_path, '.');
    if (dot) {
        // 替换扩展名为.lrc
        strncpy(dot, ".lrc", max_len - (dot - lrc_path));
    }
}

/**
 * 根据音频文件路径获取对应的LRC文件路径
 * @param audio_path 音频文件路径
 * @param lrc_path 输出的LRC文件路径
 * @param max_len 输出缓冲区大小
 */
static void get_lrc_path(const char *audio_path, char *lrc_path, int max_len) {
    // 复制路径
    strncpy(lrc_path, audio_path, max_len);
    lrc_path[max_len - 1] = '\0';
    
    // 查找最后一个'.'
    char *dot = strrchr(lrc_path, '.');
    if (dot) {
        // 替换扩展名为.lrc
        size_t base_len = dot - lrc_path;
        if (base_len + 5 <= max_len) { // 4 for ".lrc" + null terminator
            strcpy(dot, ".lrc");
        } else {
            rt_kprintf("LRC path too long: %s\n", audio_path);
            lrc_path[0] = '\0';
        }
    } else {
        // 没有扩展名，直接添加.lrc
        size_t base_len = strlen(lrc_path);
        if (base_len + 5 <= max_len) {
            strcat(lrc_path, ".lrc");
        } else {
            rt_kprintf("LRC path too long: %s\n", audio_path);
            lrc_path[0] = '\0';
        }
    }
    
    rt_kprintf("LRC path: %s -> %s\n", audio_path, lrc_path);
}

static void play_status_update(easy_player_t *play_cb, int anima_in)
{
    app_music_ui * obj = &app_music_ui_obj;

    media_list_get_info(play_cb->list, &play_cb->cur_info, play_cb->cur_pos);

    lv_img_set_src(obj->cover, play_cb->cur_info.cover);
    lv_obj_center(obj->cover);
    lv_bar_set_range(obj->paly_bar, 0, play_cb->cur_info.duration_ms);
    lv_bar_set_value(obj->paly_bar, 0, LV_ANIM_ON);
    lv_label_set_text_fmt(obj->play_time, "%02d:%02d", 0, 0);
    // lv_img_set_src(obj->name, play_cb->cur_info.name);
    // lv_img_set_src(obj->album, play_cb->cur_info.album);
    // lv_img_set_src(obj->author, play_cb->cur_info.author);
    // lv_img_set_src(obj->introduce, play_cb->cur_info.introduce);
    // lv_img_set_src(obj->text_file, play_cb->cur_info.text_file);

    obj->cover_rotate_angle = 0;
    lv_img_set_angle(obj->cover, 0);

    lv_timer_pause(obj->play_time_timer);
    lv_anim_del_all();
    cover_move_anima(obj->cover, anima_in);
    play_point_rotate_anima(obj->play_point, play_cb);

    // 先重置歌词解析器，防止保留上一首的歌词
    memset(&obj->lrc_parser, 0, sizeof(lrc_parser_t));
    obj->lrc_parser.valid = false;
    obj->lrc_parser.current_line = -1;
    obj->lrc_parser.line_count = 0;
    
    // 获取LRC文件路径
    get_lrc_path(play_cb->cur_info.source, obj->current_lrc_file, MAX_PATH_LEN);
    
    // 加载歌词文件
    if (lrc_load_file(&obj->lrc_parser, obj->current_lrc_file) != 0) {
        // 加载失败，确保状态为无效
        obj->lrc_parser.valid = false;
        obj->lrc_parser.current_line = -1;
        obj->lrc_parser.line_count = 0;
        rt_kprintf("No LRC file found for: %s\n", play_cb->cur_info.source);
    }
    
    // 立即更新歌词显示（清空旧歌词或显示新歌词）
    lrc_update_display(obj, 0);
}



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
    lv_label_set_text(get_ui_obj()->name, play_cb->cur_info.name);
    lv_obj_align(get_ui_obj()->name, LV_ALIGN_TOP_MID, 0, 42);

    lv_label_set_text_fmt(get_ui_obj()->full_time, "%02ld:%02ld", GET_MINUTES(play_cb->cur_info.duration_ms), GET_SECONDS(play_cb->cur_info.duration_ms));
}

static void play_next_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        player_handle(play_cb, PLAYER_CMD_NEXT);
    }
}

static void play_pre_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    if (code == LV_EVENT_CLICKED) {
        player_handle(play_cb, PLAYER_CMD_PREV);
    }
}

static void play_pause_cb(lv_event_t *e)
{
    app_music_ui * obj = &app_music_ui_obj;
    const int status_resume = 0;
    const int status_pause = 1;

    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *play_control = lv_event_get_target(e);
    easy_player_t *play_cb = (easy_player_t *)lv_event_get_user_data(e);

    const char * play_img_src = SYS_IMG_PATH"app_music/btn_play.png";
    const char * pause_img_src = SYS_IMG_PATH"app_music/btn_pause.png";

    if (code == LV_EVENT_CLICKED) {
        if (play_cb->play_status == 0) {
            lv_timer_resume(obj->play_time_timer);
            lv_img_set_src(play_control, pause_img_src);
            lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_RESUME, NULL);
        }
        else {
            lv_timer_pause(obj->play_time_timer);
            lv_img_set_src(play_control, play_img_src);
            lv_aic_player_set_cmd(play_cb->player, LV_AIC_PLAYER_CMD_PAUSE, NULL);
        }
    }

    play_cb->play_status = play_cb->play_status == status_resume ? status_pause : status_resume;
}


static void app_music_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    app_music_ui * obj = &app_music_ui_obj;
    lv_obj_t * target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) 
    {
        if (target == obj->volume_bar)
        {
            get_common_assets()->volume = lv_bar_get_value(obj->volume_bar);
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

static void play_time_update_cb(lv_timer_t * timer)
{
    app_music_ui * obj = &app_music_ui_obj;
    static int count = 0;

    if(count % 3 == 0) //每120ms更新一次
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

        lv_bar_set_value(obj->paly_bar, escap_time / 1000, LV_ANIM_ON);
        lv_label_set_text_fmt(obj->play_time, "%02d:%02d", minute, seconds);

        if(lv_slider_get_value(obj->volume_bar) != get_common_assets()->volume)
        {
            lv_slider_set_value(obj->volume_bar, get_common_assets()->volume, LV_ANIM_ON);
        }

        // 更新歌词显示（每120ms更新一次）
        lrc_update_display(obj, escap_time / 1000); // 转换为毫秒
    }

    count++;
    //旋转封面
    obj->cover_rotate_angle += 5;
    if (obj->cover_rotate_angle >= 3600)
        obj->cover_rotate_angle = 0;
    lv_img_set_angle(obj->cover, obj->cover_rotate_angle);

    lv_obj_invalidate(obj->fft_cont);
}

void app_music_ui_init(void)
{
    int i;

    app_music_ui * obj = &app_music_ui_obj;

    obj->fft_bar_num = FFT_BARS_MAX;

    obj->main_bg = lv_obj_create(NULL);
    lv_obj_set_size(obj->main_bg, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_border_width(obj->main_bg, 0, 0);
    lv_obj_set_style_pad_all(obj->main_bg, 2, 0);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj->main_bg, 0, 0);
    lv_obj_center(obj->main_bg);

    player.player = lv_aic_player_create(obj->main_bg);
    player.list = media_list_create();
    media_list_init(&player, "L:/sdcard/music");
    media_list_get_info(player.list, &player.cur_info, MEDIA_TYPE_POS_OLDEST);

    // 先重置歌词解析器
    memset(&obj->lrc_parser, 0, sizeof(lrc_parser_t));
    obj->lrc_parser.valid = false;
    obj->lrc_parser.current_line = -1;
    obj->lrc_parser.line_count = 0;
    
    get_lrc_path(player.cur_info.source, obj->current_lrc_file, MAX_PATH_LEN);
    if (lrc_load_file(&obj->lrc_parser, obj->current_lrc_file) != 0) {
        obj->lrc_parser.valid = false;
        obj->lrc_parser.current_line = -1;
        obj->lrc_parser.line_count = 0;
    }

    obj->name = lv_label_create(obj->main_bg);
    lv_obj_set_style_text_font(obj->name, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_color(obj->name, lv_color_white(), 0);
    lv_label_set_text(obj->name, "音乐播放器");
    lv_obj_align(obj->name, LV_ALIGN_TOP_MID, 0, 42);

    obj->cover_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->cover_cont, LV_HOR_RES * 2 / 12, LV_HOR_RES * 2 / 12);
    lv_obj_set_style_border_width(obj->cover_cont, 0, 0);
    lv_obj_set_style_border_color(obj->cover_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->cover_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->cover_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->cover_cont, LV_ALIGN_TOP_LEFT, 20, 100);
    lv_obj_clear_flag(obj->cover_cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_image_t *lv_img_head;

    obj->cover = lv_img_create(obj->cover_cont);
    lv_img_set_src(obj->cover, player.cur_info.cover);
    lv_img_head = (lv_image_t *)obj->cover;
    lv_img_set_pivot(obj->cover, lv_img_head->w / 2, lv_img_head->h / 2); /* set center */
    lv_img_set_angle(obj->cover, 0);
    lv_img_set_antialias(obj->cover, true);
    lv_obj_center(obj->cover);

    obj->play_point = lv_img_create(obj->cover_cont);
    lv_img_set_src(obj->play_point, SYS_IMG_PATH"app_music/play_point.png");
    lv_img_head = (lv_image_t *)obj->play_point;
    lv_img_set_pivot(obj->play_point, lv_img_head->w * 0.6, lv_img_head->h * 0.13);
    lv_img_set_angle(obj->play_point, 0);
    lv_img_set_antialias(obj->play_point, true);
    lv_obj_align(obj->play_point, LV_ALIGN_CENTER, 70, -30);

    obj->control_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->control_cont, LV_HOR_RES * 5 / 10, LV_HOR_RES * 1 / 10);
    lv_obj_set_style_border_width(obj->control_cont, 0, 0);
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

    const char *btn_src[3] = {
        SYS_IMG_PATH"app_music/btn_prev.png",
        SYS_IMG_PATH"app_music/btn_pause.png",
        SYS_IMG_PATH"app_music/btn_next.png"
    };
    for(i=0;i<3;i++)
    {
        obj->play_ctr_btn[i] = lv_img_create(obj->control_cont);
        lv_img_set_src(obj->play_ctr_btn[i], btn_src[i]);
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

    obj->status_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->status_cont, LV_HOR_RES * 4 / 5, LV_HOR_RES / 20);
    lv_obj_set_style_border_width(obj->status_cont, 2, 0);
    lv_obj_set_style_border_color(obj->status_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->status_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->status_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->status_cont, LV_ALIGN_BOTTOM_MID, 0, -150);
    lv_obj_clear_flag(obj->status_cont, LV_OBJ_FLAG_SCROLLABLE);

    obj->paly_bar = lv_bar_create(obj->status_cont);
    lv_bar_set_range(obj->paly_bar, 0, player.cur_info.duration_ms);
    lv_bar_set_value(obj->paly_bar, 0, LV_ANIM_OFF);
    lv_obj_set_size(obj->paly_bar, LV_HOR_RES * 7 / 12, 26);
    lv_obj_align(obj->paly_bar, LV_ALIGN_CENTER, 0, 0);

    obj->full_time = lv_label_create(obj->status_cont);
    lv_label_set_text_fmt(obj->full_time, "%02ld:%02ld", GET_MINUTES(player.cur_info.duration_ms), GET_SECONDS(player.cur_info.duration_ms));
    lv_obj_set_style_text_font(obj->full_time, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_color(obj->full_time, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(obj->full_time, LV_ALIGN_LEFT_MID, 10, 0);

    obj->play_time = lv_label_create(obj->status_cont);
    lv_label_set_text_fmt(obj->play_time, "%02d:%02d", 0, 0);
    lv_obj_set_style_text_font(obj->play_time, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_color(obj->play_time, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(obj->play_time, LV_ALIGN_RIGHT_MID, -10, 0);

    obj->fft_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->fft_cont, LV_HOR_RES * 6 / 10, LV_HOR_RES * 7 / 20);
    lv_obj_set_style_radius(obj->fft_cont, 0, 0);
    lv_obj_set_style_border_width(obj->fft_cont, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(obj->fft_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->fft_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->fft_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->fft_cont, LV_ALIGN_TOP_MID, 0, 90);
    lv_obj_clear_flag(obj->fft_cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj->fft_cont, LV_OBJ_FLAG_CLICKABLE);
    // 添加绘制事件回调
    lv_obj_add_event_cb(obj->fft_cont, spectrum_vertical_draw_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_refresh_ext_draw_size(obj->fft_cont);

    //spectrum_draw_event_cb

    // // 弹性布局配置：水平平均分布，底端对齐
    // lv_obj_set_flex_flow(obj->fft_cont, LV_FLEX_FLOW_ROW);  // 水平行布局
    // lv_obj_set_flex_align(obj->fft_cont, LV_FLEX_ALIGN_SPACE_EVENLY,  // 主轴：平均分布
    //                                     LV_FLEX_ALIGN_END,         // 交叉轴：底端对齐
    //                                     LV_FLEX_ALIGN_END);      // 留白：居中
    // int bar_width = (LV_HOR_RES * 6 / 10 - 50) / FFT_BARS_MAX;
    // for (int i = 0; i < FFT_BARS_MAX; i++) {
    //     obj->fft_bars[i] = lv_obj_create(obj->fft_cont);
    //     lv_obj_set_size(obj->fft_bars[i], bar_width, 0); // 初始高度设为 0
        
    //     // 样式配置：抽取主题高亮色、移除黑边框、增加微弱圆角和半透明度
    //     lv_obj_set_style_bg_color(obj->fft_bars[i], lv_palette_main(LV_PALETTE_BLUE), LV_PART_MAIN);
    //     lv_obj_set_style_border_width(obj->fft_bars[i], 0, LV_PART_MAIN); 
    //     lv_obj_set_style_bg_opa(obj->fft_bars[i], LV_OPA_80, LV_PART_MAIN);
    //     lv_obj_set_style_radius(obj->fft_bars[i], 3, LV_PART_MAIN);
    //     lv_obj_clear_flag(obj->fft_bars[i], LV_OBJ_FLAG_SCROLLABLE); // 确保频谱柱不可滚动
    //     // 设置柱的弹性增长因子（如果需要不均匀宽度可以调整）
    //     // lv_obj_set_flex_grow(obj->fft_bars[i], 1);  // 取消注释可让所有柱均分宽度
    // }

    // 创建歌词容器（位于进度条上方）
    obj->lrc_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->lrc_cont, LV_HOR_RES * 3 / 5, LV_SIZE_CONTENT);
    lv_obj_set_style_border_width(obj->lrc_cont, 0, 0);
    lv_obj_set_style_border_color(obj->lrc_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->lrc_cont, 0, 0);
    lv_obj_set_style_bg_opa(obj->lrc_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->lrc_cont, LV_ALIGN_TOP_MID, 0, 90);
    lv_obj_clear_flag(obj->lrc_cont, LV_OBJ_FLAG_SCROLLABLE);
    
    // 设置歌词容器为弹性布局（垂直排列，居中对齐）
    lv_obj_set_flex_flow(obj->lrc_cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(obj->lrc_cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // 创建3行歌词标签
    for (i = 0; i < LRC_DISPLAY_LINES; i++) {
        obj->lrc_labels[i] = lv_label_create(obj->lrc_cont);
        lv_obj_set_style_text_font(obj->lrc_labels[i], get_common_assets()->font_24, 0);
        lv_obj_set_style_pad_all(obj->lrc_labels[i], 5, 0);
        lv_obj_set_width(obj->lrc_labels[i], LV_HOR_RES * 3 / 4);
        
        if (i == 1) {
            // 中间行（当前歌词）：橙色
            lv_obj_set_style_text_color(obj->lrc_labels[i], lv_color_hex(0xFF8800), 0);
            lv_label_set_text(obj->lrc_labels[i], "");
        } else {
            // 上下行：灰色
            lv_obj_set_style_text_color(obj->lrc_labels[i], lv_color_hex(0x666666), 0);
            lv_label_set_text(obj->lrc_labels[i], "");
        }
        
        // 设置文本居中对齐
        lv_obj_set_style_text_align(obj->lrc_labels[i], LV_TEXT_ALIGN_CENTER, 0);
        
        // 设置长文本模式
        lv_label_set_long_mode(obj->lrc_labels[i], LV_LABEL_LONG_SCROLL_CIRCULAR);
    }
    
    // 初始显示无歌词
    if (!obj->lrc_parser.valid) {
        lv_label_set_text(obj->lrc_labels[1], "无歌词文件");
    }

    obj->volume_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->volume_cont, 50, 300);
    lv_obj_set_style_border_width(obj->volume_cont, 0, 0);
    lv_obj_set_style_border_color(obj->volume_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_all(obj->volume_cont, 2, 0);
    lv_obj_set_style_bg_opa(obj->volume_cont, LV_OPA_TRANSP, 0);
    lv_obj_align(obj->volume_cont, LV_ALIGN_BOTTOM_LEFT, 20, -100);
    lv_obj_clear_flag(obj->volume_cont, LV_OBJ_FLAG_SCROLLABLE);

    obj->volume_bar = lv_slider_create(obj->volume_cont);
    lv_obj_set_size(obj->volume_bar, 20, 240);
    lv_obj_center(obj->volume_bar);
    lv_slider_set_range(obj->volume_bar, 5, 100);
    lv_slider_set_value(obj->volume_bar, get_common_assets()->volume, LV_ANIM_ON);
    lv_obj_add_event_cb(obj->volume_bar, app_music_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_music_event_cb, LV_EVENT_CLICKED, NULL);

    lv_aic_player_set_src(player.player, player.cur_info.source);
    lv_label_set_text(get_ui_obj()->name, player.cur_info.name);
    lv_obj_align(obj->name, LV_ALIGN_TOP_MID, 0, 42);

    lv_aic_player_set_cmd(player.player, LV_AIC_PLAYER_CMD_START, NULL);

    obj->play_time_timer = lv_timer_create(play_time_update_cb, 40 , &player);
}
