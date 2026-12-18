#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include <sys/time.h>
#include "start_ui.h"

calendar_ui_t calendar_ui_obj;

calendar_ui_t *get_calendar_ui_obj(void)
{
    return &calendar_ui_obj;
}

static void ui_time_cb(lv_timer_t * timer)
{
    rt_kprintf("ui_time_cb\n");
}

static void app_user_event_cb(lv_event_t * e) 
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t * target = lv_event_get_target(e);
    calendar_ui_t * obj = get_calendar_ui_obj();
    if (code == LV_EVENT_CLICKED)
    {
        if(target == obj->home_btn)
        {
            lv_timer_del(obj->timer);
            load_desktop_ui();
        }
    }
    else if (code == LV_EVENT_VALUE_CHANGED)
    {
        if(target == obj->calendar)
        {
            lv_calendar_date_t date;
            if(lv_calendar_get_pressed_date(obj, &date)) 
            {
                rt_kprintf("Clicked date: %02d.%02d.%d", date.day, date.month, date.year);
            }
        }
    }
}

void app_calendar_ui_init(void)
{
    int i;
    rt_kprintf("app video create!\n");
    calendar_ui_t *obj = get_calendar_ui_obj();

    obj->main_bg = lv_obj_create(NULL);
    lv_obj_remove_style_all(obj->main_bg);
    lv_obj_set_style_bg_color(obj->main_bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj->main_bg, LV_OPA_COVER, 0);
    lv_obj_set_size(obj->main_bg, lv_pct(100),lv_pct(100));

    obj->calendar = lv_calendar_create(obj->main_bg);
    lv_obj_set_size(obj->calendar, 800, 600);
    lv_calendar_set_today_date(obj->calendar, 2024, 6, 15);
    lv_obj_set_style_text_font(obj->calendar, get_common_assets()->font_32, 0);
    lv_obj_align(obj->calendar, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(obj->calendar, app_user_event_cb, LV_EVENT_ALL, NULL);
    lv_calendar_set_today_date(obj->calendar, 2026, 02, 23);
    lv_calendar_set_showed_date(obj->calendar, 2026, 02);
    /*Highlight a few days*/
    static lv_calendar_date_t highlighted_days[3];       /*Only its pointer will be saved so should be static*/
    highlighted_days[0].year = 2026;
    highlighted_days[0].month = 02;
    highlighted_days[0].day = 6;
    highlighted_days[1].year = 2026;
    highlighted_days[1].month = 02;
    highlighted_days[1].day = 11;
    highlighted_days[2].year = 2026;
    highlighted_days[2].month = 02;
    highlighted_days[2].day = 22;
    lv_calendar_set_highlighted_dates(obj->calendar, highlighted_days, 3);
    //lv_calendar_header_dropdown_create(obj->calendar);
    lv_calendar_header_arrow_create(obj->calendar);

    obj->home_btn = lv_img_create(obj->main_bg);
    lv_img_set_src(obj->home_btn, SYS_IMG_PATH"return.png");
    lv_obj_align(obj->home_btn, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_add_flag(obj->home_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj->home_btn, app_user_event_cb, LV_EVENT_CLICKED, NULL);

    obj->timer = lv_timer_create(ui_time_cb, 200 , NULL);
}

