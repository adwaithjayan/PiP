# Pip Zero 1.1

An original OLED pet and XiaoZhi voice assistant for the Waveshare ESP32-S3-Zero with 4 MB flash, 2 MB PSRAM and a 128 × 64 SSD1306.

![A preview rendered by Pip's OLED drawing code](tools/pip-installer/Pip.gif)

**[Wiring, installation, controls and build instructions](main/boards/pip-zero/README.md)**

Use the Pip kit's **Install-Pip.html** in desktop Chrome or Edge for USB installation. Select Save backup. An exact match for the released Pip 1.0 or 1.1 image enables Update Pip, which preserves device settings. A full install clears them. The source archive contains the installer builder in [tools/pip-installer](tools/pip-installer). The inherited `web/` directory and links in older documentation refer to another firmware.

- **RGB lighting** uses the built-in WS2812 on GPIO21. Hold Volume − to cycle through Mood, Status and Off. A second, optional WS2812B on GPIO13 can mirror it.
- **Pet only** runs touch reactions, motion, naps, a five-minute timer and a local mic playback test. Hold the external Talk button on GPIO1 during reset.
- **Voice chat** uses local “Hi ESP” detection and XiaoZhi online. Reset with Talk released for Wi-Fi setup and pairing.

## Build Pip

With an exported ESP-IDF release/v6.1 environment, run the following from this directory.

```sh
python scripts/build.py pip-zero --name pip-zero-096 --language en-US --wake-word hiesp
cd tools/pip-installer
npm ci
npm run build
```

The outputs are `build/merged-binary.bin` for offset 0x0 and `tools/pip-installer/out/Install-Pip.html`. The Web Serial installer is self-contained.

Read the [original XiaoZhi documentation](README_upstream.md) and [parent fork documentation in Vietnamese](README_fork_vi.md) for background. The firmware is based on [KhanhDev54's S3-Zero fork](https://github.com/KhanhDev54/xiaozhi-s3zero-oled-vn) of [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32). See [LICENSE](LICENSE).

This is a first build for hardware testing. Flashing, power, audio, sensors and cloud pairing need verification on a physical board.
