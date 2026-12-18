#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include "start_ui.h"

static const char *icon_path[]=
{
    SYS_IMG_PATH"desktop/icon/gallery.png",
    SYS_IMG_PATH"desktop/icon/clock.png",
    SYS_IMG_PATH"desktop/icon/music.png",
    SYS_IMG_PATH"desktop/icon/video.png",
    SYS_IMG_PATH"desktop/icon/setting.png",
    SYS_IMG_PATH"desktop/icon/device.png",
    SYS_IMG_PATH"desktop/icon/user.png",
};

static const char *icon_name[]=
{
    "相册",
    "时钟",
    "音乐",
    "视频",
    "设置",
    "设备",
    "自定义",
};

desktop_ui desktop_ui_obj;

static desktop_ui *get_ui_obj(void)
{
    return &desktop_ui_obj;
}

void desktop_dispaly_dir_set(lv_dir_t dir)
{
    lv_disp_set_rotation(lv_scr_act(), dir);
    if(desktop_ui_obj.main_bg != NULL)
    {
        if(LV_HOR_RES > LV_VER_RES)
        {
            lv_img_set_src(desktop_ui_obj.main_bg, SYS_IMG_PATH"desktop/bg_hor.jpg");
        }
        else
        {
            lv_img_set_src(desktop_ui_obj.main_bg, SYS_IMG_PATH"desktop/bg_ver.jpg");
        }
    }
}

static void color_changer_anim_cb(void * var, int32_t v)
{
    lv_obj_t * obj = var;
    int32_t max_w = lv_obj_get_width(lv_obj_get_parent(obj)) - LV_DPX(20);
    int32_t w;

    w = lv_map(v, 0, 256, LV_DPX(60), max_w);
    lv_obj_set_width(obj, w);
    lv_obj_align(obj, LV_ALIGN_BOTTOM_RIGHT, - LV_DPX(10),  - LV_DPX(10));
    
    if(v > LV_OPA_COVER) v = LV_OPA_COVER;

    uint32_t i;
    for(i = 0; i < lv_obj_get_child_count(obj); i++) {
        lv_obj_set_style_opa(lv_obj_get_child(obj, i), v, 0);
    }
}

static void color_event_cb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * obj = lv_event_get_target(e);

    if(code == LV_EVENT_FOCUSED) {
        lv_obj_t * color_cont = lv_obj_get_parent(obj);
        if(lv_obj_get_width(color_cont) < LV_HOR_RES / 2) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, color_cont);
            lv_anim_set_exec_cb(&a, color_changer_anim_cb);
            lv_anim_set_values(&a, 0, 256);
            lv_anim_set_duration(&a, 200);
            lv_anim_start(&a);
        }
    }
    else if(code == LV_EVENT_CLICKED) {
        lv_palette_t * palette_primary = lv_event_get_user_data(e);
        lv_palette_t palette_secondary = (*palette_primary) + 3; /*Use another palette as secondary*/
        if(palette_secondary >= _LV_PALETTE_LAST) palette_secondary = 0;
#if LV_USE_THEME_DEFAULT
        lv_theme_default_init(NULL, lv_palette_main(*palette_primary), lv_palette_main(palette_secondary),
                              LV_THEME_DEFAULT_DARK, LV_FONT_DEFAULT);
#endif
        lv_color_t color = lv_palette_main(*palette_primary);
    }
}

static void color_changer_event_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t * color_cont = lv_event_get_user_data(e);
        if(lv_obj_get_width(color_cont) < LV_HOR_RES / 2) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, color_cont);
            lv_anim_set_exec_cb(&a, color_changer_anim_cb);
            lv_anim_set_values(&a, 0, 256);
            lv_anim_set_duration(&a, 200);
            lv_anim_start(&a);
        }
        else {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, color_cont);
            lv_anim_set_exec_cb(&a, color_changer_anim_cb);
            lv_anim_set_values(&a, 256, 0);
            lv_anim_set_duration(&a, 200);
            lv_anim_start(&a);
        }
    }
}

static lv_obj_t * color_changer_create(lv_obj_t * parent)
{
    static lv_palette_t palette[] = {
        LV_PALETTE_BLUE, LV_PALETTE_GREEN, LV_PALETTE_BLUE_GREY,  LV_PALETTE_ORANGE,
        LV_PALETTE_RED, LV_PALETTE_PURPLE, LV_PALETTE_TEAL, _LV_PALETTE_LAST
    };

    lv_obj_t * color_cont = lv_obj_create(parent);
    lv_obj_remove_style_all(color_cont);
    lv_obj_set_flex_flow(color_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(color_cont, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(color_cont, LV_OBJ_FLAG_FLOATING);

    lv_obj_set_style_bg_color(color_cont, lv_color_white(), 0);
    lv_obj_set_style_pad_right(color_cont, LV_DPX(55), 0);
    lv_obj_set_style_bg_opa(color_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(color_cont, LV_RADIUS_CIRCLE, 0);

    lv_obj_set_size(color_cont, LV_DPX(60), LV_DPX(60));

    lv_obj_align(color_cont, LV_ALIGN_BOTTOM_RIGHT, - LV_DPX(10),  - LV_DPX(10));

    uint32_t i;
    for(i = 0; palette[i] != _LV_PALETTE_LAST; i++) {
        lv_obj_t * c = lv_button_create(color_cont);
        lv_obj_set_style_bg_color(c, lv_palette_main(palette[i]), 0);
        lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_opa(c, LV_OPA_TRANSP, 0);
        lv_obj_set_size(c, 20, 20);
        lv_obj_add_event_cb(c, color_event_cb, LV_EVENT_ALL, &palette[i]);
        lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    }

    lv_obj_t * btn = lv_button_create(parent);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(btn, lv_color_white(), LV_STATE_CHECKED);
    lv_obj_set_style_pad_all(btn, 10, 0);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_event_cb(btn, color_changer_event_cb, LV_EVENT_ALL, color_cont);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_bg_image_src(btn, LV_SYMBOL_TINT, 0);

    lv_obj_set_size(btn, LV_DPX(50), LV_DPX(50));
    lv_obj_align(btn, LV_ALIGN_BOTTOM_RIGHT, -LV_DPX(15), -LV_DPX(15));

    return btn;
}

static void desktop_event_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * tar = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) 
    {
        if(tar == get_ui_obj()->icon_bg[0])
        {
            app_gallery_ui_init();
            lv_screen_load_anim(album_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
        else if(tar == get_ui_obj()->icon_bg[1])
        {
            app_calendar_ui_init();
            lv_screen_load_anim(calendar_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
        else if(tar == get_ui_obj()->icon_bg[2])
        {
            app_music_ui_init();
            lv_screen_load_anim(app_music_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
        else if(tar == get_ui_obj()->icon_bg[3])
        {
            app_video_ui_init();
            lv_screen_load_anim(app_video_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
        else if(tar == get_ui_obj()->icon_bg[4])
        {
            app_setting_ui_init();
            lv_screen_load_anim(setting_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
        else if(tar == get_ui_obj()->icon_bg[5])
        {
            app_device_ui_init();
            lv_screen_load_anim(device_info_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
    }
}

void desktop_ui_init(void)
{
    int i;
    desktop_ui_obj.main_bg = lv_img_create(NULL);
    if(LV_HOR_RES > LV_VER_RES)
    {
        lv_img_set_src(desktop_ui_obj.main_bg, SYS_IMG_PATH"desktop/bg_hor1.jpg");
    }
    else
    {
        lv_img_set_src(desktop_ui_obj.main_bg, SYS_IMG_PATH"desktop/bg_ver.jpg");
    }
    lv_obj_set_size(desktop_ui_obj.main_bg, LV_HOR_RES, LV_VER_RES);
    lv_obj_center(desktop_ui_obj.main_bg);
    lv_obj_clear_flag(desktop_ui_obj.main_bg, LV_OBJ_FLAG_SCROLLABLE);

    // 使用Flex布局实现自动换行的网格效果
    desktop_ui_obj.cont = lv_obj_create(desktop_ui_obj.main_bg);
    lv_obj_clear_flag(desktop_ui_obj.cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_align(desktop_ui_obj.cont, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_size(desktop_ui_obj.cont, LV_HOR_RES, LV_VER_RES * 0.9);
    lv_obj_set_style_border_width(desktop_ui_obj.cont, 0, 0);
    lv_obj_set_style_bg_opa(desktop_ui_obj.cont, LV_OPA_0, 0);
    lv_obj_set_style_pad_all(desktop_ui_obj.cont, 20, 0);  // 内边距
    lv_obj_set_style_pad_row(desktop_ui_obj.cont, 20, 0);  // 行间距
    lv_obj_set_style_pad_column(desktop_ui_obj.cont, 20, 0); // 列间距

    // Flex布局：水平排列，自动换行，居中对齐
    lv_obj_set_flex_flow(desktop_ui_obj.cont, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(desktop_ui_obj.cont, 
                        LV_FLEX_ALIGN_SPACE_AROUND,     // 主轴：居中
                        LV_FLEX_ALIGN_START,            // 交叉轴：顶部对齐
                        LV_FLEX_ALIGN_CENTER);          // 留白：居中

    // 创建图标（固定尺寸）
    #define ICON_SIZE 300  // 统一图标尺寸

    for(i = 0; i < 6; i++) {
        // 创建按钮容器
        desktop_ui_obj.icon_bg[i] = lv_btn_create(desktop_ui_obj.cont);
        lv_obj_set_size(desktop_ui_obj.icon_bg[i], ICON_SIZE, ICON_SIZE);
        lv_obj_set_style_bg_color(desktop_ui_obj.icon_bg[i], lv_color_hex(0xE6E6FA), 0);
        lv_obj_set_style_bg_opa(desktop_ui_obj.icon_bg[i], LV_OPA_80, 0);
        lv_obj_set_style_radius(desktop_ui_obj.icon_bg[i], 16, 0);
        lv_obj_set_style_border_width(desktop_ui_obj.icon_bg[i], 0, 0);
        lv_obj_set_style_shadow_width(desktop_ui_obj.icon_bg[i], 5, 0);
        
        // 创建图标（图片）
        desktop_ui_obj.icon_img[i] = lv_img_create(desktop_ui_obj.icon_bg[i]);
        lv_img_set_src(desktop_ui_obj.icon_img[i], icon_path[i]);
        lv_obj_align(desktop_ui_obj.icon_img[i], LV_ALIGN_TOP_MID, 0, 15);
        
        // 创建标签
        desktop_ui_obj.icon_name[i] = lv_label_create(desktop_ui_obj.icon_bg[i]);
        lv_label_set_text(desktop_ui_obj.icon_name[i], icon_name[i]);
        lv_obj_set_style_text_color(desktop_ui_obj.icon_name[i], lv_color_black(), 0);
        lv_obj_set_style_text_font(desktop_ui_obj.icon_name[i], get_common_assets()->font_32, 0);
        lv_obj_align(desktop_ui_obj.icon_name[i], LV_ALIGN_BOTTOM_MID, 0, -15);

        lv_obj_add_event_cb(desktop_ui_obj.icon_bg[i], desktop_event_cb, LV_EVENT_ALL, NULL);
    }

    //desktop_ui_obj.flo_btn = color_changer_create(desktop_ui_obj.main_bg);

    //app_music_ui_init();
    //app_video_ui_init();
}
