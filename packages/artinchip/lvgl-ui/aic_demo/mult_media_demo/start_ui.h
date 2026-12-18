/*
 * @Author: lovelessing 2773128204@qq.com
 * @Date: 2026-07-08 14:06:05
 * @LastEditors: lovelessing 2773128204@qq.com
 * @LastEditTime: 2026-08-06 23:01:45
 * @FilePath: \d213multimedia\packages\artinchip\lvgl-ui\aic_demo\mult_media_demo\start_ui.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
#ifndef START_UI_H
#define START_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

#define SYS_IMG_PATH "L:/rodata/lvgl_data/picture/"

typedef enum
{
    LANGUAGE_ENGLISH,
    LANGUAGE_CHINESE,
    LANGUAGE_CHINESE_TW,
}language_t;

typedef struct
{
    lv_font_t * font_128;
    lv_font_t * font_32;
    lv_font_t * font_24;
    uint8_t     screen_brightness;  //屏幕亮度
    uint8_t     volume;             //音量
    language_t  language;           //语言
}commom_assets;

typedef struct
{
    lv_obj_t * logo_pic;
    lv_obj_t * logo_label;
    lv_obj_t * power_label;
    lv_anim_t anim;
}start_ui;

commom_assets * get_common_assets();

//multmedia
#define BYTE_ALIGN(x, byte)     (((x) + ((byte) - 1))&(~((byte) - 1)))

#define GET_MINUTES(ms)         (((ms / 1000) % (60 * 60)) / 60)
#define GET_SECONDS(ms)         (((ms / 1000) % 60))

#define PLAY_MODE_CIRCLE        0
#define PLAY_MODE_RANDOM        1
#define PLAY_MODE_CIRCLE_ONE    2

#define MAX_PATH_LEN            120
#define MEDIA_INFO_MAX          64

#define MEDIA_TYPE_POS_LATEST   (MEDIA_INFO_MAX + 1)
#define MEDIA_TYPE_POS_OLDEST   (MEDIA_INFO_MAX + 2)

typedef enum {
    MEDIA_TYPE_AUDIO = 1,
    MEDIA_TYPE_VIDEO,
} media_type;

/**
 * @brief 媒体信息结构体
 * 
 * 用于存储音频或视频文件的相关元数据和资源路径信息
 */
typedef struct _media_info {
    char name[MAX_PATH_LEN];          /**< 媒体名称/标题，例如歌曲名或视频名 */
    char source[MAX_PATH_LEN];        /**< 媒体文件源路径，如 "L:/sdcard/music/song.mp3" */
    char author[MAX_PATH_LEN];        /**< 作者/艺术家名称，如歌手名或导演名 */
    char album[MAX_PATH_LEN];         /**< 专辑名称（仅适用于音频文件） */
    char introduce[MAX_PATH_LEN];     /**< 介绍信息/简介，可为歌词、剧情简介等文本文件路径 */
    char cover[MAX_PATH_LEN];         /**< 封面图片文件路径，用于显示专辑封面或视频缩略图 */
    char text_file[MAX_PATH_LEN];     /**< 配套文本文件路径，如歌词文件(.lrc)或字幕文件(.srt) */
    media_type type;                  /**< 媒体类型，如 AUDIO_TYPE, VIDEO_TYPE 等 */
    long duration_ms;                 /**< 媒体总时长，单位为毫秒(ms)，如 240000 表示4分钟 */
    long file_size_bytes;             /**< 媒体文件大小，单位为字节(bytes) */
} media_info_t;

typedef struct _media_list {
    int num;
    media_info_t info[MEDIA_INFO_MAX]; /* media_list */
} media_list_t;

typedef struct _easy_player {
    lv_obj_t *player;
    media_list_t *list;
    media_info_t cur_info;
    int cur_pos;
    int mode;
    int play_status;
} easy_player_t;

media_list_t *media_list_create(void);
int media_list_destroy(media_list_t *list);
int media_list_add_info(media_list_t *list, media_info_t *data);
int media_list_get_info(media_list_t *list, media_info_t *data, int pos);
int media_list_get_info_num(media_list_t *list);
int media_list_set_randomly(media_list_t *list);
void get_media_info_from_src(easy_player_t *player, const char *src_path, media_info_t *info);
int is_audio_file(const char *filename);
int is_video_file(const char *filename);

typedef struct
{
    lv_obj_t * main_bg;
    lv_obj_t * task_bar;
    lv_obj_t * cont;
    lv_obj_t * flo_btn;
    lv_obj_t * icon_bg[10];
    lv_obj_t * icon_img[10];
    lv_obj_t * icon_name[10];
}desktop_ui;

extern desktop_ui desktop_ui_obj;

#define PARA_SCREEN_BRI     0   //屏幕亮度

typedef struct
{
    lv_obj_t * main_cont;//下滑菜单
    lv_obj_t * setting;
    lv_obj_t * placeholder1;
    lv_obj_t * placeholder2;

    lv_obj_t * cont;
    lv_obj_t * ret_home;

    lv_obj_t * bri_cont;
    lv_obj_t * bri_title;
    lv_obj_t * bri_slider;
    lv_obj_t * bri_label;

    lv_obj_t * vol_cont;
    lv_obj_t * vol_title;
    lv_obj_t * vol_slider;
    lv_obj_t * vol_label;

    lv_timer_t *sys_timer;
}dropdown_setting_obj;

void dropdown_setting_opa_set(uint8_t mode);
void dropdown_setting_off(void);
void dropdown_setting_on(void);

#define LRC_LINE_MAX        128     // 单行歌词最大长度
#define LRC_LINES_MAX       200     // 歌词文件最大行数
#define LRC_DISPLAY_LINES   3       // 显示歌词行数
#define LRC_SCAN_RANGE      3       // 歌词扫描范围

// 歌词行结构体
typedef struct {
    uint32_t time_ms;               // 时间戳（毫秒）
    char text[LRC_LINE_MAX];        // 歌词文本
} lrc_line_t;

// 歌词解析器结构体
typedef struct {
    lrc_line_t lines[LRC_LINES_MAX];
    int line_count;
    int current_line;               // 当前播放行索引
    bool valid;                     // 歌词文件是否有效
} lrc_parser_t;

#define ANIMA_DELAY_TIME_MS     100
#define PLAYER_CMD_NEXT         1
#define PLAYER_CMD_PREV         2

#define ANIMA_COVER_IN          0
#define ANIMA_COVER_OUT         1
#define PLAY_MODE_CIRCLE        0
#define PLAY_MODE_RANDOM        1
#define PLAY_MODE_CIRCLE_ONE    2
#define FFT_BARS_MAX            64

typedef struct _ui_anim_user_data_t {
    lv_obj_t *target;
    easy_player_t *player;
    int32_t val;
} ui_anim_user_data_t;

typedef struct
{
    lv_obj_t * main_bg;                 //主容器

    lv_obj_t * cover_cont;              //封面容器
    int cover_rotate_angle;             //封面旋转角度
    lv_obj_t *play_point;               //封面指针
    lv_obj_t *cover;                    //封面图片

    lv_obj_t * control_cont;            //控制按钮容器
    lv_obj_t * play_ctr_btn[3];         //播放控制按钮

    lv_obj_t * status_cont;             //播放进度容器
    lv_obj_t * full_time;               //歌曲总时间
    lv_obj_t * play_time;               //播放时间
    lv_obj_t * paly_bar;                //播放进度条

    lv_obj_t * fft_cont;                //fft容器
    uint8_t fft_bar_num;                //fft条数
    lv_obj_t *fft_bars[FFT_BARS_MAX];   //fft条

    lv_timer_t *play_time_timer;        //播放时间定时器
    
    lv_obj_t *name;                     //名称
    lv_obj_t *album;                    //专辑
    lv_obj_t *author;                   //艺术家
    lv_obj_t *introduce;                //简介
    lv_obj_t *text_file;                //歌词

    lv_obj_t * volume_cont;             //音量容器
    lv_obj_t * volume_bar;              //音量进度条

    lv_obj_t *lrc_cont;                 // 歌词容器
    lv_obj_t *lrc_labels[LRC_DISPLAY_LINES];  // 歌词显示标签（最多3行）
    lrc_parser_t lrc_parser;            // 歌词解析器
    char current_lrc_file[MAX_PATH_LEN];  // 当前歌词文件路径

    lv_obj_t * home_btn;
}app_music_ui;

extern app_music_ui app_music_ui_obj;

typedef struct
{
    lv_obj_t * main_bg;                 //主容器

    lv_obj_t * control_cont;            //控制按钮容器
    lv_obj_t * play_ctr_btn[3];         //播放控制按钮

    lv_obj_t * status_cont;             //播放进度容器
    lv_obj_t * full_time;               //视频总时间
    lv_obj_t * pass_time;               //播放时间
    lv_obj_t * progress;                //播放进度条

    lv_timer_t *play_time_timer;        //播放时间定时器
    
    lv_obj_t *video_title;              //名称

    lv_obj_t * volume_cont;             //音量容器
    lv_obj_t * volume_bar;              //音量进度条

    lv_obj_t * home_btn;
}app_video_ui;

extern app_video_ui app_video_ui_obj;

typedef struct
{
    lv_obj_t * main_bg;     //主容器
    lv_obj_t * home_btn;    //主页按钮
    lv_obj_t * calendar;    //日历控件
    lv_obj_t * date_label;  //日期标签
    lv_obj_t * time_label;  //时间标签
    lv_obj_t * week_label;  //星期标签

    lv_timer_t * timer;     //定时器
}calendar_ui_t;

extern calendar_ui_t calendar_ui_obj;

// 设备信息数据结构
typedef struct
{
    lv_obj_t * main_bg;         // 主容器
    lv_obj_t * home_btn;        // 主页按钮
    lv_obj_t * info_panel;      // 信息面板
    lv_obj_t * title_label;     // 标题
    lv_timer_t * timer;         // 定时器（用于刷新）
}device_info_ui_t;

extern device_info_ui_t device_info_ui_obj;

// 图片信息结构体
typedef struct {
    char name[128];          // 文件名
    char path[256];          // 文件路径
    char ext[8];             // 扩展名
    uint32_t size;           // 文件大小
    uint32_t width;          // 图片宽度
    uint32_t height;         // 图片高度
    lv_img_dsc_t *img_dsc;   // LVGL图片描述符
} photo_info_t;

#define MAX_PHOTO_NUM   200

// 相册UI数据结构
typedef struct {
    lv_obj_t * main_bg;         // 主容器
    lv_obj_t * home_btn;        // 返回桌面按钮
    lv_obj_t * loading_spinner; // 加载缓冲圆环
    lv_obj_t * loading_label;   // 加载提示文字
    lv_obj_t * image_display;   // 图片显示对象
    lv_obj_t * prev_btn;        // 上一张按钮
    lv_obj_t * next_btn;        // 下一张按钮
    lv_obj_t * filename_label;  // 文件名显示
    lv_obj_t * detail_btn;      // 详情按钮
    lv_obj_t * auto_play_btn;   // 自动播放按钮
    lv_obj_t * interval_dropdown; // 切换时间下拉选择
    lv_obj_t * detail_window;   // 详情窗口
    lv_obj_t * control_panel;   // 控制面板容器
    
    lv_timer_t * auto_timer;    // 自动播放定时器
    lv_timer_t * hide_timer;    // 隐藏控件定时器
    
    photo_info_t photo_list[MAX_PHOTO_NUM];   // 图片列表
    uint32_t photo_count;       // 图片数量
    uint32_t current_index;     // 当前显示索引
    bool is_auto_playing;       // 是否自动播放
    bool is_controls_visible;   // 控件是否可见
    uint32_t auto_interval;     // 自动播放间隔（秒）
    bool is_loading;            // 是否正在加载
}album_ui_t;

extern album_ui_t album_ui_obj;

typedef struct
{
    lv_obj_t * main_bg;     //主容器
    lv_obj_t * home_btn;    //主页按钮
    lv_obj_t * setting_cont; //设置容器
    lv_obj_t * setting_title; //设置标题
    lv_obj_t * setting_items[5]; //设置选项
    lv_obj_t * para_set_btn;
    lv_obj_t * sys_para_btn;
    lv_timer_t * timer;     //定时器
}setting_ui_t;

extern setting_ui_t setting_ui_obj;

void start_ui_init(void);
void load_desktop_ui(void);
void desktop_ui_init(void);
void app_music_ui_init(void);
void app_video_ui_init(void);
void app_calendar_ui_init(void);
void app_device_ui_init(void);
void app_setting_ui_init(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif // GIF_UI_H
