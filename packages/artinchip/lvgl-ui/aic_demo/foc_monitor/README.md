# FOC Monitor 鈥?鍙岃矾 FOC 鐩戞帶灞?
闈㈠悜 AT32F435 `FOC_FAN` 鍙岀數鏈洪┍鍔ㄦ澘鐨勬墜鎸?宓屽叆寮忕洃鎺х粓绔紝杩愯鍦?ArtInChip D13x + Luban-Lite RT-Thread + LVGL 9.1 涓娿€?
## 1. 鍔熻兘

| 椤甸潰 | 鍐呭 |
|------|------|
| 浠〃鐩?| 鍙岀數鏈鸿浆閫?鐩爣/杞煩鐢垫祦/鍔熺巼/鐢佃搴︺€佺姸鎬佷笌鏁呴殰銆佹瘝绾?鐢垫簮/12V/娓╁害銆佸揩閫熷惎鍋?|
| 鍙傛暟 | 璇诲彇 AT32 鐨勫叏閮?80 涓弬鏁帮紙鏉跨骇 / M1 / M2 / 绯荤粺锛夛紝鍒嗙粍绛涢€夈€佹暟鍊?鏋氫妇缂栬緫銆佸啓 Flash銆侀噸杞姐€佹仮澶嶅嚭鍘?|
| 绀烘尝鍣?| 16 璺彲閫夊疄鏃舵尝褰紙20 Hz 鍘嗗彶锛?/2/5/10/30 s 鏃跺熀锛夛紝浠ュ強 2 kHz 鐨?256 鐐归珮閫熸崟鑾凤紙涓夌浉鐢垫祦 / Iq / 瑙掑害锛?|
| 鎺у埗 | 7 绉嶆帶鍒舵ā寮忥紙IF/VF/婊戣/DQ/鐢垫祦/閫熷害/浣嶇疆锛夈€侀€熷害/杞煩/浣嶇疆鐩爣銆佹柟鍚戙€佸惎鍋溿€佹竻鏁呴殰銆佸師鍦颁繚鎸?|
| 鑷 | 閫氫俊/鏉跨骇/妯℃嫙鍓嶇/鐢垫祦闆剁偣/卤Id/ Iq 瀹氳/寮€鐜竴杞?缂栫爜鍣ㄩ湇灏?鍏?9 姝ワ紝甯﹀姩鎬佺數鏈哄墫闈㈠浘銆佽浆瀛愪綅缃€佹棆杞柟鍚戙€佹墖鍖轰笌瀹炴祴鍊?|
| 璁剧疆 | 浜害銆佷紤鐪犮€?/90/180/270 鏂瑰悜銆佸瓧鍙枫€? 濂椾富棰樸€? 绉嶈瑷€銆佹尝鐗圭巼銆佸弬鏁板浐鍖栥€佸叧浜?|
| 寮€鏈?LOGO | 鐭㈤噺缁樺埗鐨勫弻鐜?FOC 鍔ㄧ敾 + 杩涘害 + 鑳屽厜娓愪寒锛屽彲鐐瑰嚮璺宠繃 |

### 鍔ㄧ敾

- 椤甸潰鍒囨崲锛氭棫椤?170 ms 闈炵嚎鎬ф笎闅愶紱鏂伴〉鏁翠綋娣″叆锛屽瓙鎺т欢鎸?22 ms 闂撮殧閫愪竴
  鈥滀笂绉?+ 娓愭樉鈥濓紝浣跨敤鑷畾涔?cubic-bezier(0.16, 1, 0.30, 1)銆?- 瀵艰埅娲诲姩鎸囩ず鍧楀湪 230 ms 鍐呬互 ease-out 婊戝姩/缂╂斁銆?- 杞€熻〃銆佽浆瀛愩€佺數娴佺煝閲忋€丩OGO 鍧囦互 33 ms 瀹氭椂鍣ㄦ彃鍊笺€?- Toast 浠庡簳閮ㄤ笂娴?+ 瓒呰皟鍥炲脊锛涙寜閽寜涓嬬缉鏀俱€?
## 2. 纭欢杩炴帴

- 灞忓箷渚э細D13x UART7
  - `PB.10` 鈫?UART7_TX锛堟帴 AT32 `PB.11` USART3_RX锛?  - `PB.11` 鈫?UART7_RX锛堟帴 AT32 `PB.10` USART3_TX锛?  - GND 鍏卞湴
- 115200 8N1锛屽崗璁笌 `FOC_FAN/User/src/foc_proto.c` 鐨?v11 瀹屽叏涓€鑷?  锛坄A5 5A | len | type | seq | payload | CRC16/CCITT-FALSE`锛夈€?- 鐩戞帶灞忔槸涓荤珯锛歅ING 寤洪摼 鈫?鎵撳紑 50 ms 閬ユ祴娴?鈫?鎷夊彇 80 涓弬鏁版弿杩板拰鍊?鈫?  鍛ㄦ湡鎬ц鍙栧弽棣?妯℃嫙鍓嶇銆傛墍鏈夊懡浠ゅ潎甯﹁秴鏃堕噸鍙戯紝鏂嚎鑷姩閲嶈繛銆?
### 灞忓箷

- 榛樿锛?00脳480 RGB 闈㈡澘锛岃繍琛屾椂鏃嬭浆 90掳 寰楀埌 **480脳800 绔栧睆**銆?- UI 瀹屽叏鎸?`lv_display_get_horizontal/vertical_resolution()` 鑷€傚簲锛?  1024脳600銆?00脳1024銆?00脳480 鍧囧彲鐩存帴浣跨敤锛涙柟鍚戝彲鍦ㄨ缃腑鍒囨崲 0/90/180/270銆?- 1024脳600 闈㈡澘鍙渶鎸?SDK 鏂瑰紡淇敼 panel/defconfig 鐨?RGB 鏃跺簭锛孶I 鏃犻渶鏀瑰姩銆?
## 3. 鏋勫缓

```bash
cd FOC_FAN/..                 # Luban-Lite 鏍圭洰褰?scons --apply-def=d13x_motor-monitor_rt-thread_hello_defconfig
scons -j8
```

闀滃儚杈撳嚭锛?
```
output/d13x_motor-monitor_rt-thread_hello/images/d13x_motor-monitor_v1.0.0.img
```

Kconfig 閫夋嫨锛歚ArtInChip LVGL demo 鈫?LVGL FOC dual motor monitor`
锛坄CONFIG_AIC_LVGL_FOC_MONITOR`锛夈€傝閫夐」浼氳嚜鍔ㄩ€変腑 `LPKG_USING_FREETYPE`銆?
瀛椾綋璧勬簮 `assets/font/Droid.ttf`锛?.0 MB锛変細鐢?SConscript 瀹夎鍒?`/rodata/font/`锛岃鐩栬嫳/绠€/绻?鏃?闊?淇?娉?鎰忎互鍙婃媺涓佹墿灞曞瓧绗︺€?
## 4. 鐢ㄦ埛璁剧疆鎸佷箙鍖?
`/data/user_settings.txt`锛岀函鏂囨湰銆佸彲鎵嬪伐淇敼锛?
```ini
version=1
lang=1            # 0 English 1 绠€浣?2 绻侀珨 3 鏃ユ湰瑾?4 頃滉淡鞏?5 袪褍褋褋泻懈泄 6 Fran莽ais 7 Italiano
theme=0           # 0 Midnight 1 Light 2 Ocean 3 Forest 4 Sunset 5 Violet
font=1            # 0 small 1 normal 2 large
orient=1          # 0/90/180/270 -> 0/1/2/3
brightness=80     # 10..100
sleep=60          # 绉掞紝0 = 涓嶄紤鐪?logo=1
last_page=0       # 0..5
baud=4            # 0..7 -> 9600..921600
scope_mode=0      # 0 live 1 capture
scope_mask=0x0003 # 16 璺ず娉㈠櫒閫氶亾浣嶆帺鐮?```

淇敼鍚?700 ms 闃叉姈鍐欏叆锛堜复鏃舵枃浠?+ rename锛屽け璐ユ椂鍥為€€瑕嗙洊锛夛紝棣栨鍚姩鑷姩鐢熸垚銆?
## 5. 鐩綍缁撴瀯

```
foc_monitor/
鈹溾攢鈹€ foc_monitor.c         UI 澶栧３銆佸紑鏈?LOGO銆佸鑸€侀〉闈㈣浆鍦恒€佷紤鐪犮€乀oast
鈹溾攢鈹€ foc_monitor.h
鈹溾攢鈹€ lv_conf_custom.h      FreeType / Montserrat 绗﹀彿瀛椾綋 / 鍥惧儚缂撳瓨
鈹溾攢鈹€ SConscript
鈹溾攢鈹€ assets/font/          Droid.ttf
鈹溾攢鈹€ core/
鈹?  鈹溾攢鈹€ fm_types.h        閬ユ祴/鍙嶉/鍙傛暟/鏁呴殰绛夊叡浜粨鏋?鈹?  鈹溾攢鈹€ fm_i18n.[ch]      8 璇█瀛楃涓茶〃
鈹?  鈹溾攢鈹€ fm_settings.[ch]  /data/user_settings.txt + 鑳屽厜 PWM
鈹?  鈹溾攢鈹€ fm_theme.[ch]     6 濂楅厤鑹蹭笌閫氱敤鏍峰紡
鈹?  鈹溾攢鈹€ fm_font.[ch]      FreeType 瀛楀彿绠＄悊
鈹?  鈹溾攢鈹€ fm_model.[ch]     绾跨▼瀹夊叏瀹炴椂妯″瀷 / 鍙傛暟缂撳瓨 / 鎹曡幏缂撳啿
鈹?  鈹溾攢鈹€ fm_util.[ch]      鏍煎紡鍖栧拰鏉傞」
鈹?  鈹斺攢鈹€ fm_param_ids.h    AT32 鍙傛暟 ID
鈹溾攢鈹€ comm/
鈹?  鈹溾攢鈹€ fm_proto.[ch]     CRC銆佺粍甯с€佸閲忚В鏋愩€佽В鐮?鈹?  鈹斺攢鈹€ fm_link.[ch]      UART7 绾跨▼銆佽姹傞槦鍒椼€佽秴鏃堕噸璇曘€佽嚜鍔ㄩ噸杩炪€佸弬鏁版媺鍙栥€佹崟鑾?鈹斺攢鈹€ ui/
    鈹溾攢鈹€ fm_ui.h / fm_pages.[ch] / fm_pages.h
    鈹溾攢鈹€ fm_widgets.[ch]   鍗＄墖/鎸夐挳/鍒嗘/瀵硅瘽妗?鍙傛暟缂栬緫鍣?鏋氫妇
    鈹溾攢鈹€ fm_gauge.[ch]     鑷粯杞€熻〃
    鈹溾攢鈹€ fm_motor_view.[ch] 鑷粯鐢垫満鍓栭潰锛堝畾瀛?杞瓙/纾佸満/鎵囧尯锛?    鈹溾攢鈹€ fm_graph.[ch]     澶氶€氶亾娉㈠舰鎺т欢
    鈹溾攢鈹€ fm_logo.[ch]      鐭㈤噺 LOGO
    鈹溾攢鈹€ page_dashboard.c / page_params.c / page_scope.c
    鈹溾攢鈹€ page_control.c / page_selftest.c / page_settings.c / page_about.c
```

## 6. 宸茬煡绾︽潫

- 鑷浼氱湡瀹為┍鍔ㄧ數鏈猴細蹇呴』绌鸿浇/鍙嚜鐢辫浆鍔紝骞朵繚鎸佸畨鍏ㄨ窛绂伙紱闅忔椂鍙?Abort銆?- 鍙傛暟鍐欏叆 Flash 鍓嶈鍏堝仠姝袱鍙扮數鏈猴紙鍥轰欢浼氭嫆缁濆苟鎻愮ず锛夈€?- 淇敼娉㈢壒鐜囧悗锛孉T32 渚?`baud_code` 涔熷繀椤讳竴鑷达紝鍚﹀垯閾捐矾鏂紑銆?- 鏃犺Е鎽稿睆鏃舵墍鏈変氦浜掍笉鍙敤锛屼絾閬ユ祴椤甸潰浠嶅彲鏄剧ず銆?
## 7. 榛戝睆鎺掓煡锛堝彧鏈夎儗鍏夛級

1. 纭鍥轰欢纭疄缂栬瘧鐨勬槸 FOC 鐩戞帶锛岃€屼笉鏄?LVGL music demo锛?
   ```ini
   CONFIG_AIC_LVGL_FOC_MONITOR=y
   # CONFIG_AIC_LVGL_MUSIC_DEMO is not set
   ```

   鍚姩鏃ュ織搴斿嚭鐜?`foc_monitor: ui_init`銆乣foc_monitor: fonts ready`銆?   `foc_monitor: display 480 x 800`銆乣foc_monitor: splash 480x800`銆?   鑻ュ畬鍏ㄦ病鏈夎繖浜涜锛岃鏄?UI 娌℃湁琚摼鎺?璋冪敤銆?
2. 杩愯鏃?0/90/180/270 鏃嬭浆蹇呴』寮€鍚細

   ```ini
   CONFIG_LV_DISPLAY_ROTATE_EN=y
   CONFIG_LV_ROTATE_0=y
   ```

   璇ラ€夐」浼氳 `lv_port_disp_init()` 鍒濆鍖栨樉绀哄悓姝ョ嚎绋嬪苟鍒嗛厤鏃嬭浆鐢ㄧ殑
   draw buffer锛涙湭寮€鍚€屼唬鐮佽皟鐢?`lv_port_disp_set_rotation()` 鏃讹紝棣栨
   flush 浼氱瓑寰呮湭鍒濆鍖栫殑鍚屾閲忥紝琛ㄧ幇涓哄彧鏈夎儗鍏夈€?
3. LVGL 绾跨▼鏍堝缓璁?16 KB锛團reeType + 椤甸潰鍒涘缓锛夛細

   ```ini
   CONFIG_LPKG_LVGL_THREAD_STACK_SIZE=16384
   ```

4. 鑻ヤ粛榛戝睆锛屾煡鐪嬫棩蹇椾腑鏄惁鏈夛細

   - `create draw buffer failed`锛欳MA/PSRAM 涓嶈冻銆?   - `set rotation failed`锛氭樉绀洪┍鍔ㄦ湭鍒濆鍖栥€?   - `freetype ... failed`锛氬瓧浣撹矾寰勬垨 /rodata 鎸傝浇闂銆?   - HardFault/鏍堟孩鍑哄洖婧€?
   鍙复鏃舵妸 `/data/user_settings.txt` 鐨?`orient` 鏀逛负 `0`銆乣font=0` 鍋氬鐓с€?


