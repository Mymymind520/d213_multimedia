#include "panel_com.h"
#include "panel_dsi.h"

#define RESET_PIN  "PD.8"   //衡山派\昆仑派PD.8 手机PA.5

static struct gpio_desc reset_gpio;

static void panel_gpio_init(void)
{
    pr_info("panel hx8379a hard rst...\n");
    panel_get_gpio(&reset_gpio, RESET_PIN);

    panel_gpio_set_value(&reset_gpio, 1);
    aic_delay_ms(1);
    panel_gpio_set_value(&reset_gpio, 0);
    aic_delay_ms(20);
    panel_gpio_set_value(&reset_gpio, 1);
    aic_delay_ms(120);
    pr_info("panel hx8379a hard rst ok...\n");

    //触摸背光
    panel_get_gpio(&reset_gpio, "PD.10");
    panel_gpio_set_value(&reset_gpio, 1);
}

static int panel_enable(struct aic_panel *panel)
{
    int ret;
    panel_gpio_init();
    // pr_info("panel hx8379a init...\n");
    panel_di_enable(panel, 0);
    panel_dsi_send_perpare(panel);
    pr_info("panel hx8379a init regs...\n");
#if 1
	panel_dsi_dcs_send_seq(panel, 0xB9, 0xFF, 0x83, 0x79);
	panel_dsi_dcs_send_seq(panel, 0xBA, 0x51, 0x93);
	panel_dsi_dcs_send_seq(panel, 0xB1, 0X00,0X50,0X24,0XEA,0X90,0X08,0X11,0X10,0XF0,0X24,0X2C,0XBF,0X3F,0X42,0X0B,0X4A,0XF1,0X00,0XE6);
	panel_dsi_dcs_send_seq(panel, 0xB2, 0X00,0X00,0XFE,0X0C,0X0A,0X19,0X22,0X00,0XFF,0X0C,0X0A,0X19,0X20);
	panel_dsi_dcs_send_seq(panel, 0xB4, 0X80,0X08,0X00,0X32,0X10,0X04,0X32,0X13,0X70,0X32,0X10,0X08,0X37,0X01,0X28,0X06,0X37,0X00,0X30,0X06,0X38,0X38,0X06,0X00,0X40,0X08,0X28,0X08,0X30,0X30,0X04);
	panel_dsi_dcs_send_seq(panel, 0xCC, 0x02);
	panel_dsi_dcs_send_seq(panel, 0xD5, 0X00,0X00,0X0A,0X00,0X01,0X00,0X00,0X03,0X00,0X99,0X88,0XAA,0XBB,0X23,0X01,0X67,0X45,0X01,0X23,0X88,0X88,0X88,0X88,0X88,0X88,0X88,0X99,0XBB,0XAA,0X32,0X54,0X76,0X10,0X32,0X10,0X88,0X88,0X88,0X88,0X88,0X88,0X3C,0X01,0X00,0X00,0X00,0X00);
	panel_dsi_dcs_send_seq(panel, 0xE0, 0X79,0X05,0X0D,0X0E,0X22,0X22,0X39,0X17,0X36,0X08,0X0B,0X0E,0X11,0X14,0X13,0X13,0X11,0X16,0X04,0X0D,0X0E,0X22,0X22,0X39,0X17,0X36,0X08,0X0B,0X0E,0X11,0X14,0X13,0X13,0X11,0X16);
	panel_dsi_dcs_send_seq(panel, 0xB6, 0X00,0X94,0X00,0X95);
#endif
    //退出睡眠和打开显示通用
    // panel_dsi_dcs_send_seq(panel, 0x11);
    // panel_dsi_dcs_send_seq(panel, 0x29);

    ret = panel_dsi_dcs_exit_sleep_mode(panel);
    if (ret < 0) {
        pr_err("Failed to exit sleep mode: %d\n", ret);
        return ret;
    }
    aic_delay_ms(120);

    ret = panel_dsi_dcs_set_display_on(panel);
    if (ret < 0) {
        pr_err("Failed to set display on: %d\n", ret);
        return ret;
    }
    aic_delay_ms(120);

    panel_dsi_setup_realmode(panel);
    panel_de_timing_enable(panel, 0);
    panel_backlight_enable(panel, 0);

    return 0;
}

static struct aic_panel_funcs panel_funcs = {
    .disable = panel_default_disable,
    .unprepare = panel_default_unprepare,
    .prepare = panel_default_prepare,
    .enable = panel_enable,
    .register_callback = panel_register_callback,
};

static struct display_timing hx8379a_timing = {
    .pixelclock = 32000000,
    .hactive = 480,
    .hfront_porch = 50,
    .hback_porch = 52,
    .hsync_len = 30,
    .vactive = 854,
    .vfront_porch = 2,
    .vback_porch = 5,
    .vsync_len = 5,
};

struct panel_dsi dsi = {
    .mode = DSI_MOD_VID_PULSE,
    .format = DSI_FMT_RGB888,
    .lane_num = 2,
};

struct aic_panel dsi_hx8379a = {
    .name = "panel-hx8379a",
    .timings = &hx8379a_timing,
    .funcs = &panel_funcs,
    .dsi = &dsi,
    .connector_type = AIC_MIPI_COM,
};

//test cmd
//aplay sound0 /sdcard/13.wav
//m 0x18a00004 1
//m 0x18a00008 1
//test_dvp -f nv16 -c 200
//riscv64-unknown-elf-addr2line -e d13x.elf -afp 0x401974dc
