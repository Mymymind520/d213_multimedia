#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "start_ui.h"

setting_ui_t setting_ui_obj;

setting_ui_t *get_setting_ui_obj(void)
{
    return &setting_ui_obj;
}

static void ui_time_cb(lv_timer_t * timer)
{
    rt_kprintf("ui_time_cb\n");
}

static void app_setting_event_cb(lv_event_t * e) 
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    setting_ui_t * obj = get_setting_ui_obj();
    if (code == LV_EVENT_CLICKED)
    {
        if(target == obj->home_btn)
        {
            lv_timer_del(obj->timer); // 删除定时器
            load_desktop_ui();
        }
        else if(target == obj->para_set_btn)
        {
            dropdown_setting_on();
        }
        else if(target == obj->sys_para_btn)
        {
            lv_timer_del(obj->timer);
            app_device_ui_init();
            lv_screen_load_anim(device_info_ui_obj.main_bg, LV_SCR_LOAD_ANIM_OVER_RIGHT, 200, 30, true);
        }
    }
}

void app_setting_ui_init(void)
{
    int i;
    rt_kprintf("app setting create!\n");
    setting_ui_t *obj = get_setting_ui_obj();

    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100),lv_pct(100));

    obj->setting_cont = lv_obj_create(obj->main_bg);
    lv_obj_set_size(obj->setting_cont, lv_pct(80), lv_pct(80));
    lv_obj_center(obj->setting_cont);

    obj->setting_title = lv_label_create(obj->setting_cont);
    lv_obj_set_style_text_font(obj->setting_title, get_common_assets()->font_32, 0);
    lv_label_set_text(obj->setting_title, "设置");
    lv_obj_align(obj->setting_title, LV_ALIGN_TOP_MID, 0, 0);

    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_setting_event_cb, LV_EVENT_CLICKED, NULL);

    obj->para_set_btn = lv_btn_create(obj->setting_cont);
    lv_obj_set_size(obj->para_set_btn, lv_pct(30), lv_pct(15));
    lv_obj_align(obj->para_set_btn, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_add_event_cb(obj->para_set_btn, app_setting_event_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t * label = lv_label_create(obj->para_set_btn);
    lv_obj_set_style_text_font(label, get_common_assets()->font_32, 0);
    lv_label_set_text(label, "系统设置");
    lv_obj_center(label);

    obj->sys_para_btn = lv_btn_create(obj->setting_cont);
    lv_obj_set_size(obj->sys_para_btn, lv_pct(30), lv_pct(15));
    lv_obj_align(obj->sys_para_btn, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_add_event_cb(obj->sys_para_btn, app_setting_event_cb, LV_EVENT_CLICKED, NULL);

    label = lv_label_create(obj->sys_para_btn);
    lv_obj_set_style_text_font(label, get_common_assets()->font_32, 0);
    lv_label_set_text(label, "系统参数");
    lv_obj_center(label);

    obj->timer = lv_timer_create(ui_time_cb, 200 , NULL);
}

