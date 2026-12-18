#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "start_ui.h"

LV_IMG_DECLARE(sym_down)

static void app_gallery_event_cb(lv_event_t * e);

album_ui_t album_ui_obj;

album_ui_t *get_album_ui_obj(void)
{
    return &album_ui_obj;
}

// 获取文件扩展名
static void get_file_extension(const char *path, char *ext, size_t ext_size)
{
    const char *dot = strrchr(path, '.');
    if (dot && dot != path) {
        strncpy(ext, dot + 1, ext_size - 1);
        ext[ext_size - 1] = '\0';
        // 转换为小写
        for (char *p = ext; *p; p++) {
            *p = tolower(*p);
        }
    } else {
        ext[0] = '\0';
    }
}

// 检查是否为支持的图片格式
static bool is_supported_image(const char *path)
{
    char ext[8];
    get_file_extension(path, ext, sizeof(ext));
    
    if (strcmp(ext, "jpg") == 0 || strcmp(ext, "jpeg") == 0 ||
        strcmp(ext, "png") == 0 || strcmp(ext, "bmp") == 0 ||
        strcmp(ext, "gif") == 0) {
        return true;
    }
    return false;
}

// 获取文件大小
static uint32_t get_file_size(const char *path)
{
    return 1024;
}

// 扫描照片文件夹（单次扫描，动态分配内存）
static uint32_t scan_photos(const char *path, photo_info_t *out_list)
{
    lv_fs_dir_t dir;
    lv_fs_res_t res;
    uint32_t count = 0;
    char entry_name[256];
    char full_path[256];
    
    // 打开目录
    res = lv_fs_dir_open(&dir, path);
    if (res != LV_FS_RES_OK) {
        rt_kprintf("Cannot open directory: %s\n", path);
        return 0;
    }
    
    rt_kprintf("Scanning photo directory: %s\n", path);
    
    // 单次遍历：读取并保存图片信息
    while (1) 
    {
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
        
        // 判断是否为图片文件
        if (is_supported_image(entry_name)) 
        {
            // 初始化当前图片信息
            photo_info_t *current = &out_list[count];
            memset(current, 0, sizeof(photo_info_t));

            current->size = get_file_size(full_path);
            
            // 保存完整路径
            lv_snprintf(current->path, sizeof(current->path), "%s", full_path);
            
            // 从文件名生成名称（去除扩展名）
            char *dot = strrchr(entry_name, '.');
            size_t name_len = (dot ? (size_t)(dot - entry_name) : strlen(entry_name));
            if (name_len >= sizeof(current->name)) {
                name_len = sizeof(current->name) - 1;
            }
            strncpy(current->name, entry_name, name_len);
            current->name[name_len] = '\0';
            
            // 获取扩展名
            get_file_extension(entry_name, current->ext, sizeof(current->ext));
            rt_kprintf("Added photo: %s\n", full_path);
            count++;
        }
    }
    
    lv_fs_dir_close(&dir);
    rt_kprintf("Scan completed: found %d photos in %s\n", count, path);
    return count;
}

// 显示指定索引的图片
static void display_photo(album_ui_t *obj, uint32_t index)
{
    if (index >= obj->photo_count) {
        return;
    }
    
    // 更新文件名显示
    rt_kprintf("Displaying photo [%d]: %s\n", index, obj->photo_list[index].path);
    rt_kprintf("Image source set to: %s\n", obj->photo_list[index].path);
    lv_label_set_text(obj->filename_label, obj->photo_list[index].name);
    lv_img_set_src(obj->image_display, obj->photo_list[index].path);
    
    obj->current_index = index;
}

// 下一张
static void next_photo(album_ui_t *obj)
{
    if (obj->photo_count == 0) return;
    
    uint32_t next = (obj->current_index + 1) % obj->photo_count;
    display_photo(obj, next);
}

// 上一张
static void prev_photo(album_ui_t *obj)
{
    if (obj->photo_count == 0) return;
    
    uint32_t prev = (obj->current_index == 0) ? obj->photo_count - 1 : obj->current_index - 1;
    display_photo(obj, prev);
}

// 切换控件可见性
static void toggle_controls(album_ui_t *obj)
{
    obj->is_controls_visible = !obj->is_controls_visible;
    
    lv_obj_t *controls[] = {
        obj->home_btn,
        obj->prev_btn,
        obj->next_btn,
        obj->filename_label,
        obj->detail_btn,
        obj->auto_play_btn,
        obj->interval_dropdown,
        obj->control_panel
    };
    
    for (int i = 0; i < sizeof(controls) / sizeof(lv_obj_t *); i++) {
        if (controls[i]) {
            if (obj->is_controls_visible) {
                lv_obj_clear_flag(controls[i], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(controls[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    
    // 如果控件可见，重置隐藏定时器
    if (obj->is_controls_visible) {
        if (obj->hide_timer) {
            lv_timer_reset(obj->hide_timer);
        }
    }
}

// 创建详情窗口
static void show_detail_window(album_ui_t *obj)
{
    if (obj->detail_window) {
        lv_obj_del(obj->detail_window);
        obj->detail_window = NULL;
        return;
    }
    
    photo_info_t *photo = &obj->photo_list[obj->current_index];
    
    // 创建窗口
    obj->detail_window = lv_win_create(lv_scr_act());
    lv_obj_set_style_text_font(obj->detail_window, get_common_assets()->font_24, 0);
    lv_win_add_title(obj->detail_window, "图片详情");
    lv_obj_set_size(obj->detail_window, 400, 350);
    lv_obj_align(obj->detail_window, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(obj->detail_window, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_border_width(obj->detail_window, 1, 0);
    lv_obj_set_style_border_color(obj->detail_window, lv_color_hex(0x444444), 0);
    
    // 添加关闭按钮
    lv_obj_t *close_btn = lv_win_add_button(obj->detail_window, 'X', 32);
    lv_obj_add_event_cb(close_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    
    // 内容容器
    lv_obj_t *content = lv_win_get_content(obj->detail_window);
    lv_obj_set_layout(content, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(content, 20, 0);
    lv_obj_set_style_pad_row(content, 10, 0);
    
    // 显示详细信息
    char info_text[512];
    snprintf(info_text, sizeof(info_text),
        "文件名: %s\n"
        "路径: %s\n"
        "大小: %.2f KB\n"
        "格式: %s\n"
        "尺寸: %d x %d",
        photo->name,
        photo->path,
        (float)photo->size / 1024.0,
        photo->ext,
        photo->img_dsc ? photo->img_dsc->header.w : 0,
        photo->img_dsc ? photo->img_dsc->header.h : 0
    );
    
    lv_obj_t *info_label = lv_label_create(content);
    lv_obj_set_style_text_font(info_label, get_common_assets()->font_24, 0);
    lv_obj_set_style_text_color(info_label, lv_color_black(), 0);
    lv_label_set_text(info_label, info_text);
}

// 自动播放定时器回调
static void auto_play_cb(lv_timer_t *timer)
{
    album_ui_t *obj = get_album_ui_obj();
    if (obj->is_auto_playing && obj->photo_count > 0) {
        next_photo(obj);
    }
}

// 隐藏控件定时器回调
static void hide_controls_cb(lv_timer_t *timer)
{
    album_ui_t *obj = get_album_ui_obj();
    if (obj->is_controls_visible) {
        toggle_controls(obj);
    }
}

// 加载完成回调
static void loading_complete(album_ui_t *obj)
{
    obj->is_loading = false;
    
    // 隐藏加载动画
    if (obj->loading_spinner) {
        lv_obj_add_flag(obj->loading_spinner, LV_OBJ_FLAG_HIDDEN);
    }
    if (obj->loading_label) {
        lv_obj_add_flag(obj->loading_label, LV_OBJ_FLAG_HIDDEN);
    }
    
    // 显示第一张图片
    if (obj->photo_count > 0) {
        display_photo(obj, 0);
    } else {
        lv_label_set_text(obj->filename_label, "没有找到图片");
    }
    
    // 启动隐藏定时器
    obj->hide_timer = lv_timer_create(hide_controls_cb, 5000, NULL);
}

// 事件回调
static void app_gallery_event_cb(lv_event_t * e) 
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    album_ui_t * obj = get_album_ui_obj();
    
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_get_parent(target) == obj->detail_window) {
            // 关闭详情窗口
            lv_obj_del(obj->detail_window);
            obj->detail_window = NULL;
        }
        else if (target == obj->home_btn) {
            // 清理资源
            if (obj->auto_timer) {
                lv_timer_del(obj->auto_timer);
                obj->auto_timer = NULL;
            }
            if (obj->hide_timer) {
                lv_timer_del(obj->hide_timer);
                obj->hide_timer = NULL;
            }
            load_desktop_ui();
        }
        else if (target == obj->prev_btn) {
            prev_photo(obj);
            // 重置隐藏定时器
            if (obj->hide_timer) {
                lv_timer_reset(obj->hide_timer);
            }
        }
        else if (target == obj->next_btn) {
            next_photo(obj);
            if (obj->hide_timer) {
                lv_timer_reset(obj->hide_timer);
            }
        }
        else if (target == obj->detail_btn) {
            show_detail_window(obj);
        }
        else if (target == obj->auto_play_btn) {
            obj->is_auto_playing = !obj->is_auto_playing;
            if (obj->is_auto_playing) {
                lv_label_set_text(lv_obj_get_child(obj->auto_play_btn, 0), "暂停");
                if (obj->auto_timer == NULL) {
                    obj->auto_timer = lv_timer_create(auto_play_cb, obj->auto_interval * 1000, NULL);
                }
            } else {
                lv_label_set_text(lv_obj_get_child(obj->auto_play_btn, 0), "播放");
                if (obj->auto_timer) {
                    lv_timer_del(obj->auto_timer);
                    obj->auto_timer = NULL;
                }
            }
        }
        else if (target == obj->image_display) {
            // 点击图片切换控件显示
            toggle_controls(obj);
        }
    }
}

// 下拉选择事件回调
static void dropdown_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *dropdown = lv_event_get_target(e);
    album_ui_t *obj = get_album_ui_obj();
    
    if (code == LV_EVENT_VALUE_CHANGED) {
        uint32_t selected = lv_dropdown_get_selected(dropdown);
        uint32_t intervals[] = {3, 5, 10, 15, 30};
        if (selected < sizeof(intervals) / sizeof(uint32_t)) {
            obj->auto_interval = intervals[selected];
            // 如果正在自动播放，重启定时器
            if (obj->is_auto_playing && obj->auto_timer) {
                lv_timer_del(obj->auto_timer);
                obj->auto_timer = lv_timer_create(auto_play_cb, obj->auto_interval * 1000, NULL);
            }
        }
    }
}

// 初始化相册UI
void app_gallery_ui_init(void)
{
    rt_kprintf("Album UI init!\n");
    album_ui_t *obj = get_album_ui_obj();
    
    // 重置对象
    memset(obj, 0, sizeof(album_ui_t));
    obj->is_loading = true;
    obj->is_controls_visible = true;
    obj->auto_interval = 5;
    
    // 创建主容器
    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100), lv_pct(100));
    
    // 图片显示区域（作为背景）
    obj->image_display = lv_img_create(obj->main_bg);
    lv_obj_set_size(obj->image_display, lv_pct(100), lv_pct(100));
    lv_obj_center(obj->image_display);
    lv_obj_add_flag(obj->image_display, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->image_display, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    
    // 加载缓冲圆环
    obj->loading_spinner = lv_spinner_create(obj->main_bg);
    lv_obj_set_size(obj->loading_spinner, LV_VER_RES / 5, LV_VER_RES / 5);
    lv_obj_center(obj->loading_spinner);
    lv_obj_set_style_arc_color(obj->loading_spinner, lv_color_hex(0x2196F3), 0);
    
    // 加载提示文字
    obj->loading_label = lv_label_create(obj->main_bg);
    lv_label_set_text(obj->loading_label, "正在加载图片...");
    lv_obj_set_style_text_font(obj->loading_label, get_common_assets()->font_24, 0);
    lv_obj_set_style_text_color(obj->loading_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(obj->loading_label, LV_ALIGN_CENTER, 0, 70);
    
    // 控制面板
    obj->control_panel = lv_obj_create(obj->main_bg);
    lv_obj_remove_style_all(obj->control_panel);
    lv_obj_set_size(obj->control_panel, lv_pct(100), lv_pct(30));
    lv_obj_align(obj->control_panel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(obj->control_panel, LV_OPA_TRANSP, 0);
    
    // 上一张按钮
    obj->prev_btn = lv_btn_create(obj->control_panel);
    lv_obj_set_size(obj->prev_btn, 120, 120);
    lv_obj_set_style_radius(obj->prev_btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(obj->prev_btn, lv_color_hex(0x333333), 0);
    lv_obj_align(obj->prev_btn, LV_ALIGN_LEFT_MID, 40, 0);
    lv_obj_add_flag(obj->prev_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->prev_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *prev_label = lv_label_create(obj->prev_btn);
    lv_label_set_text(prev_label, "上一张");
    lv_obj_center(prev_label);
    lv_obj_set_style_text_color(prev_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(prev_label, get_common_assets()->font_32, 0);
    
    // 下一张按钮
    obj->next_btn = lv_btn_create(obj->control_panel);
    lv_obj_set_size(obj->next_btn, 120, 120);
    lv_obj_set_style_radius(obj->next_btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(obj->next_btn, lv_color_hex(0x333333), 0);
    lv_obj_align(obj->next_btn, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_add_flag(obj->next_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->next_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *next_label = lv_label_create(obj->next_btn);
    lv_label_set_text(next_label, "下一张");
    lv_obj_center(next_label);
    lv_obj_set_style_text_color(next_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(next_label, get_common_assets()->font_32, 0);
    
    // 创建顶部控制栏
    lv_obj_t *top_panel = lv_obj_create(obj->main_bg);
    lv_obj_remove_style_all(top_panel);
    lv_obj_set_size(top_panel, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_align(top_panel, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_set_style_bg_opa(top_panel, LV_OPA_TRANSP, 0);
    lv_obj_set_layout(top_panel, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(top_panel, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top_panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(top_panel, 10, 0);
    lv_obj_set_style_pad_gap(top_panel, 10, 0);
    
    // 返回桌面按钮
    obj->home_btn = lv_img_create(top_panel);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    
    // 文件名（顶部居中）
    obj->filename_label = lv_label_create(top_panel);
    lv_label_set_text(obj->filename_label, "无图片");
    lv_obj_set_style_text_color(obj->filename_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(obj->filename_label, get_common_assets()->font_24, 0);
    lv_obj_set_flex_grow(obj->filename_label, 1);
    lv_obj_set_style_text_align(obj->filename_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // 详情按钮
    obj->detail_btn = lv_btn_create(top_panel);
    lv_obj_set_size(obj->detail_btn, 120, 52);
    lv_obj_set_style_bg_color(obj->detail_btn, lv_color_hex(0x2196F3), 0);
    lv_obj_add_flag(obj->detail_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->detail_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *detail_label = lv_label_create(obj->detail_btn);
    lv_label_set_text(detail_label, "详情");
    lv_obj_center(detail_label);
    lv_obj_set_style_text_color(detail_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(detail_label, get_common_assets()->font_24, 0);
    // 自动播放按钮
    obj->auto_play_btn = lv_btn_create(top_panel);
    lv_obj_set_size(obj->auto_play_btn, 120, 52);
    lv_obj_set_style_bg_color(obj->auto_play_btn, lv_color_hex(0x4CAF50), 0);
    lv_obj_add_flag(obj->auto_play_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->auto_play_btn, app_gallery_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *play_label = lv_label_create(obj->auto_play_btn);
    lv_label_set_text(play_label, "播放");
    lv_obj_center(play_label);
    lv_obj_set_style_text_color(play_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(play_label, get_common_assets()->font_24, 0);
    
    // 切换时间下拉选择
    obj->interval_dropdown = lv_dropdown_create(top_panel);
    lv_obj_set_style_text_font(obj->interval_dropdown, get_common_assets()->font_24, 0);
    lv_obj_set_style_text_color(obj->interval_dropdown, lv_color_black(), 0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(obj->interval_dropdown), get_common_assets()->font_24, 0);
    lv_obj_set_style_text_color(lv_dropdown_get_list(obj->interval_dropdown), lv_color_black(), 0);
    lv_dropdown_set_options(obj->interval_dropdown, "3秒\n5秒\n10秒\n15秒\n30秒");
    lv_dropdown_set_selected(obj->interval_dropdown, 1); // 默认5秒
    lv_dropdown_set_symbol(obj->interval_dropdown, SYS_IMG_PATH"sym_down.png");
    lv_obj_add_event_cb(obj->interval_dropdown, dropdown_event_cb, LV_EVENT_VALUE_CHANGED, NULL);
    
    // 保存顶部面板引用到control_panel以便统一隐藏
    obj->control_panel = top_panel;
    
    // 扫描照片
    obj->photo_count = scan_photos("L:/sdcard/photo", obj->photo_list);
    rt_kprintf("Found %d photos\n", obj->photo_count);
    // 加载完成
    loading_complete(obj);
}
