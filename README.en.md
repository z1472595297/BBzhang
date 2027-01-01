# Wall-E Robot Firmware (Xiaozhi v2.8.1 / mochan-v2)

Wall-E robot firmware based on Xiaozhi ESP32 (xiaozhi-esp32) v2.8.1, board type `mochan-v2`. Hardware: Seeed XIAO ESP32-S3 Sense (8MB Flash + 8MB PSRAM), ST7789 240x240 display, MAX98357 amplifier, Mini L298N dual motor driver. fix5 fixes the wake-word crash and runs stably; future updates follow Xiaozhi upstream releases.

## Firmware files

| File | Purpose | Flash address |
|---|---|---|
| `wall-e-v2.8.1-mochan-fix5.bin` | Full image (bootloader + partition table + app + assets), wired flashing | `0x0` |
| `wall-e-v2.8.1-ota-app-fix4.bin` | OTA app image, local OTA "flash program" entry | OTA |
| `assets-bundlefs-v3-fix5.bin` | BundleFS v3 asset pack (wake model / font / eye animations / skin), flash alone or via local OTA "flash assets" | `0x600000` |

SHA256: full `2be626fa900c9290d31c0dad3443fa1035abc3b3181362bed70bd575adb019f5`; OTA `808bdf095aea4507b16408c9167851d008c23d6aa4a9a07b2d2ee66f0dca0ce0`; assets `acf788a0831d35370a2be5d2c15ec91e120a357d3399c3094752d5ecb3dd7db5`.

## Flashing

- Wired: flash the full image at `0x0` with esptool or a GUI flasher.
- Assets only: flash the asset pack at `0x600000`; the program stays untouched.
- Local OTA: the device exposes two entries, "flash program" and "flash assets", for the OTA image and asset pack respectively.
- Rollback: flash an older full image at `0x0`.

## Usage

- Provisioning: follow the on-screen prompts, join the device hotspot with your phone, open `192.168.4.1`, pick your 2.4GHz Wi-Fi (5GHz not supported) and enter the password. Once online the screen shows a binding code; add the device in the Xiaozhi console (xiaozhi.me). Persona, voice and model are configured there. To change Wi-Fi, single-click BOOT during boot to re-enter provisioning; if the old network is gone it enters provisioning automatically after ~60s.
- Wake word: say "Hi Wall-E" (stock WakeNet model `wn9_hiwalle_tts2`).
- Button: single-click BOOT during boot for provisioning, otherwise start/end a conversation; hold BOOT 2s to toggle the local OTA page (full-screen address, auto-closes after 5 min unused; do not switch apps or cut power while uploading).

## Building from source

Toolchain: ESP-IDF release/v6.1. After cloning ESP-IDF and installing tools:

```bash
. $IDF_PATH/export.sh
./build.sh
```

Outputs land in `dist/`: full image (flash at 0x0), OTA app image, and the BundleFS asset pack. Equivalent manual steps: `python3 scripts/build.py mochan-v2 --name mochan-v2` for the app, `python3 scripts/pack_bundlefs_assets.py` for assets, then merge with esptool merge-bin (see build.sh).

`sdkconfig` already contains the mochan-v2 configuration (wake word `Hi Wall-E` / `wn9_hiwalle_tts2`). Pack assets with `scripts/pack_bundlefs_assets.py` (fixed version: strips the legacy ZZ entry prefix and uses the complete 291053-byte srmodels without truncation); asset sources live in `assets-extracted/`.

## Code layout

- Board: `main/boards/mochan-v2/` (display/audio/motor pins and init)
- Assets: `main/assets/` (BundleFS mount and apply)
- Partitions: `partitions/` (8MB: ota_0/ota_1 0x2f0000 each, assets 2MB at 0x600000)

## Pin map

| Function | Pins |
|---|---|
| Display SCL / SDA | GPIO9 / GPIO8 |
| Display RST / DC | GPIO7 / GPIO44 (CS unconnected, SPI mode 3, 20MHz, invert on) |
| Amplifier DIN / BCLK / LRC | GPIO5 / GPIO6 / GPIO43 |
| Motors IN1 / IN2 / IN3 / IN4 | GPIO4 / GPIO3 / GPIO2 / GPIO1 |

## Credits

Assets and design reference Huy Vector's Wall-E project; upstream is Xiaozhi xiaozhi-esp32. Future updates follow Xiaozhi upstream, adapting the board support and asset packing script as needed.
