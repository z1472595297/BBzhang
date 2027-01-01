# Wall-E 机器人固件（小智 v2.8.1 / mochan-v2）

基于小智 ESP32（xiaozhi-esp32）v2.8.1 的 Wall-E 机器人固件，板型 `mochan-v2`，硬件为 Seeed XIAO ESP32-S3 Sense（8MB Flash + 8MB PSRAM）+ ST7789 240x240 屏 + MAX98357 功放 + Mini L298N 双电机驱动。fix5 已修复唤醒崩溃，设备稳定运行；后续跟随小智上游升级。

## 固件包

| 文件 | 用途 | 刷写地址 |
|---|---|---|
| `wall-e-v2.8.1-mochan-fix5.bin` | 整包（bootloader+分区表+app+素材），线刷 | `0x0` |
| `wall-e-v2.8.1-ota-app-fix4.bin` | OTA 程序包，本地 OTA「刷程序」入口 | OTA |
| `assets-bundlefs-v3-fix5.bin` | BundleFS v3 素材包（唤醒模型/字体/眼睛动画/皮肤），可单独刷或本地 OTA「刷素材」 | `0x600000` |

校验（sha256）：整包 `2be626fa900c9290d31c0dad3443fa1035abc3b3181362bed70bd575adb019f5`；OTA `808bdf095aea4507b16408c9167851d008c23d6aa4a9a07b2d2ee66f0dca0ce0`；素材 `acf788a0831d35370a2be5d2c15ec91e120a357d3399c3094752d5ecb3dd7db5`。

## 刷机

- 线刷整包：esptool 或图形刷机工具选整包，地址 `0x0`。
- 只更新素材：素材包刷 `0x600000`，程序不动。
- 本地 OTA：设备进入本地 OTA 后有「刷程序 / 刷素材」双入口，分别上传 OTA 包和素材包。
- 回滚：整包刷回旧版到 `0x0` 即可。

## 使用

- 配网：开机后按屏幕提示，手机连接设备热点，浏览器打开 `192.168.4.1`，选择家里 2.4GHz Wi-Fi（不支持 5GHz）输入密码；联网后屏幕显示绑定码，到小智后台（xiaozhi.me）添加设备绑定。人设、音色、模型在小智后台配置。换 Wi-Fi：重启开机阶段单击 BOOT 进配网，旧 Wi-Fi 不存在约 60 秒后自动进配网。
- 唤醒：喊「Hi Wall-E」唤醒（原版 WakeNet 模型 `wn9_hiwalle_tts2`）。
- 按键：单击 BOOT 开机阶段进配网、平时开始/结束对话；长按 BOOT 2 秒开关本地 OTA 页（全屏显示地址，5 分钟未打开自动关闭，上传中不要切换应用或断电）。

## 源码构建

环境：ESP-IDF release/v6.1。克隆 ESP-IDF 并安装工具链后：

```bash
. $IDF_PATH/export.sh
./build.sh
```

产物在 `dist/`：整包（线刷 0x0）、OTA 程序包、BundleFS 素材包。等价手动步骤：`python3 scripts/build.py mochan-v2 --name mochan-v2` 编 app，`python3 scripts/pack_bundlefs_assets.py` 打素材，再用 esptool merge-bin 合并（见 build.sh）。

`sdkconfig` 已含 mochan-v2 配置（唤醒 `Hi Wall-E` / `wn9_hiwalle_tts2`）。素材打包用 `scripts/pack_bundlefs_assets.py`（修正版：条目去旧格式 ZZ 前缀，srmodels 用完整 291053 B 不截断），素材源在 `assets-extracted/`。

## 代码位置

- 板级：`main/boards/mochan-v2/`（显示/音频/电机引脚与初始化）
- 素材：`main/assets/`（BundleFS 挂载与应用）
- 分区表：`partitions/`（8MB：ota_0/ota_1 各 0x2f0000，assets 0x600000 起 2MB）

## 引脚表

| 功能 | 引脚 |
|---|---|
| 显示 SCL / SDA | GPIO9 / GPIO8 |
| 显示 RST / DC | GPIO7 / GPIO44（CS 不接，SPI mode 3，20MHz，invert 开） |
| 功放 DIN / BCLK / LRC | GPIO5 / GPIO6 / GPIO43 |
| 电机 IN1 / IN2 / IN3 / IN4 | GPIO4 / GPIO3 / GPIO2 / GPIO1 |

## 自定义唤醒词说明

**本版不支持小智自定义唤醒词。** 本版固定使用原版 WakeNet 模型 `wn9_hiwalle_tts2`，只能喊「Hi Wall-E」唤醒；在小智后台改唤醒词不会生效。原因是程序编译时选的是 `USE_AFE_WAKE_WORD`（WakeNet），素材包 wake Bundle 里装的是 `srmodels.bin`，没有小智自定义唤醒（XiaozhiWake 零样本模型 / MultiNet 命令词）的引擎与模型。

### 支持自定义唤醒的解决方案（二选一，需重编）

**方案 A：XiaozhiWake 零样本自定义唤醒（小智 v2.8.1 原生支持，推荐试）**

1. 板级 `main/boards/mochan-v2/config.json` 的 `sdkconfig_append` 改为 `CONFIG_USE_XIAOZHI_WAKE=y`（去掉 `CONFIG_USE_AFE_WAKE_WORD=y` 和 WakeNet 模型两行），模型选 `CONFIG_XIAOZHI_WAKE_MODEL_SMALL=y`（510KB，ESP32-S3 + PSRAM 可用，精度高于 Tiny 164KB）。
2. 素材包 wake Bundle 换成 XiaozhiWake 的 `.xzwk` 模型和默认唤醒词配置，重新打包 BundleFS 素材（改 `scripts/pack_bundlefs_assets.py` 的 wake Bundle 内容）。
3. 重编程序和素材，整包刷 `0x0`（或程序走本地 OTA「刷程序」、素材走「刷素材」）。
4. 之后唤醒词、灵敏度偏移（sensitivity_offset）和发音（pronunciation）存 NVS `xiaozhi_wake/config`，可按小智后台/配置方式改词，如改喊「瓦力」。

代价：不能与 WakeNet 并行，换模型后识别率和误唤醒需实机测试调参；不满意刷回 fix5 整包即可回滚。

**方案 B：MultiNet 命令词自定义唤醒**

1. `sdkconfig_append` 改为 `CONFIG_USE_CUSTOM_WAKE_WORD=y`，用 `CONFIG_CUSTOM_WAKE_WORD` 写拼音命令词（建议四音节以上，可设多个含近似音，如 hai wa li），`CONFIG_CUSTOM_WAKE_WORD_THRESHOLD` 调阈值（越小越灵敏）。
2. 素材包 wake Bundle 换 MultiNet mn4q8 模型（约 902KB，替代 WakeNet 的约 291KB）；2MB 素材分区塞得下需把字体从 16 号 4 位灰度降到 14 号 1 位（省约 270KB），眼睛动画和皮肤不变，总占用约 27/31 块。
3. 重编程序和素材后刷机验证。

代价：原版 WakeNet 不能并行，mn4q8 成功率低于专用 WakeNet 模型，需实测调阈值；字体小一号且无灰度。切回刷 fix5 整包或素材包。


## 致谢

素材与造型参考 Huy Vector 的 Wall-E 项目；上游为小智 xiaozhi-esp32。后续跟随小智上游版本升级，板级与素材打包脚本随之适配。
