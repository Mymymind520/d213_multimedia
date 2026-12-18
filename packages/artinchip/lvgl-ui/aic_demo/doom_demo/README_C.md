# Doom 演示（LVGL canvas）

在 Luban-Lite SDK 上，把一份 **Chocolate Doom** 内核（`doom_lib/`）渲染到
**LVGL canvas** 里运行。

```
+-----------------------------------------+----------------+
|                                         |  状态 / FPS    |
|        LVGL canvas (320x200 x N)        |  UP / DOWN     |
|        = Doom 帧缓冲                    |  LEFT / RIGHT  |
|                                         |  FIRE / USE    |
|                                         |  RUN / STRAFE  |
|                                         |  MENU/MAP/ENTER|
|                                         |  1 ... 7       |
+-----------------------------------------+----------------+
```

## 1. IWAD 数据文件需要自己准备

Doom 必须有一份 IWAD 数据文件（约 4 MB），SDK 里不带。默认从 **SD 卡**
读取：把 `doom1.wad`（共享版）、`doom.wad`、`doom2.wad`、`tnt.wad`、
`plutonia.wad`、`freedoom1.wad`、`freedoom2.wad`、`heretic.wad` 或
`hexen.wad` 之一放到 SD 卡的 **`/sdcard/doom/`** 目录（即卡根目录下建一个
`doom` 文件夹）。

查找顺序（见 `doom_port_probe_iwad()`）：

1. `CONFIG_LVGL_DOOM_WAD_DIR`（默认 `/sdcard/doom`）；
2. `/rodata/doom`（兼容把 IWAD 打进 rodata 分区的镜像）。

SD 卡可能比 UI 启动得晚（或热插拔），demo 不会退出，而是每 500 ms 重新探测
一次，找到 IWAD 后自动开始游戏；面板上会显示 `Looking for IWAD in ...`。

如果希望把 IWAD 打进固件：把文件放到
`packages/artinchip/lvgl-ui/aic_demo/doom_demo/assets/doom/`，并把
`CONFIG_LVGL_DOOM_WAD_DIR` 改成 `/rodata/doom`（只有配置成 `/rodata/...` 时
才会把 assets 装进 rodata 分区）。

## 2. 编译

```sh
# 默认方案（d21x demo128-nand / helloworld），已选中 doom 演示
scons --apply-def=d21x_demo128-nand_rt-thread_helloworld_defconfig
scons -j8
```

输出目录就是默认的 `output/d21x_demo128-nand_rt-thread_helloworld/images/`。

或者手工选择：

```sh
scons --menuconfig
#   ArtInChip LVGL demo ............................ y
#     select LVGL demo ............................. LVGL doom demo
#     Doom IWAD directory .......................... "/sdcard/doom"
scons -j8
```

> 选中 doom 演示时，`SConstruct` 会把程序目标设为 `AlwaysBuild`：即使没有任何
> 源码改动，每次 `scons` 都会重新链接并**重新打包 rodata/data 镜像**，方便往
> `rodata/`、`assets/` 里加资源后直接生效（代价是每次多花几秒链接+打包时间）。

换其它板子时，用任意带 `CONFIG_AIC_LVGL_DEMO=y` 的 defconfig，把演示项选成
`CONFIG_AIC_LVGL_DOOM_DEMO=y` 即可。

## 3. 操作

只有触摸屏输入：

| 位置 | 功能 |
|------|------|
| 画面上半区 | 前进（`key_up`） |
| 画面下半区 | 后退（`key_down`） |
| 画面最左/最右 1/8 | 左转 / 右转 |
| 画面对角 | 同时前进+转向 |
| 面板 `^ v < >` | 十字方向键：上=前进、下=后退、左=左转、右=右转 |
| `FIRE`（按住） | 开火 |
| `USE`（按住） | 开门、按开关 |
| `RUN`（锁定） | 加速跑 |
| `STRAFE`（锁定） | 平移修饰键 |
| `MENU` | 打开/关闭菜单（`key_menu_activate`） |
| `MAP` | 地图（`key_map_toggle`） |
| `ENTER` | 菜单确认 |
| `1` ... `7` | 切换武器 |
| 面板 `key ...` 一行 | 显示最近一次发出的按键，用于确认触摸是否生效 |

发给游戏的按键取自 `m_controls.c` 的默认绑定；方向键盘在启动时缓存一次绑定。

## 4. 实现结构

| 文件 | 作用 |
|------|------|
| `doom_lib/i_port.h` | 全部平台相关接口（送帧、输入队列、时钟、退出/致命错误） |
| `doom_port.c` | 用 SDK 实现 `i_port.h`：`aic_osal` 信号量/互斥锁、`aic_get_time_ms()`，以及两个线程之间的送帧 |
| `doom_demo.c` | LVGL 侧：canvas、控制面板、刷新定时器、`ui_init()` |
| `doom_lib/i_video.c` | Doom 视频模块：8bit 320x200 缓冲、按显示像素格式生成调色板、通过 `i_port.h` 送帧 |
| `doom_lib/i_sound_aic.c` | Doom 音效模块（`sound_module_t`）：解析 `DS*` lump，把 8bit 采样交给端口层，转发音量/声像参数 |
| `doom_sfx.c` | 音频后端：8 声道软件混音 + 线性重采样 + 声像，独立线程用 `rt_device_write()` 喂板载音频设备 `sound0` |
| `doom_lib/w_file_stdc.c` | WAD 读取：打开时把 IWAD 整块读进内存（`wad_file_t.mapped`），之后 lump 直接来自内存 |
| `doom_lib/i_timer.c` | Doom 时钟，由 `doom_port_ticks_ms()` 驱动 |

> WAD 采用“整块载入内存 + mapped”的方式：一是播放时不再读 flash（快很多），二是避开
> 本平台上 `FILE*` 缓冲 seek 在 DFS/FatFs 上不可靠的问题（曾出现读取某个 lump 返回 0 字节）。
> 代价是约 4 MB 内存（d21x demo128 板 128 MB DDR，无压力）；内存不足时会退化为
> `read()/lseek()` 按需读取，并打印提示。

线程模型：

* **LVGL 线程**（SDK 创建）拥有所有 LVGL 对象。10 ms 的 `lv_timer` 取走游戏
  线程准备好的帧，用最近邻算法缩放后拷进 canvas 缓冲，再 `lv_obj_invalidate()`。
* **游戏线程**（`doom`，优先级 22，64 KiB 栈）跑 `D_DoomMain()` 和整个游戏
  循环，完全不调用 LVGL：`I_FinishUpdate()` 把 8bit 画面转成显示格式、提交、
  然后等 LVGL 线程拷走（这就是帧率节流）。
* **音频线程**（`doomsfx`，优先级 19，4 KiB 栈）把混好的 PCM 写进 `sound0`：
  `rt_device_write()` 在 replay 缓冲满时会阻塞，天然按 DMA 节奏限速。优先级比
  LVGL(20) 和游戏线程(22) 都高，保证换帧时不断音（每块只占用约 1 ms CPU）。
* 按键事件反方向走一个小队列，用互斥锁保护。
* 8 个音效声道的状态表由互斥锁保护：游戏线程只做 start/stop/params，混音线程
  每次混一块时加一次锁。

canvas 尺寸为 320x200 乘以整数倍（1..3），倍数按“画面 + 控制面板放得下”自动选。

## 4.1 音频输出

* 默认走 RT-Thread 音频框架的设备 **`sound0`**（`CONFIG_AIC_USING_AUDIO` +
  `CONFIG_RT_USING_AUDIO`，本板 defconfig 已开），配置为 **16bit 立体声**。
  驱动里 DSP 通道固定 16bit，所以混音一律输出 S16_LE。
* Doom 的音效是 **8bit 无符号单声道 11025 Hz（DMX 格式）**，混音线程做线性插值
  重采样到 `AIC_SFX_RATE`（`doom_lib/i_sound_aic.c`，默认 **22050**，可改成
  11025 更省 CPU/更原味，或 44100 更平滑）。`sound0` 只有 2×2048 字节的 replay
  缓冲（约 46 ms），所以音频线程优先级必须高于 LVGL。
* 声像：按 Doom 给的 `sep`（0=左、128=中、254=右）做左右增益，远侧衰减。
* 音量：沿用 Doom 自己的音效音量（游戏菜单 Options → Sound Volume，默认 8/15）。
* **没有背景音乐**：MUS/OPL 合成不在本移植范围内（`i_sound.c` 的音乐模块表为空），
  游戏中只有音效。
* 打不开音频设备时不影响游戏，只是静音，并打印
  `doom: audio device 'sound0' not found` / `running without sound`。
* 命令行 `-nosound` / `-nosfx` 可整体关闭声音（`D_DoomMain` 里已支持）。

## 5. 相对 `doom_lib/` 里 STM32 版本改了什么

* `i_video.c`：去掉 STM32 的 lcd/gfx/touch/button，改成 LVGL 移植接口；
  调色板表按 RGB565 或 ARGB8888 生成。
* `i_timer.c`、`m_random.c`：`systime`/`sleep_ms`/`main.h` 换成
  `doom_port_ticks_ms()` / `doom_port_sleep_ms()`。
* `doomfeatures.h`：打开 `FEATURE_SOUND`；`i_sound.c` 的模块表换成
  `sound_aic_module`（新增 `i_sound_aic.c`）+ 空的音乐模块表。
* 新增 `doom_sfx.c`（`doom_demo/` 下）：软件混音器和 `sound0` 输出线程，
  端口接口在 `i_port.h` 的 `doom_port_sfx_*`。
* `m_misc.c`、`w_file_stdc.c`、`p_saveg.c`、`g_game.c`、`m_menu.c`：FatFs
  （`ff.h`、`FIL`、`f_open` 等）换成 POSIX stdio，`strdup()` 换成
  `M_StrDup()`（SDK 没有定义 `_GNU_SOURCE`），去掉 `strupr()`。
* `m_misc.c`：创建配置/存档目录失败不再 `I_Error`（数据分区通常是只读的）。
* `i_system.c`：`I_Error()` 改成在界面上显示错误并挂起游戏线程，不再
  `while (1)` 空转；`I_Quit()` 结束本次会话。zone 默认 8 MiB（失败自动降到 4 MiB）。
* `d_main.c`：`D_DoomLoop()` 在端口请求退出时返回；`strdup()` → `M_StrDup()`。
* `config.h`：`FILES_DIR` 可由编译参数指定（`-DFILES_DIR_RAW=/sdcard/doom`）。

## 6. 限制

* 有音效、**无背景音乐**（见 4.1）。
* 每次开机只能玩一局：菜单里的 *Quit Game* 走 `I_Quit()` 后结束会话并挂起
  游戏线程，Doom 内核无法在同一进程里重新初始化。
* 存档只有在数据目录可写时才保存。默认在 SD 卡上（可写），可以存档；若把
  `CONFIG_LVGL_DOOM_WAD_DIR` 改成 `/rodata/...`，分区是只读的，保存会被跳过
  并打印提示，游戏继续用内置默认值。
* 无联网、无 Dehacked，其余功能由 `doomfeatures.h` 决定。
