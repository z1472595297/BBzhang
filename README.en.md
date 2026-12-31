# Wall-E AI Firmware (Xiaozhi v2.7.0 Port)

English | [简体中文](README.md)

A port of Huy Vector's Wall-E AI desktop robot firmware from the stock v2.4.0 to Xiaozhi (xiaozhi-esp32) v2.7.0, board type `mochan-v2`. Flash and go: "Hi Wall-E" wake word, voice chat, animated eyes, on-screen chat text, track motor control (MCP tools), camera preview, plus a built-in local web OTA updater.

## Using the firmware packages

The release contains two packages from the same build, for different purposes:

| File | Purpose |
|---|---|
| `wall-e-v2.7.0-full.bin` | Full image, USB flashing at address `0x0` |
| `wall-e-v2.7.0-ota.bin` | OTA image (app only), uploaded via the local OTA web page |

### USB flashing (first install / recovery)

Flash the full image at `0x0` with a web flasher (e.g. ESP Web Tools in Chrome/Edge) or esptool:

```sh
python3 -m esptool --chip esp32s3 write-flash 0x0 wall-e-v2.7.0-full.bin
```

After flashing, redo Wi-Fi provisioning and bind the device in the Xiaozhi console (below).

### Wi-Fi provisioning and binding

1. Follow the screen: join the device hotspot with your phone, open `192.168.4.1`, pick your Wi-Fi and enter the password.
2. Once online, the screen shows a binding code; add the device in the Xiaozhi console (xiaozhi.me).
3. Persona, voice and model are configured in the Xiaozhi console; motor tool descriptions are built into the firmware.

Changing Wi-Fi: single-click BOOT during boot to enter provisioning; if the old network is gone, provisioning starts automatically after ~60 seconds.

### Local OTA update (no cable needed afterwards)

1. Hold BOOT for 2 seconds; the screen shows "OTA升级" and an address such as `http://192.168.x.x/`.
2. On the same LAN, open that address in a browser and upload `wall-e-v2.7.0-ota.bin`.
3. Both the phone and the device screen show live percentage and transferred/total size; don't switch apps or cut power during upload.
4. On success the device switches partition and reboots; on failure it stays on the old version. Hold BOOT again to exit; the page auto-closes after 5 minutes if never opened.

Note: the OTA image must be under ~2.94MB (OTA partition size); the full image cannot be used for OTA.

### Buttons

- Single-click BOOT: provisioning during boot; start/stop chat otherwise.
- Hold BOOT 2s: toggle the local OTA page.
- Wake word: "Hi Wall-E".

## Building from source

### Requirements

- ESP-IDF `release/v6.1` (minimum v6.0.1; 5.x not supported)
- Target ESP32-S3, 8MB flash

### One-command build

```sh
source /path/to/esp-idf/export.sh
./build.sh
```

Outputs land in `dist/`: `wall-e-v2.7.0-full.bin` (USB) and `wall-e-v2.7.0-ota.bin` (OTA).

Equivalent manual build:

```sh
python3 scripts/build.py mochan-v2 --name mochan-v2
# app image at build/xiaozhi.bin; build.sh merges the full image with esptool
```

### Code layout

- Board code: `main/boards/mochan-v2/` (`mochan_v2.cc` board init, `motor_controller.*` motors + MCP tools, `local_ota.*` local OTA, `config.h` pins, `config.json` build config)
- Board registration: `BOARD_TYPE_MOCHAN_V2` in `main/Kconfig.projbuild`, mochan-v2 branch in `main/CMakeLists.txt`
- Partition table: `partitions/v2/8m.csv` (dual 3.0MB OTA slots + 2MB assets @0x600000)
- Assets pack: `assets/assets-merged.bin` (font + wake-word model + eye animations), merged into the full image by build.sh

Change pins in `config.h`, motor logic in `motor_controller.cc`, OTA behavior in `local_ota.cc`.

## Tested hardware reference

Verified on the author's standard wiring:

- MCU: Seeed XIAO ESP32-S3 Sense, ESP32-S3, 8MB flash + 8MB PSRAM, native USB
- Camera: OV3660 (Sense expansion board)
- Microphone: PDM mic on the Sense expansion board
- Display: 1.54" ST7789 240×240 SPI
- Amplifier: MAX98357A (I2S)
- Motor driver: Mini L298N, dual DC gear motors (tracks)
- Wi-Fi: 2.4GHz only (no 5GHz support); connect to a 2.4GHz network during provisioning

### Pin map

XIAO pads to GPIO: D0=1 D1=2 D2=3 D3=4 D4=5 D5=6 D6=43 D7=44 D8=7 D9=8 D10=9

| Function | Wiring |
|---|---|
| ST7789 display | SCL=D10(GPIO9), SDA=D9(GPIO8), RST=D8(GPIO7), DC=D7(GPIO44), CS to GND, BL to 3V3, VCC=3V3 |
| MAX98357A amp | DIN=D4(GPIO5), BCLK=D5(GPIO6), LRC=D6(GPIO43), VIN=3V3 |
| Mini L298N motors | IN1=D3(GPIO4), IN2=D2(GPIO3), IN3=D1(GPIO2), IN4=D0(GPIO1); Motor A (IN1/IN2) = left track, Motor B (IN3/IN4) = right track |
| PDM microphone | CLK=GPIO42, DATA=GPIO41 (Sense board) |
| OV3660 camera | XCLK=10, PCLK=13, VSYNC=38, HREF=47, SIOD=40, SIOC=39, D0–D7=15/17/18/16/14/12/11/48 (Sense board) |
| BOOT button | GPIO0 |
| Onboard LED | GPIO21 |

Display parameters match the stock firmware: SPI2, mode 3, 20MHz, invert=true.

## Assets provenance

`assets/assets-merged.bin` is a merged assets pack: new font (font_noto_sans_common_16_4) + stock wake-word model (srmodels, "Hi Wall-E") + stock eye-animation GIFs. The eye animations and wake-word model were extracted from Huy Vector's stock v2.4.0 firmware and remain the author's copyright; they are included only so identical hardware works out of the box, and will be removed on the author's request.

## Credits

- Hardware and stock firmware: [Huy Vector](https://www.huyvector.org/robots-kinetic/wall-e-ai), installer https://huyvector.github.io/wall-e-ai-installer/
- Upstream firmware: [Xiaozhi xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) (v2.7.0); upstream README preserved as [README.upstream.md](README.upstream.md)

## License

MIT, see [LICENSE](LICENSE) (same as upstream; author's assets excluded, see above).
