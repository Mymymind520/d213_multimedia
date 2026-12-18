#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "start_ui.h"
#include <rtthread.h>

device_info_ui_t device_info_ui_obj;

device_info_ui_t *get_device_info_ui_obj(void)
{
    return &device_info_ui_obj;
}

// 创建设备信息标签
static lv_obj_t* create_info_item(lv_obj_t *parent, const char *icon, 
                                   const char *label, const char *value)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_remove_style_all(cont);
    lv_obj_set_size(cont, lv_pct(100), 60);
    lv_obj_set_style_bg_color(cont, lv_color_hex(0x2A2A2A), 0);
    lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(cont, 8, 0);
    lv_obj_set_style_border_width(cont, 1, 0);
    lv_obj_set_style_border_color(cont, lv_color_hex(0x444444), 0);
    lv_obj_set_style_pad_all(cont, 10, 0);
    lv_obj_set_layout(cont, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // 图标
    lv_obj_t *icon_label = lv_label_create(cont);
    lv_label_set_text(icon_label, icon);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(0x4CAF50), 0);
    lv_obj_set_style_text_font(icon_label, get_common_assets()->font_24, 0);
    lv_obj_set_width(icon_label, 40);
    lv_obj_set_style_text_align(icon_label, LV_TEXT_ALIGN_CENTER, 0);
    
    // 标签文字
    lv_obj_t *label_obj = lv_label_create(cont);
    lv_label_set_text(label_obj, label);
    lv_obj_set_style_text_color(label_obj, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(label_obj, get_common_assets()->font_24, 0);
    lv_obj_set_width(label_obj, 120);
    
    // 值文字（动态变化）
    lv_obj_t *value_obj = lv_label_create(cont);
    lv_label_set_text(value_obj, value);
    lv_obj_set_style_text_color(value_obj, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(value_obj, get_common_assets()->font_24, 0);
    lv_obj_set_flex_grow(value_obj, 1);
    lv_obj_set_style_text_align(value_obj, LV_TEXT_ALIGN_RIGHT, 0);
    
    return cont;
}

// 创建分组标题
static lv_obj_t* create_section_title(lv_obj_t *parent, const char *title)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, title);
    lv_obj_set_style_text_color(label, lv_color_hex(0x4CAF50), 0);
    lv_obj_set_style_text_font(label, get_common_assets()->font_32, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_pad_top(label, 10, 0);
    lv_obj_set_style_pad_bottom(label, 5, 0);
    return label;
}

// 获取设备信息字符串
static const char* get_device_info(const char *key)
{
    static char buffer[64];
    
    if (strcmp(key, "screen") == 0) {
        return "10.1 inch MIPI 4line 1280x800";
    }
    else if (strcmp(key, "speaker") == 0) {
        return "315W Stereo";
    }
    else if (strcmp(key, "power") == 0) {
        return "DC 18-51V";
    }
    else if (strcmp(key, "mcu") == 0) {
        return "D213ECV @600MHz";
    }
    else if (strcmp(key, "memory") == 0) {
        return "128MB DDR + 128MB NAND";
    }
    else if (strcmp(key, "codec") == 0) {
        return "ES8388";
    }
    else if (strcmp(key, "storage") == 0) {
        return "16GB SD Card";
    }
    else if (strcmp(key, "hw_version") == 0) {
        return "V1.0";
    }
    else if (strcmp(key, "sw_version") == 0) {
        return "V1.0";
    }
    else if (strcmp(key, "author") == 0) {
        return "崔旭东";
    }
    else if (strcmp(key, "bilibili") == 0) {
        return "@mymymind";
    }
    return "N/A";
}

// 获取系统运行时间
static char* get_uptime(void)
{
    static char uptime_str[64];
    rt_tick_t tick = aic_get_time_ms(); // 获取系统运行的tick数
    rt_uint32_t seconds = tick / 1000;
    rt_uint32_t days = seconds / (24 * 3600);
    rt_uint32_t hours = (seconds % (24 * 3600)) / 3600;
    rt_uint32_t minutes = (seconds % 3600) / 60;
    
    if (days > 0) {
        rt_snprintf(uptime_str, sizeof(uptime_str), "%d天%02d:%02d", days, hours, minutes);
    } else {
        rt_snprintf(uptime_str, sizeof(uptime_str), "%02d:%02d:%02d", 
                   hours, minutes, seconds % 60);
    }
    return uptime_str;
}

// 获取CPU使用率（示例实现）
static char* get_cpu_usage(void)
{
    static char cpu_str[16];
    // 实际项目中需要读取/proc/stat或使用RT-Thread的CPU统计功能
    static int counter = 2;
    rt_snprintf(cpu_str, sizeof(cpu_str), "%d%%", counter);
    return cpu_str;
}

// 获取内存使用情况
static char* get_memory_info(void)
{
    static char mem_str[32];
    // 实际项目中需要读取系统内存信息，这里仅为示例
    rt_snprintf(mem_str, sizeof(mem_str), "0.2MB/64MB");
    return mem_str;
}

// 定时器回调 - 更新动态信息
static void ui_time_cb(lv_timer_t * timer)
{
    device_info_ui_t *obj = get_device_info_ui_obj();
    // 更新运行时间
    get_uptime();
    // 更新CPU使用率
    get_cpu_usage();
    // 更新内存使用情况
    get_memory_info();

    // 找出运行时间在子控件中的位置
    if (obj->info_panel) {
        int child_count = lv_obj_get_child_cnt(obj->info_panel);
        // 遍历所有子控件，查找运行时间项
        for (int i = 0; i < child_count; i++) {
            lv_obj_t *child = lv_obj_get_child(obj->info_panel, i);
            if (child) {
                // 获取子控件的子控件（内容标签）
                int sub_child_count = lv_obj_get_child_cnt(child);
                for (int j = 0; j < sub_child_count; j++) {
                    lv_obj_t *sub_child = lv_obj_get_child(child, j);
                    if (sub_child) {
                        const char *text = lv_label_get_text(sub_child);
                        if (text && strstr(text, "运行时间")) {
                            // 找到了运行时间的标签，i == 11
                            // 第3个子控件是值标签（索引2）
                            lv_obj_t *value_label = lv_obj_get_child(child, 2);
                            if (value_label) {
                                lv_label_set_text(value_label, get_uptime());
                            }
                            break;
                        }
                    }
                }
            }
        }
    }
}

// 事件回调
static void app_user_event_cb(lv_event_t * e) 
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    device_info_ui_t * obj = get_device_info_ui_obj();
    
    if (code == LV_EVENT_CLICKED) {
        if (target == obj->home_btn) {
            lv_timer_del(obj->timer); // 删除定时器
            load_desktop_ui();
        }
    }
}

// 初始化设备信息UI
void app_device_ui_init(void)
{
    rt_kprintf("Device Info UI init!\n");
    device_info_ui_t *obj = get_device_info_ui_obj();
    
    // 创建主容器 - 全屏
    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100), lv_pct(100));
    
    // 返回按钮
    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_user_event_cb, LV_EVENT_CLICKED, NULL);
    
    // 标题
    obj->title_label = lv_label_create(obj->main_bg);
    lv_label_set_text(obj->title_label, "设备信息");
    lv_obj_set_style_text_color(obj->title_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(obj->title_label, get_common_assets()->font_32, 0);
    lv_obj_align(obj->title_label, LV_ALIGN_TOP_MID, 0, 42);
    
    // 创建信息面板（可滚动）
    obj->info_panel = lv_obj_create(obj->main_bg);
    lv_obj_remove_style_all(obj->info_panel);
    lv_obj_set_size(obj->info_panel, lv_pct(90), lv_pct(75));
    lv_obj_align(obj->info_panel, LV_ALIGN_CENTER, 0, 30);
    lv_obj_set_style_bg_color(obj->info_panel, lv_color_hex(0x1E1E1E), 0);
    lv_obj_set_style_bg_opa(obj->info_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj->info_panel, 15, 0);
    lv_obj_set_style_border_width(obj->info_panel, 2, 0);
    lv_obj_set_style_border_color(obj->info_panel, lv_color_hex(0x333333), 0);
    lv_obj_set_style_pad_all(obj->info_panel, 20, 0);
    
    // 使面板可滚动
    lv_obj_add_flag(obj->info_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(obj->info_panel, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_layout(obj->info_panel, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(obj->info_panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(obj->info_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, 
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(obj->info_panel, 5, 0);
    
    // ===== 硬件信息 =====
    create_section_title(obj->info_panel, "硬件配置");
    
    create_info_item(obj->info_panel, " ", "屏幕", 
                    get_device_info("screen"));
    create_info_item(obj->info_panel, " ", "喇叭", 
                    get_device_info("speaker"));
    create_info_item(obj->info_panel, " ", "电源", 
                    get_device_info("power"));
    create_info_item(obj->info_panel, " ", "主控", 
                    get_device_info("mcu"));
    create_info_item(obj->info_panel, " ", "内存", 
                    get_device_info("memory"));
    create_info_item(obj->info_panel, " ", "Codec", 
                    get_device_info("codec"));
    create_info_item(obj->info_panel, " ", "存储卡", 
                    get_device_info("storage"));
    
    // ===== 软件信息 =====
    create_section_title(obj->info_panel, "软件信息");
    
    create_info_item(obj->info_panel, " ", "硬件版本", 
                    get_device_info("hw_version"));
    create_info_item(obj->info_panel, " ", "软件版本", 
                    get_device_info("sw_version"));
    create_info_item(obj->info_panel, " ", "运行时间", 
                    get_uptime());
    create_info_item(obj->info_panel, " ", "CPU使用率", 
                    get_cpu_usage());
    create_info_item(obj->info_panel, " ", "内存使用", 
                    get_memory_info());
    
    // ===== 开发者信息 =====
    create_section_title(obj->info_panel, "开发者");
    
    create_info_item(obj->info_panel, " ", "作者", 
                    get_device_info("author"));
    create_info_item(obj->info_panel, " ", "B站", 
                    get_device_info("bilibili"));
    
    // 创建底部装饰线
    lv_obj_t *footer = lv_label_create(obj->info_panel);
    lv_label_set_text(footer, "_____________________________________________________________");
    lv_obj_set_style_text_color(footer, lv_color_hex(0x333333), 0);
    lv_obj_set_style_text_align(footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(footer, lv_pct(100));
    lv_obj_set_style_pad_top(footer, 10, 0);
    
    // 版权信息
    lv_obj_t *copyright = lv_label_create(obj->info_panel);
    lv_label_set_text(copyright, "@ 2026 MyMyMind All Rights Reserved");
    lv_obj_set_style_text_color(copyright, lv_color_hex(0x555555), 0);
    lv_obj_set_style_text_font(copyright, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_align(copyright, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(copyright, lv_pct(100));
    lv_obj_set_style_pad_top(copyright, 5, 0);
    lv_obj_set_style_pad_bottom(copyright, 10, 0);
    
    // 创建定时器（每秒更新）
    obj->timer = lv_timer_create(ui_time_cb, 300, NULL);
}