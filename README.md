# PiP for the Waveshare ESP32-S3-Zero

PiP is a pocket pet with a 128 × 64 OLED face. Tap it for expressions, shake it for a dizzy face or use the microphone and speaker to chat with XiaoZhi. The pet, gestures, local timer and microphone test work without Wi-Fi.

**[Open PiP Studio](https://adwaithjayan.github.io/PiP/)** · [GitHub releases](https://github.com/adwaithjayan/PiP/releases)

![PiP face and RGB preview](flasher/Pip.gif)

| Choose a version in PiP Studio | Features | GitHub firmware |
| --- | --- | --- |
| [v1.1 · stable](https://adwaithjayan.github.io/PiP/?version=v1.1) | Original pet plus RGB feedback and optional case light | [Download .bin](https://github.com/adwaithjayan/PiP/releases/download/v1.1/Pip-S3-Zero.bin) |
| [v1.0 · original](https://adwaithjayan.github.io/PiP/?version=v1.0) | Ten expressions, touch, motion, timer and XiaoZhi | [Download .bin](https://github.com/adwaithjayan/PiP/releases/download/v1.0/Pip-S3-Zero.bin) |
| [v1.2.0-beta.1 · Lumi](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.1) | USB settings, personal wake phrase, swipe gestures, clock, weather and microSD | [Download .bin](https://github.com/adwaithjayan/PiP/releases/download/v1.2.0-beta.1/Pip-S3-Zero.bin) |

## Flash over USB

Use a **Waveshare ESP32-S3-Zero with 4 MB flash and 2 MB Quad PSRAM**. Other boards, including the ESP32-C6 and classic ESP32, need different firmware.

1. Open [PiP Studio](https://adwaithjayan.github.io/PiP/) in desktop Chrome or Edge. Close any serial monitor. Connect the board with a USB-C data cable.
2. Choose the version first. Studio fetches the selected image automatically when you connect. You can also choose **Use downloaded .bin** to load a GitHub release file from disk. Studio checks the SHA-256 digest and selects the matching version.
3. Click **Connect to flash**, choose the port and click **Save backup**. Keep this 4 MB file private because it can contain credentials.
4. Check the selected version and confirm. **Update PiP** preserves saved settings when the backup matches a compatible build. **Install PiP** replaces the firmware and saved settings. Keep power connected until verification completes.
5. Press RESET if needed. To enter the bootloader manually, hold the built-in BOOT button, tap RESET, then release BOOT.

For manual flashing, the merged release image starts at **0x0**. If you changed pins in the beta, power down and restore the original wiring before booting an older version.

## Default wiring

Disconnect all power before wiring. Use the printed GPIO numbers, 3.3 V signals and a common ground.

| Part | S3-Zero pins | Power and setup |
| --- | --- | --- |
| 0.96 inch I²C SSD1306, 128 × 64 | SDA 8, SCL 9 | 3V3, GND, address 0x3C or 0x3D |
| Optional MPU6050 | SDA 8, SCL 9 | Use a 3.3 V compatible module. AD0 to GND |
| TTP223 touch | OUT 12 | 3V3, GND, momentary active high |
| INMP441 | WS 2, SCK 3, SD 4 | 3V3, GND, L/R to GND |
| MAX98357A | DIN 5, BCLK 6, LRC 7 | 5 V and GND. Wire a 4 Ω, 3 W speaker only between OUT+ and OUT− |
| Normally open buttons | Talk 1, Volume + 10, Volume − 11 | Other side of each to GND |
| Built-in RGB | 21 | Available from v1.1 |
| Optional WS2812B | 13 | Through a 5 V 74AHCT125 with its output enabled, then 330 Ω in series to DIN |
| Optional second TTP223 | OUT 18 | Same as first pad, beside it. Beta only |
| Optional SPI microSD | SCK 14, MOSI 15, MISO 16, CS 17 | 3.3 V breakout with pull-ups. Beta only |

Use a stable power supply for the amplifier. Power an external strip from an adequate separate 5 V supply. Share ground and keep external 5 V isolated from USB power and GPIO. Enable the case light in USB settings on the beta or triple-press Volume − in pet-only mode on v1.1 and later. Hold Volume − for 1.5 seconds to cycle through Mood, Status and Off.

## Using PiP

- **Offline pet** — Hold the external Talk switch while resetting, then release it once the face appears. Tap for an expression, double-tap for hearts, triple-tap for a five-minute timer or hold for a nap. Hold Volume + to record and play a short microphone test. A normal reset restores network operation.
- **Voice chat** — Reset normally. Join the displayed Pip-XXXX or Lumi-XXXX hotspot with its temporary password. Open [192.168.4.1](http://192.168.4.1) and set up 2.4 GHz Wi-Fi. Pair at [xiaozhi.me](https://xiaozhi.me/) with the code on the OLED. Set the agent name and English voice there. Use **Hi ESP**, the Talk button or a double-tap. Voice conversations are processed online.

### Lumi beta

The beta has been built and tested in software. It still needs a physical S3-Zero test.

- **USB settings** — After flashing, reset normally and open **USB settings → Read from device**. Changing a GPIO swaps its current assignment. Check both, save, disconnect power and match the wiring before reconnecting. GPIO3 and 21 are fixed. GPIO19 and 20 stay available for USB. The beta supports one to eight external pixels.
- **Hey Lumi** — While paired and idle, press **Teach** and say the same phrase three times. Watch the OLED and leave a clear pause between samples. The device saves voice features locally. Personal detection is experimental, depends on the speaker and can miss a phrase or wake by mistake. **Hi ESP** remains active. Use **Forget phrase** to remove the trained pattern.
- **Affection** — Touch the first pad for about half a second and release for hearts. A single TTP223 measures contact time. Enable the second pad and sweep across both within 370 ms to detect a swipe in either direction.
- **Clock and weather** — Double-press Volume + to change screens. Set the UTC offset in minutes, save and restart. Use **Sync time** over USB if offline. Adjust the offset manually for daylight saving. Weather requires Wi-Fi and opt-in city coordinates. These go to [Open-Meteo](https://open-meteo.com/) when the weather page is active. The device checks at most every 30 minutes.
- **Voice commands** — After waking PiP online, say “Show the clock”, “Show weather”, “Show your face” or “Switch to pet mode”. The firmware acts on the returned English transcript. Pet mode restarts offline until the next normal reset.
- **Local playback** — Enable microSD, put a 24 kHz, 16-bit mono or stereo PCM file called LUMI.WAV in the root of a FAT32 card, then boot into pet-only mode. Double-press Volume − to play or stop. The ESP32-S3 lacks Bluetooth Classic A2DP, so phone speaker streaming is unavailable.

## Build and test

The English PiP code lives in `firmware/`. The installer and USB editor live in `flasher/`. The build fetches a pinned [XiaoZhi S3-Zero fork](https://github.com/KhanhDev54/xiaozhi-s3zero-oled-vn/tree/1f3852b144e4537258d9976eb180309523482bf1) in `.build/` and applies `tools/framework.patch`. Edit the PiP sources directly. Preparation refreshes the generated copy. The upstream framework retains its original languages and licenses.

Use ESP-IDF 6.1 with ESP32-S3 tools. This beta was compiled with v6.1.1 at `f055aa2808c74600d73215977dc53365f2b4010d`. Run from the project root.

```sh
source /path/to/esp-idf/export.sh
python tools/prepare.py
sh tools/test.sh
cd flasher
npm ci
npm run build
```

The firmware is `.build/xiaozhi/build/merged-binary.bin`. For host tests only, run `python3 tools/prepare.py --prepare-only` and `sh tools/test.sh` on Linux with a C++17 compiler. The test suite uses AddressSanitizer and UndefinedBehaviorSanitizer.

The self-contained installer is `flasher/out/Install-Pip.html`. It embeds your local beta image. The hosted `index.html` defaults to v1.1. Only approved release hashes are supported. Each entry in `flasher/releases.json` pins the version, digest and staging commit used by the release workflow. The workflow verifies existing assets and attaches missing firmware to existing releases.

For Pages, build with the exact published image using `PIP_IMAGE=/absolute/path/to/Pip-S3-Zero.bin npm run build` inside `flasher/`. From the project root run `python3 tools/sync_releases.py` to fetch and verify each GitHub Release attachment. Deploy `out/index.html`, `out/releases.json` and `out/downloads/` from the flasher folder to the root of `gh-pages`, preserving existing kits. The same-origin copies avoid cross-origin restrictions on release redirects. Studio verifies the selected file again before flashing.

## Credits

PiP builds on [XiaoZhi](https://github.com/78/xiaozhi-esp32), the KhanhDev54 S3-Zero fork, ESP-IDF and esptool-js. See [LICENSE](LICENSE), [Wi-Fi component license](tools/WIFI-LICENSE.txt) and the notices bundled with the installer. Weather data by [Open-Meteo](https://open-meteo.com/).
