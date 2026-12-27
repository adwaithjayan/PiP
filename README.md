![PiP, an OLED companion for the Waveshare ESP32-S3-Zero](docs/banner.svg)

# PiP

PiP is an open-source desk pet for the Waveshare ESP32-S3-Zero. Tap for a grin, stroke the touch pad for hearts, or shake the board to make PiP dizzy. The face, timer, microphone test and microSD playback work offline. Pair with XiaoZhi for online conversations.

**[Open PiP Studio](https://adwaithjayan.github.io/PiP/)** · [Install Beta 2](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.2) · [Releases](https://github.com/adwaithjayan/PiP/releases) · [Changelog](CHANGELOG.md) · [Wiring](#default-wiring) · [Test checklist](docs/hardware-check.md)

| Firmware | What you get | Merged firmware |
| --- | --- | --- |
| [v1.1 · stable](https://adwaithjayan.github.io/PiP/?version=v1.1) | The original pet and RGB feedback. Default on the website | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.1/Pip-S3-Zero.bin) |
| [v1.2 Beta 2](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.2) | USB diagnostics, calibration, assistant nickname, SD setup and all Beta 1 features | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.2.0-beta.2/Pip-S3-Zero.bin) |
| [v1.2 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.1) | Custom pins, personal wake phrase, clock, weather and WAV playback | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.2.0-beta.1/Pip-S3-Zero.bin) |
| [v1.0](https://adwaithjayan.github.io/PiP/?version=v1.0) | Original expressions, gestures, voice chat and timer | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.0/Pip-S3-Zero.bin) |

Beta 2 has passed software tests. Physical verification on the S3-Zero is pending. Save a backup first and lower the speaker volume before testing.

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
- **Voice chat** — Reset normally. Join the displayed PiP-XXXX (Lumi-XXXX on Beta 1) hotspot with its temporary password. Open [192.168.4.1](http://192.168.4.1) and set up 2.4 GHz Wi-Fi. Pair at [xiaozhi.me](https://xiaozhi.me/) with the code on the OLED. Set the agent name and English voice there. Use **Hi ESP**, the Talk button or a double-tap. Voice conversations are processed online.

## PiP Studio

![PiP Studio firmware page with the release selector and supported board](docs/studio.png)

**Connect to flash** enters the bootloader. **Connect device** reads a running Beta 1 or Beta 2 over Web Serial. Disconnect the flasher and reset normally before using the editor. Studio does not require a Wi-Fi password. Editing is disabled until the board answers.

| Page | Beta 2 controls |
| --- | --- |
| Overview | Read Wi-Fi signal, available memory, volume and wake status. Change the display, restart offline or export a settings file. |
| Hardware | Swap two GPIO assignments, review the wiring map and set display address, contrast, rotation, microphone gain or volume limit. |
| Diagnostics | Check the OLED and RGB light. Watch microphone peaks, motion and pad readings. Run an offline speaker or three-second microphone test. |
| Pet & touch | Adjust stroke duration, swipe window, shake threshold and nap delay. Mute or enable built-in gesture sounds. |
| Assistant | Name the assistant, teach or erase a personal phrase and adjust its matching threshold. |
| Lighting | Control brightness and mirror the onboard light to one to eight WS2812B pixels. |
| Clock & weather | Pick the first screen, set the UTC offset, sync time over USB and optionally set city coordinates. |
| MicroSD | Check capacity, create PiP folders, play or stop one WAV file in pet-only mode. |

After editing, verify all assignments and choose **Save to PiP**. Disconnect power and match the wiring to the new layout before powering up. GPIO3, GPIO21 and the USB pins stay reserved for their original roles. Beta 1 settings are read automatically on first use. A downgrade uses that older firmware’s own saved settings or defaults. Check the wiring before downgrading.

### Assistant and gestures

PiP is the device name. The assistant nickname defaults to PiP on a fresh installation. Use **Assistant** to choose a name such as Lumi. After saving and restarting, pair the board, wait for it to be idle and press **Teach**. Say “Hey Lumi” three times, watching the OLED and pausing between samples. Renaming alone does not retrain the detector. The board stores local voice features and keeps “Hi ESP” available. This experimental feature may miss a phrase or wake by mistake.

After waking the assistant, try “Show the clock”, “Show weather”, “Show your face” or “Switch to pet mode”. The firmware acts on English transcripts returned by XiaoZhi. Online conversations and the wake label can go to XiaoZhi. The cloud voice, persona and music provider remain managed by XiaoZhi.

By default, touch the first pad for half a second and release for hearts. A single digital TTP223 measures contact time. For directional swipes, enable the second pad and sweep over both within 370 ms. The timing is adjustable. Touch sensitivity itself depends on the module.

### Time and weather

Double-press Volume + to cycle through the face, clock and weather. Set a UTC offset in minutes and adjust manually for daylight saving. Use USB time sync when offline. Weather requires Wi-Fi and opt-in city coordinates. PiP sends them to [Open-Meteo](https://open-meteo.com/) when you show weather, at most every 30 minutes.

### MicroSD

Enable SD in Studio and save. Disconnect power, insert a FAT32 card, then boot into pet-only mode. Reconnect in Studio, open **MicroSD** and choose **Check card**. **Create PiP folders** asks for confirmation before creating missing directories. It never formats a card or overwrites a file.

```text
/PIP/
  MUSIC/START.WAV
  SOUNDS/
  ALARMS/
  THEMES/
  ANIM/
  CONFIG/
```

Copy a 24 kHz, 16-bit PCM WAV, mono or stereo, to `/PIP/MUSIC/START.WAV` using a card reader. Power down before removing the card. Double-press Volume − to play or stop. If START.WAV is missing, PiP tries the original `/LUMI.WAV`. The remaining folders are reserved. Playlists, music streaming and scheduled alarms are outside this release.

### Files and privacy

JSON export includes the current settings and any city coordinates, excluding Wi-Fi credentials and wake features. Import validates the layout, requires the matching schema and waits for manual confirmation before saving. A full flash backup can include passwords and personal voice data. Keep it private.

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

Run `npm run site` in `flasher/` to bundle the hosted site from the published catalog without a local firmware build. To test it, use Python with Playwright and Chromium and run `python3 tools/test_studio.py` from the project root.

The self-contained installer is `flasher/out/Install-Pip.html`. It embeds your local beta image. The hosted `index.html` defaults to v1.1. Only approved release hashes are supported. Each entry in `flasher/releases.json` pins the version, digest and staging commit used by the release workflow. The workflow verifies existing assets and attaches missing firmware to existing releases.

For Pages, build with the exact published image using `PIP_IMAGE=/absolute/path/to/Pip-S3-Zero.bin npm run build` inside `flasher/`. From the project root run `python3 tools/sync_releases.py` to fetch and verify each GitHub Release attachment. Deploy `out/index.html`, `out/releases.json` and `out/downloads/` from the flasher folder to the root of `gh-pages`, preserving existing kits. The same-origin copies avoid cross-origin restrictions on release redirects. Studio verifies the selected file again before flashing.

## Credits

PiP builds on [XiaoZhi](https://github.com/78/xiaozhi-esp32), the KhanhDev54 S3-Zero fork, ESP-IDF and esptool-js. See [LICENSE](LICENSE), [Wi-Fi component license](tools/WIFI-LICENSE.txt) and the notices bundled with the installer. Weather data by [Open-Meteo](https://open-meteo.com/).
