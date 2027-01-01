![PiP for the Waveshare ESP32-S3-Zero](docs/banner.svg)

# PiP 2.0 · Wi-Fi desk pet

**2.0.0-alpha.5 · Hardware testing in progress**
PiP reacts to touch and movement, plays music and shows a clock, weather and alarms on a 128 × 64 OLED. PiP remembers favorite games, gets sleepy with play and greets the morning. Teach PiP three touch rhythms with one or two TTP223 pads. Add an optional MPU6050 for tilt and three more motion gestures. The S3 learns and recognizes your gestures locally. Optional voice commands use short sound patterns on the device. No cloud AI or assistant account is involved. The speaker plays music, alarm sounds and local pet chirps.

The `main` branch develops PiP 2 for the **Waveshare ESP32-S3-Zero with 4 MB flash and 2 MB Quad PSRAM**. The [finished v1.5 source](https://github.com/adwaithjayan/PiP/tree/release/v1.5) stays at the original v1.5.0 commit. [PiP 1.5 Stable](https://github.com/adwaithjayan/PiP/releases/tag/v1.5.0) is the final XiaoZhi version.

[Open 2.0 Alpha 5 in Studio](https://adwaithjayan.github.io/PiP/?version=v2.0.0-alpha.5) · [Alpha 1 without microphone input](https://adwaithjayan.github.io/PiP/?version=v2.0.0-alpha.1) · [Open PiP 1.5 Stable in Studio](https://adwaithjayan.github.io/PiP/?version=v1.5.0)

[Hardware checklist](docs/hardware-check.md) · [Wiring](#default-wiring) · [Build instructions](#build-and-test)

## Install this alpha

1. Open [PiP Studio](https://adwaithjayan.github.io/PiP/) in desktop Chrome or Edge. Under **Firmware → Firmware version**, select **v2.0.0-alpha.5**. For offline installation, extract **Install-Pip.html** from the [PiP 2.0 kit](https://adwaithjayan.github.io/PiP/downloads/v2.0.0-alpha.5/PiP-2.0.0-alpha.5-Kit.zip) and open it in the same browser. The kit includes the firmware.
2. Use a USB data cable. Select **Connect to flash → Save backup**. Keep the 4 MB backup private. It can contain credentials, old account data and trained patterns.
3. For a recognized 1.5.0, Alpha 1, Alpha 2, Alpha 3 or Alpha 4 installation, **Update PiP** writes the application only. It preserves the pin layout, alarms, settings, learned voice and motion patterns and any inactive v1 data. PiP 2 ignores the old network and assistant credentials. **Install PiP** is a full install that resets settings. Check the default wiring before powering attached hardware if your pins were customized.
4. After verification, press RESET. A fresh v2 install starts with Wi-Fi off. An update keeps your existing v2 network preference. Choose **Connect device** in Studio to edit settings. The website detects a running 1.5 or 2.0 device and opens the matching editor. Disconnect USB in Studio before switching versions.
5. For manual recovery, hold BOOT, tap RESET, then release BOOT. The merged BIN starts at **0x0** and overwrites settings. Keep it separate from your private backup.

To return to v1.5.0, select [v1.5.0 Stable](https://adwaithjayan.github.io/PiP/?version=v1.5.0) for a full install and reapply your settings or restore your own full backup on the same board. A rollback re-enables the older voice features.

## Play with PiP

The former Talk button is now **Action**. Touch is sampled every 5 ms with 10 ms debounce. PiP responds on contact, then waits briefly to distinguish taps, swipes and holds. Play history lives in RAM and clears on restart. Shake twice several seconds apart for dizzy and grumpy reactions. Stroke the pad to calm PiP down. Recent affection changes the next taps.

| Control | What it does |
| --- | --- |
| Tap Touch A | Greeting, pause or resume music, or snooze a ringing alarm |
| Double-tap Touch A | Hearts, or previous track during playback |
| Triple-tap Touch A | Start or cancel a five-minute timer |
| Stroke Touch A for half a second | Affection |
| Tap Touch B when enabled | Wink |
| Swipe across two enabled pads | Hearts with a glance in the swipe direction. Touch both together for a hug |
| Hold Touch A | Sleep or wake, stop music, or dismiss a ringing alarm |
| Press Action | Hearts or one trained voice command when idle. Previous track during music. Dismiss a ringing alarm |
| Double-press Action or hold Volume + | Start the saved Wi-Fi playlist or stop playback |
| Double-press Volume − | Start microSD music or stop playback |
| Double-press Volume + | Cycle face, clock and weather, or skip a track |
| Hold Action for two seconds and release while idle | Restart into temporary phone setup |
| Hold Action during reset | Disable Wi-Fi persistently |

## Personality and play

Open **Connect device → Pet & touch → Personality** in USB Studio. Personality starts on. You can switch it off independently of automatic touch reactions, trained gestures and offline commands. The panel shows current mood, local routine, energy, affection and a favorite activity. The two meters describe PiP's behavior, not the board's battery or sensor readings.

| Try this | What to look for |
| --- | --- |
| Play a favorite game several times | Familiar games get a playful reaction or extra stars around a gesture. Switch activities and the favorite can change. |
| Pet PiP often or soothe it after shaking | Affection builds. Watch for a playful bounce or a softer purr. |
| Play repeatedly, then leave PiP alone | Energy falls, PiP yawns, and rest restores energy. Sleeping restores it faster. |
| Leave PiP awake on the face screen | PiP looks around after about 15 seconds. After about 45 seconds it can raise a paw and ask to play once. Set the nap delay above 45 seconds to see this. |
| Return to play after a minute away | PiP can greet you on your next interaction. Trained animations keep priority. |

The [personality code](firmware/personality.h) uses recent activity counts with decreasing weights. It stores no interaction log. **Reset play memory** and board restarts clear the session, including recent favorites and energy. They leave your saved gesture and voice models intact. Only the preference switches persist. The USB connection is optional for play.

### Daily routine

Set the time zone in Studio and sync time by USB or Wi-Fi. With a valid local clock, PiP shows a rising sun once between 6 am and 11 am and a moon as it winds down between 9 pm and 6 am. At night it skips idle invitations and spontaneous chirps. Normal touch sounds, music and alarms keep their settings. Greetings wait for PiP to be awake and idle. They never wake it. Without a clock the normal play and rest cycle still works.

### Sound play

Sound play is **off by default**. To try it, connect an INMP441 with L/R grounded and enable **Allow sound play** under Personality. Leave Personality on, stop music and finish training. Then follow these steps.

1. Triple-press **Action** on the board. A single press still uses the trained voice commands or gives hearts. A double press still controls music.
2. Keep quiet at **MIC ON  WAIT**. At **MIC ON  CLAP**, clap once near PiP. It looks up and chirps when it detects a short burst. A knock or other sharp sound may work too. The sensor does not identify the source or direction.
3. The microphone stops after a detected burst or about 10 seconds. Press Action or touch a pad to cancel earlier. Start another round with another physical triple press.

PiP checks volume in 10 ms blocks against a short room-noise baseline. This game never runs speech recognition. No recording, sound pattern or level history is saved or sent. Studio can allow or disable the feature and show its status. It cannot start listening. The separate push-to-talk command feature works independently.

## Touch rhythms

Alpha 4 and later have three touch reactions. With the default settings, try these while PiP is idle. A stroke means touching A for about half a second and releasing. TTP223 pads detect contact and release. They cannot measure pressure.

| Reaction | Automatic trigger | Suggested rhythm to teach |
| --- | --- | --- |
| Giggle | Tap A three times about a second apart. Three rapid taps still control the timer. | Quick tap, then a longer stroke |
| Nuzzle | Stroke A twice within seven seconds, or stroke it within ten seconds after a shake | Longer stroke, then a quick tap |
| Drowse | Gently tilt PiP while stroking A with an MPU6050 connected | Two longer strokes |

Drowse plays a yawn and a sleepy face for a few seconds. A long press still toggles sleep. The automatic reactions use recent touch and motion events and are on by default. You can switch them off and keep your learned rhythms.

### Teach a rhythm

1. With music stopped, open **Connect device → Pet & touch → Touch rhythms** over USB. Choose **Teach** beside a reaction. All three can be taught with a single TTP223 and an OLED. You can also enable Touch B and use a different pad for each beat.
2. At **TOUCH TWICE**, touch and fully release twice. Try a 0.15 second tap and a 0.7 second stroke with a 0.2 second gap. Keep each touch between 45 and 1000 ms and the gap between 50 and 520 ms. Overlapping contacts, triples and long holds are rejected.
3. Watch the two circles fill on the OLED. Wait for the next **TOUCH TWICE** prompt. Use the same timing and pad order until all three dots fill. Keep the board steady, or include the same gentle tilt every time if you have an MPU6050.
4. Once saved, disconnect Studio and try the rhythm again. Leave a second of quiet after the pair. PiP responds immediately to ordinary touches, then checks for a learned rhythm. A match takes priority over the automatic reaction for the pair.

**Automatic reactions** and **Pause rhythms** work independently and take effect immediately. Use **Forget** to remove one rhythm. **Action** cancels a lesson. Disconnecting Studio for five seconds or waiting 90 seconds without an accepted example discards unfinished training. Your previous model stays active after cancellation.

The [touch classifier](firmware/touch_patterns.h) learns timing, pad order and optional tilt on the ESP32-S3 using the same nearest-centroid algorithm as motion gestures. Only the 80-byte touch model is saved, separately from motion and voice. Raw timing examples stay in RAM. USB Studio displays status, progress and live pad indicators. Recognition needs no computer, microphone or Wi-Fi. [Simulated tests](firmware/tests/rhythms_test.cpp) check timing variations and rejection cases. Test your sensor and enclosure before judging accuracy.

## Teach motion gestures

Alpha 3 and later support optional TinyML motion recognition. Normal shake, tilt and touch work before training. Training needs the MPU6050, the OLED and a USB connection to Studio. Recognition works without Studio, Wi-Fi or a microphone.

1. Stop music and finish any voice training. Check that **Diagnostics** detects the MPU6050 and OLED. Hold PiP in its usual position with slack in the USB cable.
2. Open **Connect device → Pet & touch → Motion gestures**. Choose **Teach** next to a reaction.
3. Hold PiP still. At **TILT NOW**, tilt about 30° and return to the starting angle in about a second. Keep it still until PiP prompts you again. Repeat until PiP accepts three examples and plays the reaction.
4. Try the gesture again while PiP is idle. Train other reactions with different directions. Repeat a recognized gesture within 18 seconds for an extra flourish.

| Reaction | Suggested movement | What appears |
| --- | --- | --- |
| Peekaboo | Lean left and return | Paws cover the eyes, then PiP peeks out |
| Dance | Lean right and return | A swaying grin with bouncing musical notes |
| Kiss | Nod forward and return | A floating heart and sparkles |

The directions are suggestions. Train each reaction with a distinct tilt of your choice. A twist around the vertical axis gives little accelerometer signal. If PiP says **TOO SIMILAR**, try a different direction. If it says **REPEAT FIRST MOVE**, repeat the first example or cancel and start over.

**Pause gestures** keeps the model. **Forget** removes a reaction from the active model. Cancel with **Action** or **Cancel training** to keep the previous model. Disconnecting Studio for five seconds, losing the sensor or going 90 seconds without an accepted example cancels unfinished training. A power cycle preserves trained gestures and the pause setting.

### How it learns

PiP samples the three accelerometer axes about 20 times per second. It subtracts the resting position, rescales the motion to eight time steps and represents it with 24 signed bytes. A nearest-centroid classifier learns an average pattern and acceptance radius per reaction. It skips movements that are too brief, too far from a learned pattern or ambiguous. It can still miss a motion or react to handling. Recognition only triggers pet expressions and their sounds.

The complete [model](firmware/gesture_model.h) uses 80 bytes of saved data. The raw motion window and unfinished examples remain in RAM. Studio reads progress, recognition results, sensor status and the existing motion level. It receives no motion traces or model weights. The [tests](firmware/tests/gestures_test.cpp) use simulated sensor traces. Real-world accuracy is unmeasured.

## Offline voice commands

Voice is optional and inactive on a fresh install. Use a momentary Action button and an INMP441 microphone. Check the power and pins in [Default wiring](#default-wiring). No computer or internet is needed for recognition.

1. With music stopped and phone setup closed, choose **Connect device → Pet & touch → Offline voice commands** in Studio. Select **Teach** for a command.
2. Press the physical **Action** button once. Wait for **SPEAK NOW** on the OLED. Say a distinct phrase lasting about one second. Repeat with the same phrase until three samples are accepted. Teaching times out after 90 seconds of inactivity. Cancel keeps the previous command.
3. Disconnect Studio. Press Action once, wait for the same prompt and say the phrase. An active alarm or music player keeps its own controls. You can teach the following four actions in any language.

| Action | Suggested phrase | Result |
| --- | --- | --- |
| Clock | “Show the clock” | Opens the clock. Sync time over USB or Wi-Fi after losing power. |
| Pet | “Pet mode” | Returns to the face with hearts. |
| Weather | “Weather today” | Opens the weather screen. Current data needs Wi-Fi and enabled weather. |
| Timer | “Five minute timer” | Starts five minutes if no countdown is running. |

The S3 listens for a single 2.1-second sample after the button press and a short microphone warm-up. It compares the sound pattern with three examples per command using dynamic time warping. Two examples must match and ambiguous results are rejected. Recognition can miss phrases or mistake similar sounds. PiP does not transcribe speech, answer open questions or listen for a wake word.

Use **Hardware → Microphone gain** if the signal clips or is very quiet. Save and restart before retraining. Keep the sound inlet clear and use a consistent distance. Use **Forget** on each saved command to restore the default Action gesture. This removes it from active storage. Keep flash backups private because they can contain patterns and older data. Choose Alpha 1 for a build with no microphone driver.

## Wi-Fi and privacy

**Optional networking.** Save a 2.4 GHz network in **Overview** over USB and reset. PiP stores one v2 network and retries it when disconnected. Saving a network enables Wi-Fi. **Disable Wi-Fi and restart** persists across power cycles. To reconnect, select **Enable Wi-Fi and restart** or save a network again.

**Phone setup.** Hold Action for two seconds and release. Join the WPA2 hotspot with the name and password on the OLED. Go to `http://192.168.4.1`. Save the network or edit device settings. Press RESET when finished. The hotspot runs in a separate mode for five minutes and serves the setup page locally over HTTP. No setup server runs on your home network. Use one editor at a time.

| Feature | When data leaves the board |
| --- | --- |
| Time | A Wi-Fi connection starts time synchronization with `pool.ntp.org`. You can also set time from USB. |
| Weather | Enable weather in **Clock & weather** and set your city coordinates. While viewing weather, PiP requests current conditions from Open-Meteo with coordinates rounded to two decimal places, at most once per 30 minutes. |
| Personal music | Enable playback in **My music** and start a saved track. Your selected host receives the file request, including any query parameters. |
| Pet, gestures, RGB, timers, alarms and SD | These work locally. |
| Personality and sound play | Session state stays in RAM. USB Studio sees aggregate mood, favorite, meters and microphone activity. Sound play requires a physical triple press for each round. |
| Offline voice | Press Action to take a sample after choosing Teach or saving a command. Raw audio is processed in RAM. Only the trained patterns are saved in device flash. Studio receives training status, without recordings or patterns. |

Network services can see the public IP address. Network name lookups also use your configured DNS resolver. Keep backups, locations and private playlist links out of public reports. A firmware update does not delete records previously held by an online service.

## My music

Store up to six direct HTTPS links to MP3 or 16-bit PCM WAV files you have permission to stream. Use the playlist editor or save individual slots. Redirects, subscription links and video pages cannot play directly. Wait for time sync before using HTTPS. If the clock is unset, choose **Alarms → Sync time now**. Streaming and SD playback share the speaker.

## Default wiring

Disconnect all power before wiring. Use the printed GPIO numbers, 3.3 V signals and a common ground.

| Part | S3-Zero pins | Power and setup |
| --- | --- | --- |
| 0.96 inch I²C SSD1306, 128 × 64 | SDA 8, SCL 9 | 3V3, GND, address 0x3C or 0x3D |
| Optional MPU6050 | SDA 8, SCL 9 | Use a 3.3 V compatible module. AD0 to GND |
| TTP223 touch | OUT 12 | 3V3, GND, momentary active high |
| Optional INMP441 | WS 2, SCK 3, SD 4 | 3V3, GND, L/R to GND. GPIO3 stays fixed. Leave disconnected when unused. |
| MAX98357A | DIN 5, BCLK 6, LRC 7 | 5 V and GND. Wire a 4 Ω, 3 W speaker only between OUT+ and OUT− |
| Normally open buttons | Action 1, Volume + 10, Volume − 11 | Other side of each to GND |
| Built-in RGB | 21 | Available from v1.0 |
| Optional WS2812B | 13 | Through a 5 V 74AHCT125 with its output enabled, then 330 Ω in series to DIN |
| Optional second TTP223 | OUT 18 or RX (GPIO44) | Same as first pad. RX needs a free UART RX pin |
| Optional SPI microSD | SCK 14, MOSI 15, MISO 16, CS 17 | 3.3 V breakout with pull-ups |

Use a stable power supply for the amplifier. Power an external strip from an adequate separate 5 V supply. Share ground and keep external 5 V isolated from USB power and GPIO. Enable the case light in USB settings or triple-press Volume −. Hold Volume − for 1.5 seconds to cycle through Mood, Status and Off.

For Touch B, select **Hardware → Touch B → RX · GPIO 44** and enable two pads under **Pet & touch**. Confirm the map and save. Disconnect power before moving the TTP223 OUT wire. Use 3.3 V for VCC. Disconnect any UART adapter. TX (GPIO43) sends boot logs and stays reserved. The native USB port works with this change. See [Waveshare’s pin reference](https://www.waveshare.com/wiki/ESP32-S3-Zero). Change back to GPIO18 and check all wiring before downgrading.

### Scheduled alarms

1. In **Clock & weather**, check the UTC offset in minutes. Save and restart if you change it. The offset applies to the clock and alarms. Update it manually for daylight saving.
2. In **Alarms**, verify the time shown on PiP. Use **Sync time now** after a cold start if necessary. Schedules survive restart. The board has no battery-backed clock, so it needs a valid time from USB or the network after losing power.
3. Enable one of three slots. Pick a time, one or more weekdays and a sound. Select **Save alarm** to apply that slot immediately. Lower the volume and use **Test alarm** while idle.
4. A swinging bell replaces the regular screen while ringing. Tap the first pad to snooze for five minutes. A crescent moon confirms the snooze. Press Action to dismiss the current alarm. Studio can also snooze, stop or cancel a pending snooze. The five-minute countdown has its own bell animation.

| Sound | How to set it up |
| --- | --- |
| Built-in chime | Works without a card. Alarm volume follows the speaker, independently of the pet sound switch. |
| Numbered alarm file | Enable microSD. Copy `ALARM1.MP3`, `ALARM2.MP3` or `ALARM3.MP3` to `/PIP/ALARMS/` for that slot. A matching 16-bit PCM WAV also works. PiP tries MP3 first. |
| Music library | Play or pause a song in **MicroSD**, open **Alarms**, choose **Use current track** and save the alarm. The stored file name survives a change in library order. |

### Offline music

1. Choose **Connect device → MicroSD**, enable the card and save the hardware profile. Power down before inserting or removing a card. Use FAT32 and a card reader.
2. Copy your MP3 or 16-bit PCM WAV files to `/PIP/MUSIC/`. You can make the folders yourself. **Create PiP folders** in Studio also creates any missing folders in pet-only mode. It never formats the card or replaces existing files.
3. Reconnect in Studio and choose **MicroSD → Check card**. Select a track to start playing.
4. Choose play through once, repeat all, repeat track or shuffle. **Save sound settings** applies immediately and keeps your current pin map.

| While playing | On the device |
| --- | --- |
| Start or stop | Double-press Volume − |
| Pause or resume | Tap the first touch pad |
| Next track | Double-press Volume + |
| Previous track | Press Action |
| Change volume | Press Volume + or − once |

The OLED shows the track name. PiP indexes up to 96 files, including one level of subfolders. Keep names simple and the path relative to MUSIC within 112 bytes. It sorts tracks alphabetically, prioritizes `START.WAV` and includes the old `/LUMI.WAV` at the end if present. Use mono or stereo audio at 8, 11.025, 12, 16, 22.05, 24, 32, 44.1 or 48 kHz. Files are downmixed to mono and converted to 24 kHz. Free-format MP3 and floating-point WAV are unsupported.

### Expression sounds

Open **Pet & touch** to try each sound at low volume. The main sound switch takes effect after saving and restarting. In **MicroSD**, choose Gentle, Bright or Robotic and adjust the expression volume. Built-in sounds work without a card. While a song is playing or paused, PiP suppresses pet sounds.

To replace a sound, enable custom WAV files and add a 16-bit PCM clip under `/PIP/SOUNDS/`. PiP uses up to one second per clip and falls back to its built-in sound for missing files.

| Event | File |
| --- | --- |
| Tap reactions | `HAPPY.WAV`, `LOVE.WAV`, `WINK.WAV`, `WOW.WAV` |
| Stroke or swipe | `LOVE.WAV` |
| Shake | `DIZZY.WAV` |
| Hold to sleep or wake | `SLEEP.WAV`, `WAKE.WAV` |
| Five-minute countdown ends | `TIMER.WAV` |
| Curiosity or a detected sound | `CURIOUS.WAV` |
| Affection or playful excitement | `PURR.WAV`, `BOUNCE.WAV` |
| Low energy | `YAWN.WAV` |

The THEMES, ANIM and CONFIG folders are reserved.

## Build and test

Use ESP-IDF 6.1.1 with the ESP32-S3 toolchain, a C++17 host compiler, Python 3 and Node.js. Start in the repository root with ESP-IDF exported.

```sh
sh tools/test.sh
python3 tools/test_phrases.py  # FFmpeg with flite for synthetic speech
idf.py -B .build/s3 build merge-bin
python3 tools/verify_firmware.py
cd flasher
npm ci
npm run build
cd ..
python3 tools/test_studio.py
```

Studio tests use Python Playwright and Chromium. The output files are `.build/s3/merged-binary.bin` and `flasher/out/Install-Pip.html`. Use the exact v1.5.0 release BIN with `python3 tools/test_installer.py /path/to/Pip-S3-Zero.bin` for the simulated upgrade test. None of the tests flashes a board.

To build the public multi-version site, use a Git checkout that includes the original 1.5 commit. A shallow checkout can fetch it with `git fetch origin refs/heads/release/v1.5`. After installing the dependencies above, run these commands from the repository root.

```sh
npm --prefix flasher run site
python3 tools/sync_releases.py
python3 tools/test_site.py
python3 tools/test_installer.py flasher/out/site/downloads/v1.5.0/Pip-S3-Zero.bin \
  flasher/out/site/downloads/v2.0.0-alpha.1/Pip-S3-Zero.bin \
  flasher/out/site/downloads/v2.0.0-alpha.2/Pip-S3-Zero.bin \
  flasher/out/site/downloads/v2.0.0-alpha.3/Pip-S3-Zero.bin \
  flasher/out/site/downloads/v2.0.0-alpha.4/Pip-S3-Zero.bin
```

The hosted build in `flasher/out/site/` uses the archived 1.5 editor and the current 2.0 editor. Downloads are verified copies of GitHub release attachments. The offline installer contains just the build being tested.

The firmware is a standalone ESP-IDF application. Its entry point is [firmware/pip.cc](firmware/pip.cc). Dependencies are recorded in [dependencies.lock](dependencies.lock). The previous XiaoZhi framework checkout and patch step are no longer required.

## Credits

PiP started with [XiaoZhi](https://github.com/78/xiaozhi-esp32) and the KhanhDev54 S3-Zero fork. Version 2 uses ESP-IDF, Espressif components and esptool-js. See [LICENSE](LICENSE), the [Wi-Fi component notice](tools/WIFI-LICENSE.txt) and licenses in the installer. Weather data by [Open-Meteo](https://open-meteo.com/).
