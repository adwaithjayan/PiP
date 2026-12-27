# Pip • A pocket pet for the Waveshare ESP32-S3-Zero

Pip draws its face on a 0.96″ OLED, reacts to touch and motion, and can talk through XiaoZhi. The face, sounds, five-minute timer and microphone test run on your board. Voice conversations use XiaoZhi's online service. There is no conversational model on the S3.

This is a first hardware build. It targets the **Waveshare ESP32-S3-Zero, 4 MB flash and 2 MB Quad PSRAM**, with a **128 × 64 SSD1306 I²C** display. Check the controller and pin labels before wiring. Other 0.96″ displays can use SPI, SH1106 or a different resolution. A C3, C6 or original ESP32 needs its own build.

## 1. Start with the face

Unplug USB and any other power. Follow the printed GPIO numbers. Pin order varies between breakouts. All modules share GND and all signals use 3.3 V logic. Use short wires.

| Part | Signal connections on the S3-Zero | Power and remaining pins |
| --- | --- | --- |
| SSD1306 OLED, four pins | SDA → GPIO8, SCL → GPIO9 | VCC → 3V3, GND → GND |
| Talk button, normally open | One side → GPIO1 | Other side → GND |
| TTP223 touch pad, active high, momentary | OUT → GPIO12 | VCC → 3V3, GND → GND |
| MPU6050, 3.3 V compatible breakout | SDA → GPIO8, SCL → GPIO9 | VCC → 3V3, GND and AD0 → GND |

Start with the OLED and Talk button. The touch pad and motion sensor can be added independently with USB unplugged. Both I²C devices share the same two signal wires. Pip looks for the OLED at 0x3C or 0x3D and the MPU6050 at 0x68 or 0x69. If your breakouts lack pull-ups, add one 4.7 kΩ resistor from each I²C line to 3V3. Keep GPIO12 free of lamps or other outputs.

## 2. Install over USB

1. Unzip the kit. Open **Install-Pip.html** in desktop Chrome or Edge. The page contains the firmware and flashing tool. The guide works without a board.
2. Use a USB-C **data** cable. Close any serial monitors. Choose **Connect board** and select the S3. This resets the board for identification. The installer checks the S3 chip and 4 MB flash. You must confirm the board and PSRAM yourself.
3. Choose **Save backup**. Check that the download is 4,194,304 bytes. Store it privately because it may include keys and Wi-Fi credentials.
4. **Installation overwrites your current firmware and saved settings.** Confirm the checkbox and choose **Install Pip**. Keep USB connected until verification finishes. Press RESET if needed.
5. For a completely offline test, hold the **external Talk button on GPIO1**, tap **RESET** and release Talk when the face appears. Look for **PET ONLY**. This skips Wi-Fi and cloud activation until a normal reset. To start offline immediately after flashing, hold Talk through the final reboot.

The onboard BOOT button is for programming. If the serial port is missing, hold BOOT, tap RESET, release BOOT and reconnect. A new port may appear. Use a standard development board without secure boot or flash encryption.

## 3. Try the controls

| Action | What happens |
| --- | --- |
| Leave Pip alone | Blinks, glances around and occasionally changes expression. After 90 seconds the face dims for a nap. The screen turns off after another three minutes. |
| Tap the pad once | Wake up or cycle through a smile, hearts, a wink and surprise. |
| Double-tap or click Talk | In pet-only mode, get hearts. During setup, show the connection details. When paired, start voice chat, interrupt a reply or stop listening. |
| Triple-tap | Start or cancel the local five-minute timer. It continues during naps. Restarting clears it. |
| Hold the pad for a little over one second | Toggle a nap while idle. This saves the screen. Online wake detection can stay active. |
| Shake briefly | Two quick changes of motion give Pip dizzy eyes. Secure the board and wires before trying this. |
| Press Volume + or − | Adjust by 10 points. The initial volume is 30 out of 100. |
| Hold Volume + for 1.5 seconds in pet-only mode | Speak when MIC TEST appears. Pip records about three seconds into memory and plays it back locally. |
| Hold Talk for just over two seconds while online and idle | Reopen the Wi-Fi setup screen. |

Use quick, distinct taps with less than about a third of a second between them. Voice activity takes priority over gesture animations and sounds. A crossed-out signal means offline or a connection error. Tap the pad or move the unit to wake the face.

## 4. Add audio

Disconnect power before wiring. Keep the microphone away from the speaker and point its sound hole outward. Use a stable USB power source with enough current for the amplifier. Start at low volume.

| Part | Signal connections on the S3-Zero | Power and remaining pins |
| --- | --- | --- |
| INMP441 I²S microphone | WS → GPIO2, SCK → GPIO3, SD → GPIO4 | VDD → 3V3, GND and L/R → GND |
| MAX98357A I²S amplifier | DIN → GPIO5, BCLK → GPIO6, LRC or LRCLK → GPIO7 | VIN → 5V, GND → GND. Use the breakout's enabled default SD and GAIN settings. |
| 4 Ω, 3 W speaker | Connect to the amplifier's OUT+ and OUT− only | **Keep both speaker wires isolated from GND and the ESP pins.** |
| Two normally open volume buttons | Volume + → GPIO10, Volume − → GPIO11 | Other side of each button → GND |

Boot into pet-only mode and use the Volume + hold test. If the face reacts but audio is silent, check the microphone's L/R connection and the amplifier's enable pin. Check the power supply if Pip restarts at higher volume.

## 5. Turn on voice chat

1. Reset with Talk released. On first setup the OLED shows **PIP-XXXX** and a temporary **12-digit Wi-Fi password**. Select the matching **Pip-XXXX** network on your phone. Enter every digit, including leading zeros. A new setup session creates a new password. If your phone remembers the old one, forget the network first.
2. Stay connected when your phone warns about internet access. Open [http://192.168.4.1](http://192.168.4.1) and enter your home **2.4 GHz** network details. If the list is empty, type the network name. The setup screen hides after 30 seconds or one tap. Press Talk or double-tap to show it again. Hiding the screen leaves the hotspot running.
3. Reconnect the phone to your usual network. If XiaoZhi gives you a pairing code, sign in at [xiaozhi.me](https://xiaozhi.me/), add the device and enter that code. Select an English voice and agent. The pairing code is separate from the temporary Wi-Fi password.
4. Say **“Hi ESP”** or click Talk, wait for the listening bars and ask a question. Moving dots mean waiting. The mouth moves with speaker volume and the face reacts to emotions supplied by the assistant.

Wake detection runs on the S3. Normal startup contacts XiaoZhi for configuration and activation. Voice conversations send audio to the service over the internet. Use pet-only startup to keep Wi-Fi off. During a connection loss you can still play with the face and use the timer. Use USB for firmware updates. The 4 MB layout has one app slot.

## Recovery and manual installation

If the screen stays dark, wake it with a tap, then power down and check the OLED controller, 3V3, SDA and SCL. Disconnect the MPU6050 temporarily to isolate a bus problem. For a missing port, use the BOOT and RESET sequence in step 2. For a failed write, reconnect and reinstall the entire image.

You can also use esptool 5 from the unzipped kit directory. Replace COM5 with the port for your S3-Zero. The first flash command saves the old image. Verify your backup before running the last command.

```sh
python -m pip install "esptool>=5,<6"
python -m esptool --chip esp32s3 --port COM5 read-flash 0x0 0x400000 backup.bin
python -m esptool --chip esp32s3 --port COM5 write-flash 0x0 Pip-S3-Zero.bin
```

To restore your backup to the same board, use the last command with your saved backup filename in place of Pip-S3-Zero.bin. Both files are full images starting at offset 0x0. SHA256SUMS.txt in the kit lets you check your download.

## Build from source

Use the source archive for this section. The board is `pip-zero`, the variant is `pip-zero-096`, and the target is `esp32s3`. Use ESP-IDF release/v6.1. This build used v6.1.1 at `f055aa2808c74600d73215977dc53365f2b4010d`. Install the ESP32-S3 tools and export the SDK environment first. The first build downloads managed dependencies.

Run these commands from the directory containing the top-level CMakeLists.txt.

```sh
source /path/to/esp-idf/export.sh
python scripts/build.py pip-zero --name pip-zero-096 --language en-US --wake-word hiesp
```

The USB image is `build/merged-binary.bin`. The factory app starts at 0x10000 and the speech assets at 0x300000. For serial debugging after installation, use `idf.py -p PORT monitor`. Change wiring in `main/boards/pip-zero/config.h`, animation in `face.h`, behavior in `behavior.h`, and board integration in `pip_board.cc`. Rebuild after edits.

Run the portable tests with a host C++17 compiler and the project suite with Python. The optional GIF demo uses the firmware's actual 128 × 64 drawing code with scripted events and audio levels.

```sh
p=main/boards/pip-zero/tests
g++ -std=c++17 -Wall -Wextra -Werror "$p/pet_test.cpp" -o /tmp/pip-test
/tmp/pip-test
python3 -m unittest discover -s scripts/tests -v
g++ -std=c++17 "$p/preview.cpp" -o /tmp/pip-preview
/tmp/pip-preview | ffmpeg -loglevel error -y -f rawvideo -pix_fmt gray -s 128x64 -framerate 25/2 -i - -vf 'scale=512:256:flags=neighbor,format=rgb24,split[a][b];[a]palettegen=reserve_transparent=0[p];[b][p]paletteuse=dither=none' -loop 0 tools/pip-installer/Pip.gif
```

To package the local browser installer, install Node.js 20 or newer, then run the following after building the firmware.

```sh
cd tools/pip-installer
npm ci
npm run build
```

Open `out/Install-Pip.html`. The builder embeds the merged image, its SHA-256 checksum, the preview, and esptool-js. The browser verifies the image before attempting a write. It cannot identify the connected OLED, PSRAM, wiring or power supply.

## Credits and verification

Based on [the KhanhDev54 S3-Zero fork](https://github.com/KhanhDev54/xiaozhi-s3zero-oled-vn/tree/1f3852b144e4537258d9976eb180309523482bf1) of [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32), version 2.5.3. Pip uses an original sprout face and its own board definition. It runs independently of the Mochi C3 firmware and website.

This build was compiled and checked on a computer. The animations and gesture logic were tested with scripted input. The installer and setup page were tested with simulated devices. Physical USB flashing, wiring, microphone quality, motion thresholds, Wi-Fi and live XiaoZhi activation still need verification on your hardware.
