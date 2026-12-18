/*
 * Copyright (C) 2022-2024 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors:  Ning Fang <ning.fang@artinchip.com>
 */

//恒山派WIFI遥控小车

#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "lvgl.h"
#include "gif_ui.h"

#include <rtdevice.h>
#include <rtthread.h>
#include <aic_core.h>
#include <aic_drv.h>
#include <string.h>
#include <aic_osal.h>

/* 直接加载并返回图片数组的函数（供其他模块调用）*/
int load_image_to_array(const char *file_path, unsigned char **array, unsigned int *size)
{
    FILE *fp;
    uint32_t file_len;
    size_t read_len;
    unsigned char *temp_array;
    
    if (file_path == NULL || array == NULL || size == NULL) {
        return -1;
    }
    
    // 打开文件
    fp = fopen(file_path, "rb");
    if (fp == NULL) {
        rt_kprintf("Error: Cannot open file %s\n", file_path);
        return -1;
    }
    
    // 获取文件大小
    fseek(fp, 0, SEEK_END);
    file_len = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    if (file_len == 0) {
        rt_kprintf("Error: File is empty\n");
        fclose(fp);
        return -1;
    }
    
    // 分配内存
    temp_array = aicos_malloc_align(0, file_len, CACHE_LINE_SIZE);
    if (temp_array == NULL) {
        rt_kprintf("Error: Memory allocation failed\n");
        fclose(fp);
        return -1;
    }
    
    // 读取文件
    read_len = fread(temp_array, 1, file_len, fp);
    if (read_len != file_len) {
        rt_kprintf("Error: Read failed\n");
        aicos_free_align(0, temp_array);
        fclose(fp);
        return -1;
    }
    
    *array = temp_array;
    *size = file_len;
    
    fclose(fp);
    return 0;
}

#include <wifi/wifi_conf.h>
#include <wifi/wifi_util.h>
#include <wifi/wifi_ind.h>

//lv_msh_exec("test_dvp -c 0", rt_strlen("test_dvp -c 0"));
static int lv_msh_exec(char *command, int length)
{
    char cmd[256] = {0};
    strncpy(cmd, command, sizeof(cmd) - 1);
    return msh_exec(cmd, strlen(cmd));
}

const char * wifi_cmd_list[] = {
    "wlan wifi_on",
    "wlan wifi_scan",
    "wlan wifi_connect @PHICOMM_C9 1234567890",
    "dhcpc WL0 start",
    "ifconfig",
    "ping 10.10.10.101",
};

#include "rtconfig.h"

#ifdef KERNEL_RTTHREAD
#include <rtthread.h>
#endif

#include <stdio.h>
#include "sys/socket.h"
#include "aic_osal.h"

#define SERVER_PORT    8080

#define SOCK_RCV_BUF_SZ     4096
static u8_t sock_rcv_buf[SOCK_RCV_BUF_SZ] = "Aicinchip!\n";

static int socket_startup()
{
    int ret_val = -1;
    int listen_fd = -1;
    struct sockaddr_in srv_sockaddr;

    memset(&srv_sockaddr, 0, sizeof(struct sockaddr_in));

    ret_val = socket(AF_INET, SOCK_STREAM, 0);
    if (ret_val < 0)
    {
        printf("Socket alloc error\n");
        return -1;
    }
    listen_fd = ret_val;

    int  attr_bind = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &attr_bind, sizeof(attr_bind));

    srv_sockaddr.sin_family = AF_INET;
    srv_sockaddr.sin_len = sizeof(struct sockaddr_in);
    srv_sockaddr.sin_port = htons(SERVER_PORT);
    srv_sockaddr.sin_addr.s_addr = htonl(INADDR_ANY);

    ret_val = bind(listen_fd, (void *)&srv_sockaddr, sizeof(struct sockaddr_in));
    if (ret_val < 0)
    {
        closesocket(listen_fd);
        printf("!!!!!!!Bind error\n");
        return -1;
    }

    ret_val = listen(listen_fd, 3);
    if (ret_val < 0)
    {
        closesocket(listen_fd);
        printf("!!!!!!!Listen error\n");
        return -1;
    }

    return listen_fd;
}

static int set_tcp_keepalive(int clint_fd)
{
    int keepalive = 1;
    setsockopt(clint_fd,SOL_SOCKET, SO_KEEPALIVE,(void*)&keepalive, sizeof(keepalive));

    int keepalive_idle = 30;
    setsockopt(clint_fd,IPPROTO_TCP, TCP_KEEPIDLE,(void*)&keepalive_idle,sizeof(keepalive_idle));

    int keepalive_intvl = 1;
    setsockopt(clint_fd,IPPROTO_TCP, TCP_KEEPINTVL,(void*)&keepalive_intvl,sizeof(keepalive_intvl));

    int keepalive_count = 3;
    setsockopt(clint_fd,IPPROTO_TCP, TCP_KEEPCNT,(void*)&keepalive_count,sizeof(keepalive_count));

    return 0;
}

void tcp_server_echo_back_thread(void *para)
{
    int i;
    int ret_val = 0;
    int listen_fd, max_fd, clint_fd;
    struct sockaddr_in cln_sockaddr;
    int length;

    socklen_t cln_length;
    fd_set read_set,all_set;

restart:
    FD_ZERO(&all_set);
    memset(&cln_sockaddr, 0, sizeof(struct sockaddr_in));

    ret_val = socket_startup();
    if (ret_val < 0)
        return;

    listen_fd = ret_val;
    max_fd = listen_fd;
    FD_SET(listen_fd, &all_set);

    printf("Tcp Server echo back task start, port : 0x%02x\n", SERVER_PORT);
    while (1)
    {
        read_set = all_set;

        ret_val = select(max_fd + 1, &read_set, NULL, NULL, NULL);
        if (ret_val > 0)
        {
            if (FD_ISSET(listen_fd, &read_set))
            {
                clint_fd = accept(listen_fd, (void *)&cln_sockaddr, &cln_length);
                if (clint_fd < 0)
                {
                    printf("Accept error\n");
                    continue;
                }

                FD_SET(clint_fd, &all_set);

                set_tcp_keepalive(clint_fd);

                if (clint_fd > max_fd)
                {
                    max_fd = clint_fd;
                }

                if (ret_val == 1)
                {
                    continue;
                }
            }

            for (i = listen_fd + 1; i < FD_SETSIZE; i++)
            {
                if (FD_ISSET(i, &read_set))
                {
                    rt_memset(sock_rcv_buf, 0, sizeof(sock_rcv_buf));
                    ret_val = recv(i, sock_rcv_buf, SOCK_RCV_BUF_SZ, 0);
                    if (ret_val < 0)
                    {
                        if(errno == EWOULDBLOCK || errno == EAGAIN)
                            continue;
                        printf("socket recv ERROR!!!\r\n");
                        closesocket(i);
                        FD_CLR(i, &all_set);
                        continue;
                    } else if (ret_val == 0) {
                        printf("remote has been disconnected\r\n");
                        closesocket(i);
                        FD_CLR(i, &all_set);
                        continue;
                    }
                    // rt_kprintf("tcp seriver recv data %d bytes: %s\n", ret_val, sock_rcv_buf);
                    length = ret_val;
                    ret_val = send(i, sock_rcv_buf, length, 0);
                    if (ret_val <= 0)
                    {
                        printf("socket send ERROR!!!\r\n");
                        closesocket(i);
                        FD_CLR(i, &all_set);
                        continue;
                    }
                }
            }
        }
        else
        {
            for (i = listen_fd; i < FD_SETSIZE; i++)
            {
                if (FD_ISSET(i, &all_set))
                    closesocket(i);
            }

            printf("\n#######Restart######\n");
            goto restart;
        }
    }
}

void list_ifconfig(void)
{
    struct netif *netif;
    for (netif = netif_list; netif != NULL; netif = netif->next) {
        printf("%c%c%d IP Addr:%s\n",netif->name[0], netif->name[1], netif->num, ip_ntoa(&netif->ip_addr));
    }
}

struct gpio_desc {
    volatile unsigned int g;
    volatile unsigned int p;
};

#define LED_PIN "PE.17"
static struct gpio_desc led_gpio;

static void ui_get_gpio(struct gpio_desc *desc, char *name)
{
    long pin;
    if (!desc || !name) {
        pr_err("Invalid parameter\n");
        return;
    }
    pin = hal_gpio_name2pin(name);
    if (pin < 0) {
        pr_err("Failed to get GPIO %s\n", name);
        return;
    }
    desc->g = GPIO_GROUP(pin);
    desc->p = GPIO_GROUP_PIN(pin);
    hal_gpio_direction_output(desc->g, desc->p);
}
static void ui_gpio_set_value(struct gpio_desc *desc, u32 value)
{
    if (!desc) {
        pr_err("Invalid parameter\n");
        return;
    }
    if (value)
        hal_gpio_set_output(desc->g, desc->p);
    else
        hal_gpio_clr_output(desc->g, desc->p);
}
static void led_gpio_init(void)
{
    ui_get_gpio(&led_gpio, LED_PIN);
    ui_gpio_set_value(&led_gpio, 0);
}

// [HTTP] 收到请求: GET /control?device=light&state=1 HTTP/1.1
// Host: 10.10.10.104
// Connection: keep-alive
// User-Agent: 
// [HTTP] 解析: device=light, state=1
// [硬件] 灯控制: 1
// [HTTP] 灯已开启

#include "lwip/opt.h"
#include "lwip/arch.h"
#include "lwip/api.h"
#include <string.h>
#include <rtthread.h>
#include <stdlib.h>


/* 设备状态定义 */
typedef struct {
    uint8_t light_state;    /* 0:关, 1:开 */
    uint8_t fan_state;      /* 0:关, 1:开 */
    uint8_t buzzer_state;   /* 0:关, 1:开（点动） */
} device_state_t;

static device_state_t g_device_state = {0, 0, 0};

/* 新的遥控车状态定义 */
typedef struct {
    int16_t throttle;       /* -100 ~ 100 */
    int16_t direction;      /* -100 ~ 100 */
    uint8_t front_light;    /* 0:关, 1:开 */
    uint8_t rear_light;     /* 0:关, 1:开 */
    uint8_t horn;           /* 0:关, 1:开 */
} car_state_t;

static car_state_t g_car_state = {0, 0, 0, 0, 0};

/* 互斥锁保护共享数据 */
static struct rt_mutex *state_mutex;

/* 外部设备控制函数声明（需要根据实际硬件实现）*/
extern void light_control(uint8_t on);
extern void fan_control(uint8_t on);
extern void buzzer_control(uint8_t on);

// 完整的HTML页面 - 简化调试版本
static const char http_html_hdr[] = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n\r\n";

// static const char http_index_html[] = 
// "<html>\n"
// "<head>\n"
// "<title>恒山派智能控制系统</title>\n"
// "<meta charset=\"UTF-8\">\n"
// "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
// "<style>\n"
// "* { margin: 0; padding: 0; box-sizing: border-box; }\n"
// "body {\n"
// "    text-align: center;\n"
// "    font-family: 'Microsoft YaHei', Arial, sans-serif;\n"
// "    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);\n"
// "    min-height: 100vh;\n"
// "    padding: 20px;\n"
// "}\n"
// ".container {\n"
// "    max-width: 800px;\n"
// "    margin: 0 auto;\n"
// "    background: white;\n"
// "    border-radius: 20px;\n"
// "    padding: 40px;\n"
// "    box-shadow: 0 20px 60px rgba(0,0,0,0.3);\n"
// "}\n"
// "h1 { color: #2c3e50; margin-bottom: 10px; font-size: 2em; }\n"
// ".subtitle { color: #7f8c8d; margin-bottom: 40px; }\n"
// ".button-container { display: flex; justify-content: center; gap: 30px; margin-bottom: 40px; flex-wrap: wrap; }\n"
// ".device-card {\n"
// "    flex: 1;\n"
// "    min-width: 200px;\n"
// "    background: #f8f9fa;\n"
// "    border-radius: 15px;\n"
// "    padding: 25px;\n"
// "    transition: transform 0.3s ease;\n"
// "}\n"
// ".device-card:hover { transform: translateY(-5px); }\n"
// ".device-icon { font-size: 48px; margin-bottom: 15px; }\n"
// ".device-name { font-size: 24px; font-weight: bold; margin-bottom: 20px; color: #2c3e50; }\n"
// "button {\n"
// "    border: none;\n"
// "    padding: 15px 30px;\n"
// "    font-size: 18px;\n"
// "    font-weight: bold;\n"
// "    margin: 10px 5px;\n"
// "    cursor: pointer;\n"
// "    border-radius: 50px;\n"
// "    transition: all 0.3s ease;\n"
// "    width: 120px;\n"
// "    box-shadow: 0 2px 5px rgba(0,0,0,0.1);\n"
// "}\n"
// "button.device-btn { background-color: #95a5a6; color: white; }\n"
// "button.device-btn.active { background-color: #27ae60; }\n"
// "button.device-btn:active { transform: scale(0.95); }\n"
// "button.buzzer-btn { background-color: #e74c3c; color: white; }\n"
// "button.buzzer-btn:active { background-color: #c0392b; transform: scale(0.95); }\n"
// ".status-text { margin-top: 15px; font-size: 14px; color: #7f8c8d; }\n"
// ".status-led { display: inline-block; width: 12px; height: 12px; border-radius: 50%; margin-right: 5px; }\n"
// ".status-led.on { background-color: #27ae60; box-shadow: 0 0 5px #27ae60; }\n"
// ".status-led.off { background-color: #95a5a6; }\n"
// ".info-bar { margin-top: 30px; padding: 15px; background: #ecf0f1; border-radius: 10px; font-size: 14px; }\n"
// "#debugInfo { margin-top: 20px; padding: 10px; background: #fff3cd; border-radius: 5px; font-size: 12px; color: #856404; display: none; }\n"
// "</style>\n"
// "</head>\n"
// "<body>\n"
// "<div class=\"container\">\n"
// "    <h1>🏔️ 恒山派智能控制系统 🏔️</h1>\n"
// "    <div class=\"subtitle\">智能家居 · 随心控制</div>\n"
// "    <div class=\"button-container\">\n"
// "        <div class=\"device-card\">\n"
// "            <div class=\"device-icon\">💡</div>\n"
// "            <div class=\"device-name\">照明系统</div>\n"
// "            <button id=\"lightBtn\" class=\"device-btn\" onclick=\"toggleDevice('light')\">开启</button>\n"
// "            <div class=\"status-text\">\n"
// "                <span id=\"lightLed\" class=\"status-led off\"></span>\n"
// "                <span id=\"lightStatus\">已关闭</span>\n"
// "            </div>\n"
// "        </div>\n"
// "        <div class=\"device-card\">\n"
// "            <div class=\"device-icon\">🌀</div>\n"
// "            <div class=\"device-name\">通风系统</div>\n"
// "            <button id=\"fanBtn\" class=\"device-btn\" onclick=\"toggleDevice('fan')\">开启</button>\n"
// "            <div class=\"status-text\">\n"
// "                <span id=\"fanLed\" class=\"status-led off\"></span>\n"
// "                <span id=\"fanStatus\">已关闭</span>\n"
// "            </div>\n"
// "        </div>\n"
// "        <div class=\"device-card\">\n"
// "            <div class=\"device-icon\">🔔</div>\n"
// "            <div class=\"device-name\">蜂鸣器</div>\n"
// "            <button id=\"buzzerBtn\" class=\"device-btn buzzer-btn\" \n"
// "                    onmousedown=\"startBuzzer()\" onmouseup=\"stopBuzzer()\"\n"
// "                    ontouchstart=\"startBuzzer()\" ontouchend=\"stopBuzzer()\">按住响</button>\n"
// "            <div class=\"status-text\">点动模式 · 按住发声</div>\n"
// "        </div>\n"
// "    </div>\n"
// "    <div class=\"info-bar\">\n"
// "        <span id=\"updateTime\">最后更新: --</span>\n"
// "        <button onclick=\"getAllStates()\" style=\"margin-left: 10px; padding: 5px 10px; font-size: 12px;\">刷新状态</button>\n"
// "    </div>\n"
// "    <div id=\"debugInfo\"></div>\n"
// "</div>\n"
// "\n"
// "<script>\n"
// "let deviceStates = { light: false, fan: false };\n"
// "\n"
// "function updateUI(device, state) {\n"
// "    const btn = document.getElementById(device + 'Btn');\n"
// "    const statusSpan = document.getElementById(device + 'Status');\n"
// "    const ledSpan = document.getElementById(device + 'Led');\n"
// "    \n"
// "    if (state) {\n"
// "        btn.classList.add('active');\n"
// "        btn.textContent = '关闭';\n"
// "        statusSpan.textContent = '运行中';\n"
// "        ledSpan.className = 'status-led on';\n"
// "    } else {\n"
// "        btn.classList.remove('active');\n"
// "        btn.textContent = '开启';\n"
// "        statusSpan.textContent = '已关闭';\n"
// "        ledSpan.className = 'status-led off';\n"
// "    }\n"
// "    deviceStates[device] = state;\n"
// "}\n"
// "\n"
// "function toggleDevice(device) {\n"
// "    const newState = !deviceStates[device];\n"
// "    const url = '/control?device=' + device + '&state=' + (newState ? 1 : 0);\n"
// "    \n"
// "    fetch(url)\n"
// "        .then(response => {\n"
// "            if (!response.ok) {\n"
// "                throw new Error('HTTP error: ' + response.status);\n"
// "            }\n"
// "            return response.text();\n"
// "        })\n"
// "        .then(data => {\n"
// "            if (data === 'OK') {\n"
// "                updateUI(device, newState);\n"
// "                updateTimestamp();\n"
// "            } else {\n"
// "                alert('控制失败: ' + data);\n"
// "            }\n"
// "        })\n"
// "        .catch(error => {\n"
// "            console.error('Error:', error);\n"
// "            alert('控制失败，请检查网络连接');\n"
// "        });\n"
// "}\n"
// "\n"
// "function startBuzzer() {\n"
// "    fetch('/control?device=buzzer&state=1')\n"
// "        .catch(error => console.error('Buzzer start error:', error));\n"
// "}\n"
// "\n"
// "function stopBuzzer() {\n"
// "    fetch('/control?device=buzzer&state=0')\n"
// "        .catch(error => console.error('Buzzer stop error:', error));\n"
// "}\n"
// "\n"
// "function getAllStates() {\n"
// "    fetch('/get_states')\n"
// "        .then(response => response.json())\n"
// "        .then(data => {\n"
// "            updateUI('light', data.light === 1);\n"
// "            updateUI('fan', data.fan === 1);\n"
// "            updateTimestamp();\n"
// "        })\n"
// "        .catch(error => console.error('Get states error:', error));\n"
// "}\n"
// "\n"
// "function updateTimestamp() {\n"
// "    const now = new Date();\n"
// "    document.getElementById('updateTime').textContent = '最后更新: ' + now.toLocaleTimeString('zh-CN');\n"
// "}\n"
// "\n"
// "setInterval(getAllStates, 3000);\n"
// "window.onload = function() { getAllStates(); updateTimestamp(); };\n"
// "</script>\n"
// "</body>\n"
// "</html>";

static const char http_index_html[] = 
"<!DOCTYPE html>\n"
"<html>\n"
"<head>\n"
"<meta charset=\"UTF-8\">\n"
"<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no\">\n"
"<title>WIFI RC Car</title>\n"
"<style>\n"
"  body { margin:0; padding:0; background:#1e1e1e; color:#fff; font-family:sans-serif; overflow:hidden; user-select:none; -webkit-user-select:none; touch-action:none; }\n"
"  #hidden-trigger { position:absolute; top:0; right:0; width:80px; height:80px; z-index:9999; } /* 隐藏触发区域 */\n"
"  #main-ui { display:none; flex-direction:column; height:100vh; padding:15px; box-sizing:border-box; }\n"
"  .status-bar { display:flex; justify-content:space-between; align-items:center; height:45px; background:#333; padding:0 20px; border-radius:10px; font-size:16px; font-weight:bold; box-shadow:0 4px 6px rgba(0,0,0,0.3); }\n"
"  .btn-bar { display:flex; justify-content:center; gap:15px; height:60px; margin-top:15px; margin-bottom:15px; }\n"
"  .btn { flex:1; max-width:120px; border-radius:30px; border:none; background:#555; color:#fff; font-size:18px; font-weight:bold; transition:all 0.1s; outline:none; box-shadow:0 4px 6px rgba(0,0,0,0.3); }\n"
"  .btn:active { transform:scale(0.95); }\n"
"  .btn.latching.on { background:#3498db; }\n"
"  .btn.momentary.on { background:#f1c40f; color:#000; }\n"
"  .joystick-container { display:flex; justify-content:space-between; align-items:center; flex:1; padding:0 10vw; }\n"
"  .slot { background:#111; border-radius:40px; position:relative; box-shadow:inset 0 0 15px rgba(255,255,255,0.05); border:2px solid #444; }\n"
"  .slot-v { width:80px; height:240px; }\n"
"  .slot-h { width:240px; height:80px; }\n"
"  .knob { width:80px; height:80px; background:radial-gradient(circle, #ddd, #666); border-radius:50%; position:absolute; box-shadow:0 6px 12px rgba(0,0,0,0.8); pointer-events:none; border:2px solid #888; box-sizing:border-box; }\n"
"  .knob-v { left:-2px; top:80px; }\n"
"  .knob-h { top:-2px; left:80px; }\n"
"</style>\n"
"</head>\n"
"<body>\n"
"<div id=\"hidden-trigger\"></div>\n"
"<div id=\"main-ui\">\n"
"  <div class=\"status-bar\">\n"
"    <div id=\"time-disp\">00:00:00</div>\n"
"    <div id=\"bat-temp-disp\">🔋 98% &nbsp;|&nbsp; 🌡️ 32°C</div>\n"
"  </div>\n"
"  <div class=\"btn-bar\">\n"
"    <button class=\"btn latching\" id=\"btn-fl\" onclick=\"tBtn('fl')\">前灯</button>\n"
"    <button class=\"btn latching\" id=\"btn-rl\" onclick=\"tBtn('rl')\">后灯</button>\n"
"    <button class=\"btn momentary\" id=\"btn-hn\">喇叭</button>\n"
"    <button class=\"btn\" id=\"btn-tx\" onclick=\"tTx()\" style=\"background:#27ae60;\">通信 关</button>\n"
"  </div>\n"
"  <div class=\"joystick-container\">\n"
"    \n"
"    <div class=\"slot slot-v\" id=\"joy-l\">\n"
"      <div class=\"knob knob-v\" id=\"knob-l\"></div>\n"
"    </div>\n"
"    \n"
"    <div class=\"slot slot-h\" id=\"joy-r\">\n"
"      <div class=\"knob knob-h\" id=\"knob-r\"></div>\n"
"    </div>\n"
"  </div>\n"
"</div>\n"
"<script>\n"
"const $ = id => document.getElementById(id);\n"
"let st = { t:0, d:0, fl:0, rl:0, hn:0, tx:0 };\n"
"let tmr = null, snd = false;\n"
"\n"
"/* 隐藏按钮触发逻辑 */\n"
"$('hidden-trigger').addEventListener('click', () => {\n"
"  let ui = $('main-ui');\n"
"  ui.style.display = (ui.style.display === 'flex') ? 'none' : 'flex';\n"
"});\n"
"\n"
"/* 状态栏时间 */\n"
"setInterval(() => { $('time-disp').innerText = new Date().toLocaleTimeString('zh-CN'); }, 1000);\n"
"\n"
"/* 自锁按钮逻辑 */\n"
"function tBtn(id) {\n"
"  st[id] = 1 - st[id];\n"
"  $('btn-'+id).classList.toggle('on', st[id]);\n"
"}\n"
"\n"
"/* 通信开关逻辑 */\n"
"function tTx() {\n"
"  st.tx = 1 - st.tx;\n"
"  let b = $('btn-tx');\n"
"  if(st.tx) {\n"
"    b.style.background = '#e74c3c';\n"
"    b.innerText = '通信 开';\n"
"    tmr = setInterval(send, 20); // 20ms 发送频率 (50Hz)\n"
"  } else {\n"
"    b.style.background = '#27ae60';\n"
"    b.innerText = '通信 关';\n"
"    clearInterval(tmr);\n"
"  }\n"
"}\n"
"\n"
"/* 喇叭点动逻辑 */\n"
"let bHn = $('btn-hn');\n"
"const hnOn = (e) => { e.preventDefault(); st.hn = 1; bHn.classList.add('on'); };\n"
"const hnOff = (e) => { e.preventDefault(); st.hn = 0; bHn.classList.remove('on'); };\n"
"['mousedown','touchstart'].forEach(e => bHn.addEventListener(e, hnOn, {passive:false}));\n"
"['mouseup','mouseleave','touchend'].forEach(e => bHn.addEventListener(e, hnOff));\n"
"\n"
"/* 虚拟摇杆初始化逻辑 */\n"
"function initJoy(sId, kId, isV) {\n"
"  let s = $(sId), k = $(kId), act = false;\n"
"  let max = 160, cen = 80; // 轨道240px - 旋钮80px = 行程160px。中心点为80px。\n"
"  \n"
"  const upd = (cy, cx) => {\n"
"    let r = s.getBoundingClientRect();\n"
"    if(isV) {\n"
"      let y = cy - r.top - 40;\n"
"      y = Math.max(0, Math.min(max, y));\n"
"      k.style.top = y + 'px';\n"
"      st.t = Math.round(((cen - y) / cen) * 100); // 向上为正\n"
"    } else {\n"
"      let x = cx - r.left - 40;\n"
"      x = Math.max(0, Math.min(max, x));\n"
"      k.style.left = x + 'px';\n"
"      st.d = Math.round(((x - cen) / cen) * 100); // 向右为正\n"
"    }\n"
"  };\n"
"  \n"
"  const rst = () => { \n"
"    if(isV) { k.style.top = cen + 'px'; st.t = 0; } \n"
"    else { k.style.left = cen + 'px'; st.d = 0; } \n"
"  };\n"
"  \n"
"  const strt = (e) => { act = true; mv(e); };\n"
"  const mv = (e) => {\n"
"    if(!act) return;\n"
"    e.preventDefault();\n"
"    let pt = e.touches ? e.touches[0] : e;\n"
"    upd(pt.clientY, pt.clientX);\n"
"  };\n"
"  const end = () => { act = false; rst(); };\n"
"\n"
"  s.addEventListener('mousedown', strt);\n"
"  window.addEventListener('mousemove', mv);\n"
"  window.addEventListener('mouseup', end);\n"
"  s.addEventListener('touchstart', strt, {passive:false});\n"
"  window.addEventListener('touchmove', mv, {passive:false});\n"
"  window.addEventListener('touchend', end);\n"
"}\n"
"\n"
"initJoy('joy-l', 'knob-l', true);\n"
"initJoy('joy-r', 'knob-r', false);\n"
"\n"
"/* 网络请求发送 */\n"
// "function send() {\n"
// "  if(snd) return; // 利用锁防止并发请求积压\n"
// "  snd = true;\n"
// "  fetch(`/control?t=${st.t}&d=${st.d}&fl=${st.fl}&rl=${st.rl}&hn=${st.hn}`)\n"
// "    .then(() => snd = false)\n"
// "    .catch(() => snd = false);\n"
// "}\n"
"function send() {\n"
"  if(snd) return; \n"
"  snd = true;\n"
"  fetch(`/control?t=${st.t}&d=${st.d}&fl=${st.fl}&rl=${st.rl}&hn=${st.hn}`)\n"
"    .then(response => {\n"
"      if (!response.ok) throw new Error('Network error');\n"
"      return response.json(); // 解析后端传回的 JSON\n"
"    })\n"
"    .then(data => {\n"
"      // 更新状态栏显示\n"
"      // data.bat 对应电池，data.tmp 对应温度\n"
"      $('bat-temp-disp').innerHTML = `🔋 ${data.bat}% &nbsp;|&nbsp; 🌡️ ${data.tmp}°C`;\n"
"      snd = false;\n"
"    })\n"
"    .catch(err => {\n"
"      console.error(\"Fetch error:\", err);\n"
"      snd = false;\n"
"    });\n"
"}\n"
"</script>\n"
"</body>\n"
"</html>";

/* 硬件控制函数示例（需要根据实际硬件实现）*/
void light_control(uint8_t on)
{
    ui_gpio_set_value(&led_gpio, on);
    rt_kprintf("[硬件] 灯控制: %d\n", on);
}

void fan_control(uint8_t on)
{
    rt_kprintf("[硬件] 风扇控制: %d\n", on);
}

void buzzer_control(uint8_t on)
{
    rt_kprintf("[硬件] 蜂鸣器控制: %d\n", on);
}

/* 本地按钮控制接口 */
void local_button_control(const char *device, uint8_t state)
{
    rt_mutex_take(state_mutex, RT_WAITING_FOREVER);
    
    if (strcmp(device, "light") == 0) {
        g_device_state.light_state = state;
        light_control(state);
    } else if (strcmp(device, "fan") == 0) {
        g_device_state.fan_state = state;
        fan_control(state);
    } else if (strcmp(device, "buzzer") == 0) {
        g_device_state.buzzer_state = state;
        buzzer_control(state);
    }
    rt_mutex_release(state_mutex);
}

/* 更新设备状态并同步硬件 */
static void update_device_state(const char *device, uint8_t state)
{
    rt_mutex_take(state_mutex, RT_WAITING_FOREVER);
    
    if (strcmp(device, "light") == 0) {
        g_device_state.light_state = state;
        light_control(state);
    } else if (strcmp(device, "fan") == 0) {
        g_device_state.fan_state = state;
        fan_control(state);
    } else if (strcmp(device, "buzzer") == 0) {
        g_device_state.buzzer_state = state;
        buzzer_control(state);
    }
    
    rt_mutex_release(state_mutex);
}

/* 获取设备状态JSON字符串 */
static void send_device_states(struct netconn *conn)
{
    char response[256];
    int len;
    
    rt_mutex_take(state_mutex, RT_WAITING_FOREVER);
    len = rt_snprintf(response, sizeof(response),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "Connection: close\r\n"
        "\r\n"
        "{\"light\":%d,\"fan\":%d,\"buzzer\":%d}",
        g_device_state.light_state,
        g_device_state.fan_state,
        g_device_state.buzzer_state);
    rt_mutex_release(state_mutex);
    
    netconn_write(conn, response, len, NETCONN_COPY);
}

/* 解析遥控数据请求 */
static void handle_control_request(struct netconn *conn, char *buf, u16_t buflen)
{
    // 请求格式示例: GET /control?t=100&d=-50&fl=1&rl=0&hn=1
    int t = 0, d = 0, fl = 0, rl = 0, hn = 0;
    char *p;

    if ((p = strstr(buf, "?t=")) != NULL || (p = strstr(buf, "&t=")) != NULL) t = atoi(p + 3);
    if ((p = strstr(buf, "&d=")) != NULL) d = atoi(p + 3);
    if ((p = strstr(buf, "&fl=")) != NULL) fl = atoi(p + 4);
    if ((p = strstr(buf, "&rl=")) != NULL) rl = atoi(p + 4);
    if ((p = strstr(buf, "&hn=")) != NULL) hn = atoi(p + 4);

    // 存入全局数据结构
    rt_mutex_take(state_mutex, RT_WAITING_FOREVER);
    g_car_state.throttle = t;
    g_car_state.direction = d;
    g_car_state.front_light = fl;
    g_car_state.rear_light = rl;
    g_car_state.horn = hn;
    
    // 调用硬件控制接口 (示例)
    // motor_control(t, d);
    // front_light_control(fl);
    // rear_light_control(rl);
    // horn_control(hn);
    rt_mutex_release(state_mutex);

    rt_kprintf("[RC] T:%4d | D:%4d | FL:%d | RL:%d | HN:%d\n", t, d, fl, rl, hn);

    // const char *response = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK";
    // netconn_write(conn, response, strlen(response), NETCONN_NOCOPY);

    char json_payload[64];
    int bat = 52;
    int temp = 21;
    // 格式: {"bat":95,"tmp":38}
    int json_len = snprintf(json_payload, sizeof(json_payload), "{\"bat\":%d,\"tmp\":%d}", bat, temp);

    // 发送带有 Content-Length 的 HTTP 响应
    char resp_header[128];
    int header_len = snprintf(resp_header, sizeof(resp_header),
                             "HTTP/1.1 200 OK\r\n"
                             "Content-Type: application/json\r\n"
                             "Content-Length: %d\r\n"
                             "Connection: close\r\n\r\n", json_len);

    netconn_write(conn, resp_header, header_len, NETCONN_COPY);
    netconn_write(conn, json_payload, json_len, NETCONN_COPY);
}

/* 处理HTTP请求 */
static void http_server_netconn_serve(struct netconn *conn)
{
    struct netbuf *inbuf;
    char *buf;
    u16_t buflen;
    err_t err;
    
    err = netconn_recv(conn, &inbuf);
    
    if (err == ERR_OK && inbuf) {
        netbuf_data(inbuf, (void**)&buf, &buflen);
        
        if (buflen >= 4 && memcmp(buf, "GET ", 4) == 0) {
            
            // 判断请求类型
            if (buflen > 8 && strncmp(buf+4, "/control", 8) == 0) {
                handle_control_request(conn, buf, buflen);
            } else if (buflen > 11 && strncmp(buf+4, "/get_states", 11) == 0) {
                send_device_states(conn);
            } else {
                // 返回主页面
                netconn_write(conn, http_html_hdr, strlen(http_html_hdr), NETCONN_NOCOPY);
                netconn_write(conn, http_index_html, strlen(http_index_html), NETCONN_NOCOPY);
            }
        } else {
            const char *bad_request = "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n";
            netconn_write(conn, bad_request, strlen(bad_request), NETCONN_NOCOPY);
        }
    }
    
    netconn_close(conn);
    if (inbuf) {
        netbuf_delete(inbuf);
    }
}

/* HTTP服务器线程 */
static void http_server_netconn_thread(void *arg)
{
    struct netconn *conn, *newconn;
    err_t err;
    LWIP_UNUSED_ARG(arg);

    int img_size;
    unsigned char *img_data;
    load_image_to_array("/rodata/lvgl_data/gif/img.jpg", &img_data, &img_size);
    rt_kprintf("img size: %d\n", img_size);

    rt_thread_mdelay(1000); /* delay for system stable */
    rt_thread_mdelay(1000); /* delay for system stable */
    rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- wifi init! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[0], rt_strlen(wifi_cmd_list[0]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- wifi on! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[1], rt_strlen(wifi_cmd_list[1]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- wifi scan! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[2], rt_strlen(wifi_cmd_list[2]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- wifi connect! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[3], rt_strlen(wifi_cmd_list[3]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- dhcp start! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[4], rt_strlen(wifi_cmd_list[4]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- ifconfig! ----------------- mymymind\n");
    lv_msh_exec(wifi_cmd_list[5], rt_strlen(wifi_cmd_list[5]));rt_thread_mdelay(1000); /* delay for system stable */
    rt_kprintf(" ----------------- ping! ----------------- mymymind\n");
    rt_thread_mdelay(1000);rt_thread_mdelay(1000);rt_thread_mdelay(1000);rt_thread_mdelay(1000);rt_thread_mdelay(1000);
    //rt_kprintf(" ----------------- tcp seriver create! ----------------- mymymind\n");
    //aicos_thread_create("tcp server echo back", 4096, 22, tcp_server_echo_back_thread, NULL);

    led_gpio_init();
    
    rt_kprintf("========================================\n");
    rt_kprintf("恒山派HTTP服务器启动\n");
    rt_kprintf("========================================\n");
    
    // 创建互斥锁
    state_mutex = rt_mutex_create("state_mtx", RT_IPC_FLAG_PRIO);
    if (!state_mutex) {
        rt_kprintf("创建互斥锁失败\n");
        return;
    }
    
#if LWIP_IPV6
    conn = netconn_new(NETCONN_TCP_IPV6);
    netconn_bind(conn, IP6_ADDR_ANY, 80);
#else
    conn = netconn_new(NETCONN_TCP);
    netconn_bind(conn, IP_ADDR_ANY, 80);
#endif
    LWIP_ERROR("http_server: invalid conn", (conn != NULL), return);
    
    netconn_listen(conn);
    rt_kprintf("HTTP服务器监听端口80，等待连接...\n");
    
    do {
        err = netconn_accept(conn, &newconn);
        if (err == ERR_OK) {
            http_server_netconn_serve(newconn);
            netconn_delete(newconn);
        }
    } while(err == ERR_OK);
    
    netconn_close(conn);
    netconn_delete(conn);
    rt_mutex_delete(state_mutex);
}

/* 初始化HTTP服务器 */
void http_server_netconn_init(void)
{
    sys_thread_new("http_server", http_server_netconn_thread, NULL, 50 * 4096, 18);
}

static int end_flag = 0;

static void gif_event(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_READY) {
        end_flag = 1;
    }
}

int gif_check_finish()
{
    return end_flag;
}

void gif_ui_init()
{
    http_server_netconn_init();

    lv_obj_t * img;

    img = lv_image_create(lv_scr_act());
    lv_image_set_src(img, LVGL_PATH(gif/ui.png));

    img = lv_gif_create(lv_scr_act());

    lv_gif_set_src(img, LVGL_PATH(gif/bulb.gif));

    printf("path:%s\n", LVGL_PATH(gif/bulb.gif));
    // must call after lv_gif_set_src
    lv_gif_set_loop_count(img, 1);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

    lv_obj_add_event_cb(img, gif_event, LV_EVENT_ALL, NULL);
    printf("gif_ini_ok\n");
}

void ui_init(void)
{
    gif_ui_init();
}
