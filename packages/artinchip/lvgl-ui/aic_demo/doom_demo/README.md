# Doom demo (LVGL canvas)

A **Chocolate Doom** derived game core (`doom_lib/`) rendered into an **LVGL canvas**
on the ArtInChip Luban-Lite SDK.

```
+-----------------------------------------+----------------+
|                                         |  status / FPS  |
|        LVGL canvas (320x200 x N)        |  UP / DOWN     |
|        = the Doom frame buffer          |  LEFT / RIGHT  |
|                                         |  FIRE / USE    |
|                                         |  RUN / STRAFE  |
|                                         |  MENU/MAP/ENTER|
|                                         |  1 ... 7       |
+-----------------------------------------+----------------+
```

## 1. The IWAD is not part of the SDK

Doom needs an IWAD data file (about 4 MB). It is not shipped here. By default it
is read from the **SD card**: put one of `doom1.wad` (shareware), `doom.wad`,
`doom2.wad`, `tnt.wad`, `plutonia.wad`, `freedoom1.wad`, `freedoom2.wad`,
`heretic.wad` or `hexen.wad` into **`/sdcard/doom/`**.

Search order (`doom_port_probe_iwad()`):

1. `CONFIG_LVGL_DOOM_WAD_DIR` (default `/sdcard/doom`);
2. `/rodata/doom`, for images that ship the IWAD in the rodata partition.

The SD card may be mounted after the UI is up, or inserted later: the demo never
gives up, it re-probes every 500 ms and starts the game as soon as an IWAD shows
up (the panel shows `Looking for IWAD in ...` meanwhile).

To keep the IWAD in the firmware instead, put it into
`packages/artinchip/lvgl-ui/aic_demo/doom_demo/assets/doom/` and set
`CONFIG_LVGL_DOOM_WAD_DIR` to `/rodata/doom` (assets are only installed into the
rodata partition for `/rodata/...` directories).

## 2. Build

```sh
# default configuration of the d21x demo128-nand board, doom demo selected
scons --apply-def=d21x_demo128-nand_rt-thread_helloworld_defconfig
scons -j8
```

The output goes to the default `output/d21x_demo128-nand_rt-thread_helloworld/images/`.

or manually:

```sh
scons --menuconfig
#   ArtInChip LVGL demo ............................ y
#     select LVGL demo ............................. LVGL doom demo
#     Doom IWAD directory .......................... "/sdcard/doom"
scons -j8
```

> With the doom demo selected, `SConstruct` marks the program target
> `AlwaysBuild`: every `scons` relinks and **repacks the rodata/data images**
> even when no source changed, so resources added to `rodata/` or to a demo's
> `assets/` take effect on the next build (at the cost of a few seconds of
> link/pack time).

For another board, take any defconfig that has `CONFIG_AIC_LVGL_DEMO=y` and
select `CONFIG_AIC_LVGL_DOOM_DEMO=y` instead of the other demo entries.

## 3. Controls

The touch screen is the only input device:

| Area | Action |
|------|--------|
| canvas, upper half | walk forward (`key_up`) |
| canvas, lower half | walk backward (`key_down`) |
| canvas, left / right eighth | turn left / right |
| canvas, diagonal | walk and turn at the same time |
| `^ v < >` on the panel | d-pad: up = forward, down = backward, left/right = turn |
| `FIRE` (hold) | fire |
| `USE` (hold) | open doors, press switches |
| `RUN` (latched) | run / speed |
| `STRAFE` (latched) | strafe modifier |
| `MENU` | open/close the menu (`key_menu_activate`) |
| `MAP` | automap (`key_map_toggle`) |
| `ENTER` | confirm in menus |
| `1` ... `7` | select weapon |
| `key ...` line | shows the last key that was posted (touch/button check) |

The keys posted to the game are read from `m_controls.c`, so they follow the
default bindings; the movement pad caches them once at start-up.

## 4. How it is wired

| File | Role |
|------|------|
| `doom_lib/i_port.h` | the whole platform interface (frame hand-off, input queue, clock, quit/fatal) |
| `doom_port.c` | implements `i_port.h` on top of the SDK: `aic_osal` semaphores/mutex, `aic_get_time_ms()`, and the frame hand-off between the two threads |
| `doom_demo.c` | the LVGL side: canvas, control panel, frame timer, `ui_init()` |
| `doom_lib/i_video.c` | Doom video module: 8 bit 320x200 buffer, palette LUT in the display pixel format, submits frames through `i_port.h` |
| `doom_lib/i_sound_aic.c` | Doom sound module (`sound_module_t`): resolves the `DS*` lump of a sound effect, hands the 8 bit samples to the port and forwards volume/panning updates |
| `doom_sfx.c` | audio backend: 8 channel software mixer with linear resampling and panning, drained to the board's audio device (`sound0`) by its own thread |
| `doom_lib/w_file_stdc.c` | WAD access: the IWAD is loaded into RAM when it is opened (`wad_file_t.mapped`), lumps are then read from memory |
| `doom_lib/i_timer.c` | Doom clock, driven by `doom_port_ticks_ms()` |

> The IWAD is loaded into RAM in one piece and exposed to the game through
> `wad_file_t.mapped`: playing never touches the file system again (much
> faster), and it avoids unreliable buffered-`FILE*` seeks on this platform's
> DFS/FatFs stack (one lump read used to return zero bytes).  It costs about
> 4 MB of RAM; when the allocation fails the file is read on demand with
> `read()`/`lseek()` instead and a message is printed.

Threading:

* the **LVGL thread** (created by the SDK) owns every LVGL object. A 10 ms
  `lv_timer` picks the pending Doom frame up, copies it into the canvas buffer
  with nearest neighbour scaling and invalidates the canvas.
* the **game thread** (`doom`, priority 22, 64 KiB stack) runs `D_DoomMain()`
  and the whole game loop. It never calls LVGL: `I_FinishUpdate()` converts the
  8 bit screen to the display pixel format, submits it, and waits until the
  LVGL thread has copied it (this paces the renderer to the display).
* the **audio thread** (`doomsfx`, priority 19, 4 KiB stack) mixes one 2048 byte
  block at a time and writes it to `sound0`; `rt_device_write()` blocks while
  the replay buffer is full, which paces the mixer to the DMA. It runs above
  LVGL (20) and the game thread (22) so a long frame cannot starve the audio,
  and it only needs about a millisecond of CPU per block.
* key events travel the other way through a small mutex protected queue.

The canvas is 320x200 multiplied by an integer scale (1..3) that is picked so
that the canvas plus the control panel fit on the screen.

### 4.1 Audio output

* Uses the RT-Thread audio framework device **`sound0`** (`CONFIG_AIC_USING_AUDIO`
  + `CONFIG_RT_USING_AUDIO`, both enabled in the board defconfig), configured for
  16 bit stereo. The driver's DSP path is fixed to 16 bit, so the mixer always
  produces S16_LE.
* Doom's sound effects are 8 bit unsigned mono at 11025 Hz (DMX format). The
  mixer thread resamples them with linear interpolation to `AIC_SFX_RATE`
  (`doom_lib/i_sound_aic.c`, default **22050**; 11025 is cheaper and most
  authentic, 44100 is smoothest). `sound0` only buffers 2 x 2048 bytes (about
  46 ms), which is why the audio thread has to run above LVGL.
* Panning follows the separation value the game computes (0 = left, 128 =
  centre, 254 = right): the far side is attenuated.
* Volume is Doom's own sound effect volume (in game: Options → Sound Volume,
  default 8/15).
* **No background music**: MUS/OPL synthesis is not part of this port (the
  music module table in `i_sound.c` is empty), only sound effects are played.
* If the audio device cannot be opened the game simply runs silent and prints
  `doom: audio device 'sound0' not found` / `running without sound`.
* `-nosound` / `-nosfx` on the command line disable audio entirely.

## 5. What was changed compared to the STM32 port in `doom_lib/`

* `i_video.c`: the STM32 LCD/GFX/touch/button code was replaced by the LVGL
  port interface; the palette LUT is built for RGB565 or ARGB8888.
* `i_timer.c`, `m_random.c`: `systime`/`sleep_ms`/`main.h` replaced by
  `doom_port_ticks_ms()` / `doom_port_sleep_ms()`.
* `doomfeatures.h`: `FEATURE_SOUND` is enabled; the module tables in `i_sound.c`
  now contain `sound_aic_module` (new `i_sound_aic.c`) plus an empty music table.
* new `doom_sfx.c` (in `doom_demo/`): the software mixer and the `sound0` output
  thread; the port interface is `doom_port_sfx_*` in `i_port.h`.
* `m_misc.c`, `w_file_stdc.c`, `p_saveg.c`, `g_game.c`, `m_menu.c`: FatFs
  (`ff.h`, `FIL`, `f_open`, ...) replaced by POSIX stdio, `strdup()` by
  `M_StrDup()` (the SDK does not define `_GNU_SOURCE`), `strupr()` dropped.
* `m_misc.c`: creating the configuration/savegame directory is no longer fatal
  (the data partition is usually read only).
* `i_system.c`: `I_Error()` shows the message on the display and parks the game
  thread instead of spinning in a `while (1)`; `I_Quit()` ends the session.
  The zone default is 8 MiB (retried down to 4 MiB).
* `d_main.c`: `D_DoomLoop()` returns when the port asks the game to quit;
  `strdup()` → `M_StrDup()`.
* `config.h`: `FILES_DIR` can be set by the build (`-DFILES_DIR_RAW=/sdcard/doom`).

## 6. Limitations

* Sound effects only, **no background music** (see 4.1).
* One session per boot: `I_Quit()` (the menu entry *Quit Game*) ends the session
  and parks the game thread; the Doom core cannot be re-initialised in the same
  process.
* Savegames and the configuration file are only written when the IWAD directory
  is writable; otherwise saving is skipped with a message and the game keeps
  running with the built-in defaults.
* No network, no Dehacked, no demo recording beyond what `doomfeatures.h`
  enables.
