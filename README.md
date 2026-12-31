# Wall-E AI 固件 · 小智 v2.7.0 移植版

[English](README.en.md) | 简体中文

把 Huy Vector 的 Wall-E AI 桌面机器人固件从原版 v2.4.0 移植升级到小智（xiaozhi-esp32）v2.7.0，板型 `mochan-v2`。刷完直接用：唤醒词「Hi Wall-E」、语音对话、眼睛动画、对话文字、履带电机控制（MCP 工具）、拍照预览，并新增本地网页 OTA 升级。

## 固件包怎么用

Release 里有两个包，同一次编译的产物，用途不同：

| 文件 | 用途 |
|---|---|
| `wall-e-v2.7.0-full.bin` | 完整包，USB 线刷，刷机地址 `0x0` |
| `wall-e-v2.7.0-ota.bin` | OTA 包，程序本体，本地网页无线升级上传 |

### 线刷（第一次刷 / 救砖）

用 Chrome/Edge 网页刷机工具（如 ESP Web Tools）或 esptool，把完整包刷到 `0x0`：

```sh
python3 -m esptool --chip esp32s3 write-flash 0x0 wall-e-v2.7.0-full.bin
```

刷完重新配网，并在小智后台重新绑定设备（见下）。

### 配网与绑定

1. 开机后按屏幕提示：手机连接设备热点，浏览器打开 `192.168.4.1`，选择家里 Wi-Fi 输入密码。
2. 联网后屏幕显示绑定码，到小智后台（xiaozhi.me）添加设备绑定。
3. 人设、音色、模型在小智后台配置；电机工具说明写死在固件里。

换 Wi-Fi：重启后开机阶段单击 BOOT 键进配网模式；旧 Wi-Fi 不存在时约 60 秒后自动进配网。

### 本地 OTA 升级（之后升级不用插线）

1. 长按 BOOT 键 2 秒，屏幕全屏显示「OTA升级」和地址，如 `http://192.168.x.x/`。
2. 手机/电脑连同一局域网，浏览器打开该地址，选择 `wall-e-v2.7.0-ota.bin` 上传。
3. 手机和设备屏幕都实时显示百分比和已传/总大小；上传中不要切换应用、不要断电。
4. 校验通过后自动切换重启；失败不切换，仍是旧版本。再长按 BOOT 可退出；5 分钟没打开网页自动关闭。

注意：OTA 包最大约 2.94MB（OTA 分区大小），完整包不能走 OTA。

### 按键

- 单击 BOOT：开机阶段进配网；平时开始/结束对话。
- 长按 BOOT 2 秒：开关本地 OTA 升级页。
- 唤醒词：「Hi Wall-E」。

## 源码怎么用

### 环境

- ESP-IDF `release/v6.1`（最低 v6.0.1，5.x 不支持）
- 目标芯片 ESP32-S3，8MB Flash

### 一键构建

```sh
source /path/to/esp-idf/export.sh
./build.sh
```

产物在 `dist/`：`wall-e-v2.7.0-full.bin`（线刷）和 `wall-e-v2.7.0-ota.bin`（OTA）。

等价手动命令：

```sh
python3 scripts/build.py mochan-v2 --name mochan-v2
# app 镜像在 build/xiaozhi.bin，完整包由 build.sh 用 esptool merge-bin 打包
```

### 代码位置

- 板级代码：`main/boards/mochan-v2/`（`mochan_v2.cc` 板初始化、`motor_controller.*` 电机与 MCP 工具、`local_ota.*` 本地 OTA、`config.h` 引脚、`config.json` 构建配置）
- 板型注册：`main/Kconfig.projbuild` 的 `BOARD_TYPE_MOCHAN_V2`、`main/CMakeLists.txt` 的 mochan-v2 分支
- 分区表：`partitions/v2/8m.csv`（双 OTA 分区各 3.0MB + assets 2MB@0x600000）
- 素材包：`assets/assets-merged.bin`（字体 + 唤醒词模型 + 眼睛动画），构建时由 build.sh 合入完整包

改引脚改 `config.h`，改电机逻辑改 `motor_controller.cc`，改 OTA 行为改 `local_ota.cc`。

## 实测设备参考

以下为本固件实测通过的硬件（作者标准接线）：

- 主控：Seeed XIAO ESP32-S3 Sense，ESP32-S3，8MB Flash + 8MB PSRAM，原生 USB
- 摄像头：OV3660（Sense 扩展板）
- 麦克风：Sense 扩展板 PDM 麦克风
- 显示：1.54 寸 ST7789 240×240 SPI
- 功放：MAX98357A（I2S）
- 电机驱动：Mini L298N，双直流减速电机（履带）
- Wi-Fi：仅支持 2.4GHz（不支持 5GHz），配网时请连接 2.4GHz 网络

### 引脚表

XIAO 标号与 GPIO：D0=1 D1=2 D2=3 D3=4 D4=5 D5=6 D6=43 D7=44 D8=7 D9=8 D10=9

| 功能 | 接线 |
|---|---|
| 显示 ST7789 | SCL=D10(GPIO9)，SDA=D9(GPIO8)，RST=D8(GPIO7)，DC=D7(GPIO44)，CS 接 GND，BL 接 3V3，VCC=3V3 |
| 功放 MAX98357A | DIN=D4(GPIO5)，BCLK=D5(GPIO6)，LRC=D6(GPIO43)，VIN=3V3 |
| 电机 Mini L298N | IN1=D3(GPIO4)，IN2=D2(GPIO3)，IN3=D1(GPIO2)，IN4=D0(GPIO1)；Motor A（IN1/IN2）=左轮，Motor B（IN3/IN4）=右轮 |
| PDM 麦克风 | CLK=GPIO42，DATA=GPIO41（Sense 扩展板） |
| 摄像头 OV3660 | XCLK=10，PCLK=13，VSYNC=38，HREF=47，SIOD=40，SIOC=39，D0–D7=15/17/18/16/14/12/11/48（Sense 扩展板） |
| BOOT 按键 | GPIO0 |
| 板载 LED | GPIO21 |

显示参数与原版对齐：SPI2、mode 3、20MHz、invert=true。

## 素材来源说明

`assets/assets-merged.bin` 为合并素材包：新版字体（font_noto_sans_common_16_4）+ 原版唤醒词模型（srmodels，「Hi Wall-E」）+ 原版眼睛动画 GIF。眼睛动画与唤醒词模型来自作者 Huy Vector 原版 v2.4.0 固件提取，版权归作者所有，本仓库仅为让同款硬件可直接使用而随附；如作者要求移除将立即处理。

## 致谢

- 硬件与原版固件：[Huy Vector](https://www.huyvector.org/robots-kinetic/wall-e-ai)，刷机页 https://huyvector.github.io/wall-e-ai-installer/
- 上游固件：[小智 xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)（v2.7.0），上游原始 README 见 [README.upstream.md](README.upstream.md)

## 协议

MIT，见 [LICENSE](LICENSE)（与上游一致；素材包中作者素材除外，见上）。
