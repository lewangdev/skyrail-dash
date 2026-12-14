# 云桥疾跑 · Skyrail Dash

[English guide](README.en.md)

<img align="right" width="240" src="assets/skyrail-dash.gif" alt="电脑模拟画面。橘猫在云海栈桥上越过矮栏，从横梁下滑过。">

夕阳落进云海，橘猫背着小挎包，沿着浮空栈桥一路加速。在三条跑道之间追着金币跑，看看这一趟能跑多远。游戏离线运行，无需配网。

## 怎么玩

1. 在标题页看到「体感模式」后，按确定开跑。用平常握持的姿势拿稳设备，看到绿色对勾和「校准完成」后，等倒数结束再转向。
2. 左右倾斜切到两侧，回正就回到中间。跟着金币走，遇到石像提前换道。
3. 靠近红色矮栏时按上键跳过，靠近青色横梁时按下键滑过去。留意画面上方的动作提示。
4. 攒满 12 枚金币能得到一层护盾，抵挡一次撞击。护盾用掉后可以继续攒。撞倒后按确定再跑，游戏会记住最远距离。

<br clear="right">

有体感传感器的设备默认使用体感模式，可在标题、暂停和结算时按上键或下键切换模式。暂停后按确定会重新校准。想变换握姿时，先暂停，再用新的姿势继续。

| 模式 | 左右换道 | 跳跃与滑铲 | 暂停 |
| --- | --- | --- | --- |
| 体感 | 左右倾斜，回正居中 | 上键跳，下键滑 | 按确定 |
| 按键 | 上键向左，下键向右，每次一格 | 在合适的时机按确定，依当前目标跑道的障碍自动选择动作 | 长按确定 |

没有传感器也可以玩。如果一直在晃动，4 秒内没有完成校准，或跑动中持续收不到有效读数，游戏会暂停并切到按键模式。按确定即可用按键继续。体感可用后，也可以在暂停页按上键或下键选回体感再试。

## 游戏设置

在标题、暂停或结算页**长按下键约半秒**打开设置。短按确定切换项目，按上键增加、下键减少。**长按确定**保存并返回，重启后沿用已保存的设置。

- 屏幕亮度可调至 10%–100%，默认 80%，调整时即时预览。
- 游戏音量可调至 0%–100%，默认 70%，调整时会试听。选 0% 静音。
- 无操作 15 秒、30 秒、1 分钟、2 分钟或 5 分钟后自动息屏，默认 1 分钟，也可选常亮。倒计时和跑动期间保持亮屏，下键仍用于滑铲或换道。

息屏后按上、下或确定键唤醒，第一次按键只负责亮屏。保存失败时可再次长按确定重试。如果仍然失败，将返回游戏，本次更改仅在当前运行期间生效。

运行 `./tools/preview_settings.sh` 可用 C 编译器和 FFmpeg 在 `build/settings/` 生成设置页预览。

## 声音

在标题页、暂停页或结算页**长按上键约半秒**，可在开声与静音间切换。看左上角的小喇叭，出现红叉就是静音。短按上下键仍可切换操作模式。快捷静音在本次开机内有效。重启时恢复最后在设置页保存的音量。

连续拾取金币会听到四个递升的音符。跳跃时音高上扬，滑铲时有短促的风声。护盾蓄满和挡住撞击各有提示。倒数、起跑、暂停、摔倒和刷新纪录也有独立音效。

## 电脑预览与验证

在 macOS 或 Linux 上使用 Bash、Python 3.9+ 和 C11 编译器。预览还需要支持 AddressSanitizer、UBSan 的编译器和带 libx264 的 FFmpeg。

```sh
./tools/validate.sh --static
./tools/preview_dash.sh
```

预览脚本用固件的游戏逻辑和绘图代码在电脑上模拟操作。它先对比 7,000 帧分块刷新与整屏绘制的像素，再输出带同步音效的 `build/skyrail-dash.mp4`、单独的音效试听 `build/skyrail-sounds.wav`、无声动图 `build/skyrail-dash.gif` 和 `build/contact.png`。预览按每秒 40 帧模拟，GIF 采样为每秒 20 帧。实际帧率由设备在连续跑动 10 秒后通过串口报告。

## 构建固件

目标为 FoloToy AI Passport，ESP32-C3，8 MB Flash。使用 ESP-IDF 5.5.3，可先激活环境，或设置 `AI_PASSPORT_IDF_ROOT` 指向安装目录。默认查找 `$HOME/esp/esp-idf-v5.5.3`。

```sh
./tools/build_dash.sh
```

脚本会运行主机测试、编译、校验分区和完整固件。合并镜像位于 `build/FoloToy-AI-Passport-full.bin`，配套的 ELF、MAP 和校验清单位于 `build/firmware/<sha256>/`。

默认构建为中文。要生成英文界面、操作提示和设备日志，可以用下面的命令。英文固件位于 `build/en/FoloToy-AI-Passport-full.bin`，调试归档和预览也保存在 `build/en/`，与中文版分开。

```sh
SKYRAIL_LANG=en ./tools/validate.sh --static
SKYRAIL_LANG=en ./tools/preview_dash.sh
SKYRAIL_LANG=en ./tools/build_dash.sh
```

**写入完整镜像会替换设备上的玩法，并可能重置设置和纪录。** 确认目标设备并按需备份后，在已激活 ESP-IDF 的终端中查看串口。将下方的 PORT 换成目标串口名。地址 0x0 只用于完整镜像。

```sh
python -m serial.tools.list_ports -v
python -m esptool --chip esp32c3 --port PORT --baud 460800 write_flash 0x0 build/FoloToy-AI-Passport-full.bin
```

## 代码与美术

- [赛道与判定](main/game.c) 以不超过 10 毫秒的步长更新位置。金币路线在连续两排之间最多横跨一条跑道。个人纪录只在跑完并刷新纪录时写入。
- [体感](main/tilt.c) 用重力方向换道。读取 [QMI8658A](components/bsp/src/bsp_motion.c) 的三轴加速度，不依赖陀螺仪启动。驱动检查采样时间戳，再由 [连接状态判断](main/motion_link.h) 确认连续三次重力读数可信。每局与每次恢复使用独立的 224 毫秒稳定窗口校准，换道和回中采用不同阈值。启动时看到 `Motion: QMI8658A gravity ready` 代表已经读到有效数据。每 5 秒输出的 IMU 累计统计可用于检查有效重力读数、重复帧、跨帧重试、总线错误和重连。
- [音效](main/sfx.c) 使用四声部定点合成器，按 [游戏状态的变化](main/cues.c) 触发。独立的 [播放任务](main/speaker.c) 按 5 毫秒分块送出 16 kHz 单声道音频。仅使用扬声器输出，不采集麦克风。无声时播放任务阻塞等待下个事件。
- [绘图](main/paint.c) 直接生成 240 × 320 的 RGB565 画面，透视投影桥面、障碍和金币。两块 16 行的 DMA 像素缓冲区共占 15 KiB，无需 LVGL 或 PSRAM。
- [像素素材](main/sky_art.inc) 已随源码提供。修改 [背景与文字](tools/sky_art.py)、[橘猫](tools/runner_art.py) 或 [障碍](tools/track_art.py) 后，用安装了 Pillow 的 Python 运行 `python3 -B tools/sky_art.py`。设置 `DASH_FONT_DIR` 指向包含 SourceHanSansCN-Heavy.otf 和 SourceHanSansCN-Medium.otf 的目录，默认使用 `~/Library/Fonts`。用 `python3 -B tools/sky_art.py --en` 可单独生成[英文文字素材](main/sky_labels_en.inc)。正常编译无需安装字体。

## 来源与许可

沿用 [FoloToy AI Passport](https://github.com/FoloToy/ai-passport) 的板级支持包，以及 [Pelican Bike Challenge](https://github.com/FoloToy/pelican-bike-challenge) 和 [Windbell Village](https://github.com/lewangdev/windbell-village) 的直接绘屏与体感驱动基础。保留上游 [MIT 许可](LICENSE)。
