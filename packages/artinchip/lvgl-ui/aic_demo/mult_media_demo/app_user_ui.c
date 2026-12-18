#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "start_ui.h"

typedef struct
{
    lv_obj_t * main_bg;     //主容器
    lv_obj_t * home_btn;    //主页按钮
    lv_timer_t * timer;     //定时器
}user_ui_t;

user_ui_t user_ui_obj;

user_ui_t *get_user_ui_obj(void)
{
    return &user_ui_obj;
}

static void ui_time_cb(lv_timer_t * timer)
{
    rt_kprintf("ui_time_cb\n");
}

static void app_user_event_cb(lv_event_t * e) 
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    user_ui_t * obj = get_user_ui_obj();
    if (code == LV_EVENT_CLICKED)
    {
        if(target == obj->home_btn)
        {
            lv_timer_del(obj->timer); // 删除定时器
            load_desktop_ui();
        }
    }
}

void app_user_ui_init(void)
{
    int i;
    rt_kprintf("app user create!\n");
    user_ui_t *obj = get_user_ui_obj();

    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100),lv_pct(100));

    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_user_event_cb, LV_EVENT_CLICKED, NULL);

    obj->timer = lv_timer_create(ui_time_cb, 200 , NULL);
}

