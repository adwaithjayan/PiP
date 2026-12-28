![PiP, an OLED companion for the Waveshare ESP32-S3-Zero](docs/banner.svg)

# PiP

PiP is an open-source desk pet for the Waveshare ESP32-S3-Zero. Tap for a grin, stroke the touch pad for hearts, or shake the board to make PiP dizzy. The face, timer, microphone test and microSD playback work offline. Pair with XiaoZhi for online conversations.

**[Open PiP Studio](https://adwaithjayan.github.io/PiP/)** · [Install v1.5 Beta 4](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.4) · [Releases](https://github.com/adwaithjayan/PiP/releases) · [Changelog](CHANGELOG.md) · [Wiring](#default-wiring) · [Test checklist](docs/hardware-check.md)

| Firmware | What you get | Merged firmware |
| --- | --- | --- |
| [v1.1 · stable](https://adwaithjayan.github.io/PiP/?version=v1.1) | The original pet and RGB feedback. Default on the website | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.1/Pip-S3-Zero.bin) |
| [v1.5 Beta 4](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.4) | Spoken countdowns, a one-time voice alarm, separate Wi-Fi animation and a playlist editor | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.5.0-beta.4/Pip-S3-Zero.bin) |
| [v1.5 Beta 3](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.3) | Talk only, microphone filtering and diagnostics, external colour commands and two-pad hugs | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.5.0-beta.3/Pip-S3-Zero.bin) |
| [v1.5 Beta 2](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.2) | Tap-to-record training, phone settings, voice screens, animated motion, light controls and RX option | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.5.0-beta.2/Pip-S3-Zero.bin) |
| [v1.5 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.1) | Personal HTTPS playlist, music controls and English voice requests | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.5.0-beta.1/Pip-S3-Zero.bin) |
| [v1.4 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.4.0-beta.1) | Scheduled alarms with SD songs, animated bell and weather scenes | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.4.0-beta.1/Pip-S3-Zero.bin) |
| [v1.3 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.3.0-beta.1) | Offline MP3 and WAV library, playback controls and custom pet sounds | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.3.0-beta.1/Pip-S3-Zero.bin) |
| [v1.2 Beta 2](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.2) | USB diagnostics, calibration, assistant nickname, SD setup and all Beta 1 features | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.2.0-beta.2/Pip-S3-Zero.bin) |
| [v1.2 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.1) | Custom pins, personal wake phrase, clock, weather and WAV playback | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.2.0-beta.1/Pip-S3-Zero.bin) |
| [v1.0](https://adwaithjayan.github.io/PiP/?version=v1.0) | Original expressions, gestures, voice chat and timer | [Download BIN](https://github.com/adwaithjayan/PiP/releases/download/v1.0/Pip-S3-Zero.bin) |

**v1.5 Beta 4 is a test release.** See the [focused retest](docs/hardware-check.md). Wake accuracy, speech playback, Wi-Fi setup and SD playback still need verification on hardware. If the board or amplifier becomes unusually hot, disconnect power. Check the supply, wiring and speaker load before reconnecting.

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
| Optional second TTP223 | OUT 18 or RX (GPIO44) | Same as first pad. RX needs v1.5 Beta 2 and a free UART RX pin |
| Optional SPI microSD | SCK 14, MOSI 15, MISO 16, CS 17 | 3.3 V breakout with pull-ups. Beta only |

Use a stable power supply for the amplifier. Power an external strip from an adequate separate 5 V supply. Share ground and keep external 5 V isolated from USB power and GPIO. Enable the case light in USB settings on the beta or triple-press Volume − in pet-only mode on v1.1 and later. Hold Volume − for 1.5 seconds to cycle through Mood, Status and Off.

For Touch B, select **Hardware → Touch B → RX · GPIO 44** and enable two pads under **Pet & touch**. Confirm the map and save. Disconnect power before moving the TTP223 OUT wire. Use 3.3 V for VCC. Disconnect any UART adapter. TX (GPIO43) sends boot logs and stays reserved. The native USB port works with this change. See [Waveshare’s pin reference](https://www.waveshare.com/wiki/ESP32-S3-Zero). Change back to GPIO18 and check all wiring before downgrading.

## Using PiP

- **Offline pet** — Hold the external Talk switch while resetting, then release it once the face appears. Tap for an expression, double-tap for hearts, triple-tap for a five-minute timer or hold for a nap. Hold Volume + to record and play a short microphone test. In Beta 2, stop any audio and hold Talk for just over two seconds to start networking without resetting. A normal reset also restores network operation.
- **Voice chat** — Reset normally. Join the displayed PiP-XXXX (Lumi-XXXX on v1.2 Beta 1) hotspot with its temporary password. Open [192.168.4.1](http://192.168.4.1) and set up 2.4 GHz Wi-Fi. Pair at [xiaozhi.me](https://xiaozhi.me/) with the code on the OLED. Set the agent name and English voice there. Use **Hi ESP**, the Talk button or a double-tap. Voice conversations are processed online.

## PiP Studio

![PiP Studio firmware page with the release selector and supported board](docs/studio.png)

**Connect to flash** enters the bootloader. **Connect device** reads a running PiP with v1.2 beta or newer over Web Serial. Disconnect the flasher and reset normally before using the editor. Studio does not require a Wi-Fi password. Editing is disabled until the board answers.

| Page | v1.5 controls |
| --- | --- |
| Overview | Read Wi-Fi signal, available memory, volume and wake status. Change the display, restart offline or export a settings file. |
| Hardware | Swap two GPIO assignments, review the wiring map and set display address, contrast, rotation, microphone gain or volume limit. |
| Diagnostics | Check the OLED and RGB light. Watch microphone peaks, motion and pad readings. Run an offline speaker or three-second microphone test. |
| Pet & touch | Adjust stroke duration, swipe window, shake threshold and nap delay. Enable or mute gestures and try each sound. |
| Assistant | Name the assistant, teach or erase a personal phrase and adjust its matching threshold. |
| Lighting | Control brightness and mirror the onboard light to one to eight WS2812B pixels. |
| Clock & weather | Pick the first screen, set the UTC offset, sync time over USB and optionally set city coordinates. |
| Alarms | Check PiP’s local time, set three repeating alarms and choose a chime or SD track. |
| My music | Create a six-track playlist without USB. Transfer links to PiP and manage playback over USB. |
| MicroSD | Check capacity, create folders, browse tracks, change playback order and set expression volume and style. |

After editing, verify all assignments and choose **Save to PiP**. Disconnect power and match the wiring to the new layout before powering up. GPIO3, GPIO21 and the USB pins stay reserved for their original roles. v1.3 through v1.5 share the hardware profile with v1.2 Beta 2 and can import the v1.2 Beta 1 pins. A downgrade uses that older firmware’s own saved settings or defaults. Check the wiring before downgrading.

### Wi-Fi and phone settings from Beta 2

- **USB** — In Overview, enter the 2.4 GHz network name and password under Change Wi-Fi. Use a trusted USB connection. Press **Save Wi-Fi to PiP**, then reset normally. PiP tries the new network first if visible. This queues credentials without testing them. Re-entering a name replaces its password. PiP can fall back to another saved network.
- **Phone** — When PiP is online and idle, hold Talk for just over two seconds or choose **Open phone setup** in Overview. Chat pauses. Join the temporary PiP hotspot with the password on the OLED. Stay connected even if the phone reports no internet. Open **http://192.168.4.1** in the phone browser. Tap Talk to redisplay the code if needed.
- **Device settings** edits nickname, first screen, time zone, contrast, sleep delay, volume limit, pet sounds, lights and personal streaming. Press RESET after saving to apply the profile. Use USB for pin changes, training and advanced controls. Use one editor at a time. The temporary portal uses HTTP on the password-protected setup network. Close setup when done.
- To **test a new network** before saving it, use Connect to Wi-Fi on the same phone page. Keep passwords, flash backups and private URLs out of reports.
- **Lighting** lets you disable the onboard RGB separately. Save the external strip setting in your profile, then restart. Try “Red lights”, “Green lights”, “Blue lights”, “Pulse lights”, “Lights off” or “Automatic lights”. These temporary overrides affect enabled lights and clear after reset or cycling the light mode.

### Listening and external lights in Beta 3

- **Clipping** means a recording is too loud to represent without losing detail. In **Diagnostics**, check the sample counter while you speak at your usual distance. If it reports clipping, reduce **Hardware → Mic gain**, save and restart. Compare the offline mic test with an online reply. Isolate the mic from the speaker and keep its sound inlet clear.
- **Hardware → Listening** offers low-frequency filtering and noise reduction, on by default. These reduce rumble and background noise. Misheard words can also come from speaker feedback or online transcription. Try the same short sentence five times with and without the filter. Save the listening mode and restart after changing it.
- **Talk only** pauses both wake phrases. When online and idle, tap Talk, wait for the listening animation, speak, then tap Talk to send. A turn ends after 15 seconds at most. The mic remains available for recording. Return to **Wake phrases and Talk** before training. The phone setup page also offers gain, filtering and Talk only.
- **External strip** requires an enabled, connected WS2812B strip. Save the setting, then restart. Try “Set the external LED to purple”, “External LED rainbow”, “External LED pulse”, “Turn off the external LED” or “External LED follow” online. The onboard status light stays independent. USB Studio and phone setup can apply a custom colour. Overrides are temporary. Alarms, upgrades and the RGB test get priority. Shared lighting commands and a restart restore normal tracking.

### Assistant and gestures

**Custom wake phrase** in Overview is the training status of the optional local wake detector. Changing the nickname alone does not train it. **Trained** means PiP has stored a pattern from three recordings. **Paused** means Talk only is active. For account options, use Configure directly in [XiaoZhi](https://xiaozhi.me/).

PiP is the device name. The assistant nickname defaults to PiP on a fresh installation. Use **Assistant** to choose a name such as Lumi. After saving and restarting, pair the board, wait for it to be idle and press **Teach**. In Beta 2, tap Touch A or **Record sample** and say “Hey Lumi” immediately when REC appears. Wait for the take to finish (about two seconds). Repeat for three accepted takes. A quiet or mismatched take can be retried. Cancel training keeps the previous phrase. Renaming alone does not retrain the detector. The board stores local voice features and keeps “Hi ESP” available. This experimental feature may miss a phrase or wake by mistake.

After waking the assistant, try “Show the clock”, “Show weather”, “Show your face” or “Switch to pet mode”. The firmware acts on English transcripts returned by XiaoZhi. Beta 2 keeps a requested clock or weather page visible during the spoken reply. A shake spins the eyes and a tilt shifts the gaze. An animated crossed Wi-Fi symbol indicates a lost connection. Online conversations and the wake label can go to XiaoZhi. XiaoZhi manages the cloud voice and persona. Use **My music** to give your own playlist priority for supported English music commands.

In Beta 3, enable two pads and tap both together on the idle face for a hug with paired hearts. PiP groups overlapping contacts detected within 70 ms. Release both before the next gesture. For a directional swipe, start the second contact a little later.

By default, touch the first pad for half a second and release for hearts. A single digital TTP223 measures contact time. For directional swipes, enable the second pad and sweep over both within 370 ms. The timing is adjustable. Touch sensitivity itself depends on the module.

### Time and weather

With playback stopped, double-press Volume + to cycle through the face, clock and weather. Set a UTC offset in minutes and adjust manually for daylight saving. Use USB time sync when offline. Weather requires Wi-Fi and opt-in city coordinates. PiP sends them to [Open-Meteo](https://open-meteo.com/) when you show weather, at most every 30 minutes.

The 128 × 64 OLED shows current conditions with animated pixel art. A smiling sun or crescent moon reflects the daylight flag from Open-Meteo. Drifting clouds, mist, falling rain or snow and flashes of lightning follow the weather code. The temperature stays alongside the animation. If weather is unavailable, PiP shows a sleeping or loading cloud with a short status.

### Voice alarms and timers in Beta 4

Pair PiP, verify the local time and UTC offset in **Alarms**, then speak online. PiP recognises a limited set of English transcripts. A compatible assistant can also call the device tool `self.clock.schedule` in the existing session. No separate endpoint is required. Confirm the result on the OLED or in Alarms. The cloud reply can differ if it misses a command.

| Request | Behaviour |
| --- | --- |
| “Set a timer for ten minutes” or “Set a timer for 45 seconds” | Starts a countdown from one second to 24 hours. One timer at a time. |
| “Cancel timer” | Cancels the running countdown, including a timer started by triple-tapping. |
| “Set an alarm for 7:30 AM” or “Wake me up at 8 PM” | Schedules the next occurrence on PiP’s local clock. Use AM or PM, or a two-digit 24-hour time. The current minute means the following day. |
| “Cancel voice alarm” | Removes the pending one-time alarm without affecting the three weekly slots. |

The next voice alarm is stored separately as a one-time deadline. Cancel it before setting another. It uses the chime. While ringing, tap Touch A to snooze for five minutes or press Talk to stop. If a weekly alarm shares the same minute, PiP rings once. The clock needs a fresh time sync after a power loss. Countdown timers do not survive reset. Once received, both run locally. An active voice conversation can delay the sound. Always check the OLED confirmation before relying on an alarm.

### Scheduled alarms

1. In **Clock & weather**, check the UTC offset in minutes. Save and restart if you change it. The offset applies to the clock and alarms. Update it manually for daylight saving.
2. In **Alarms**, verify the time shown on PiP. Use **Sync time now** after a cold start if necessary. Schedules survive restart. The board has no battery-backed clock, so it needs a valid time from USB or the network after losing power.
3. Enable one of three slots. Pick a time, one or more weekdays and a sound. Select **Save alarm** to apply that slot immediately. Lower the volume and use **Test alarm** while idle.
4. A swinging bell replaces the regular screen while ringing. Tap the first pad to snooze for five minutes. A crescent moon confirms the snooze. Press Talk to dismiss the current alarm. Studio can also snooze, stop or cancel a pending snooze. The five-minute countdown has its own bell animation.

| Sound | How to set it up |
| --- | --- |
| Built-in chime | Works in pet-only mode without a card. Alarm volume follows the speaker, independently of the pet sound switch. |
| Numbered alarm file | Enable microSD. Copy `ALARM1.MP3`, `ALARM2.MP3` or `ALARM3.MP3` to `/PIP/ALARMS/` for that slot. A matching 16-bit PCM WAV also works. PiP tries MP3 first. |
| Music library | Play or pause a song in **MicroSD**, open **Alarms**, choose **Use current track** and save the alarm. The stored file name survives a change in library order. |

In pet-only mode, an alarm stops ordinary music and plays the selected song for up to a minute. Missing or unreadable files fall back to the chime. In online mode PiP uses an alert when idle. Voice activity can delay or silence the audio. Keep PiP powered, check the volume and verify the clock before relying on an alarm.

Each enabled alarm repeats weekly on the selected days. Simultaneous slots ring once, with the first slot taking priority. One snooze can be pending. A new snooze replaces the previous one. Editing the snoozed slot or restarting cancels the snooze. Stopping an alarm leaves its schedule enabled.

### Personal music over Wi-Fi

Open [My music](https://adwaithjayan.github.io/PiP/?view=music) without USB on mobile or desktop. **Build a playlist** takes up to six direct HTTPS links. **Download playlist** saves them in a private JSON file. Use **Open playlist** on your computer, connect PiP, stop playback, then review and confirm **Save filled slots to PiP**. It updates only the slots you filled. The draft is lost on refresh unless you download it first. JSON files contain links in plain text. Do not include secrets.

For files you may share publicly, [Supabase Storage](https://supabase.com/docs/guides/storage/serving/downloads) has a [free plan with quotas](https://supabase.com/pricing). Create a public bucket named `pip-music` in your project. Upload MP3 or PCM WAV files to the top level using simple filenames. Expand **Create links with free file hosting** in My music. Enter your project reference and select the same local filenames. Studio builds the URLs locally without uploading or requesting the audio. Test each link yourself. Anyone with a public URL can download the file. Never upload private or unlicensed files. Spotify and YouTube player links do not provide PiP-compatible audio streams.

From Beta 2, personal Wi-Fi playback starts off, including after updating from Beta 1. Saved titles and links stay on the device. Enable **Allow personal Wi-Fi playback** under My music to use this section. Double-tap Touch A during streaming to stop the track and request voice chat. A single tap still pauses. XiaoZhi handles its own catalog and online audio separately. Its agent settings determine whether its music service is available. The S3 has no Bluetooth Classic A2DP sink.

1. Put MP3 or 16-bit PCM WAV files you have permission to stream on your own HTTPS file server or cloud object storage. Use the direct file URL. In a private browser window, check that it serves the file without a login, redirect or player page. Public links can be opened by others. Keep private recordings off public hosts.
2. In [PiP Studio](https://adwaithjayan.github.io/PiP/?view=music), use **Connect device → My music**. Choose one of six slots, enter a short title, paste the URL and choose **Save to playlist**. There is no need to restart. Stop streaming before replacing or removing tracks.
3. Boot normally and wait until PiP is online and idle. Select a track or press **Play** to start at the first occupied slot. Try pause, previous, next and stop. Choose play through, repeat all, repeat track or shuffle and save playback settings. The OLED shows the track name and moving bars.
4. To start by voice, leave **Prefer my playlist** enabled, wake PiP and say “Play my music”, “Play music” or “Play track two”. Track numbers refer to slots 1–6. XiaoZhi still receives the voice request. PiP waits for a matching English transcript and an idle speaker before starting your playlist. The server may begin a reply first. Other requests, including arbitrary song titles, can still use the provider. The buttons and Studio select your music directly.
5. Double-press Volume − to start or stop. Tap Touch A to pause or resume, double-press Volume + for next and press Talk for previous. Voice activity, a scheduled alarm or a Wi-Fi disconnect can stop playback. To listen without Wi-Fi, reboot in pet-only mode with your microSD card.

PiP fetches the audio directly from the host in small chunks. You can use the physical controls without USB if PiP stays powered. Use the same sample rates as offline playback. Links are limited to 384 printable ASCII characters over HTTPS on the default port. Use a domain name, percent-encode spaces and omit fragments. The server must return audio with HTTP 200. Subscription services, web players, redirects, playlist files and DRM are unsupported. A long pause may cause the host to close the connection. Restart the track to reconnect.

**Privacy** — Studio sends links to PiP over USB. PiP stores them in device flash and reports titles to Studio. Full flash backups may contain those links. Avoid passwords and access tokens. Use **Remove** to clear a slot. This leaves the original file on your host.

### Offline music

1. Choose **Connect device → MicroSD**, enable the card and save the hardware profile. Power down before inserting or removing a card. Use FAT32 and a card reader.
2. Copy your MP3 or 16-bit PCM WAV files to `/PIP/MUSIC/`. You can make the folders yourself. **Create PiP folders** in Studio also creates any missing folders in pet-only mode. It never formats the card or replaces existing files.
3. Hold the external Talk button during reset. Release it when the face appears. Reconnect in Studio and choose **MicroSD → Check card**. Select a track to start playing.
4. Choose play through once, repeat all, repeat track or shuffle. **Save sound settings** applies immediately and keeps your current pin map.

| While playing | On the device |
| --- | --- |
| Start or stop | Double-press Volume − |
| Pause or resume | Tap the first touch pad |
| Next track | Double-press Volume + |
| Previous track | Press Talk |
| Change volume | Press Volume + or − once |

The OLED shows the track name. PiP indexes up to 96 files, including one level of subfolders. Keep names simple and the path relative to MUSIC within 112 bytes. It sorts tracks alphabetically, prioritizes `START.WAV` and includes the old `/LUMI.WAV` at the end if present. Use mono or stereo audio at 8, 11.025, 12, 16, 22.05, 24, 32, 44.1 or 48 kHz. Files are downmixed to mono and converted to 24 kHz. Free-format MP3 and floating-point WAV are unsupported.

### Expression sounds

In pet-only mode, open **Pet & touch** to try each sound at low volume. The main sound switch takes effect after saving and restarting. In **MicroSD**, choose Gentle, Bright or Robotic and adjust the expression volume. Built-in sounds work without a card. While a song is playing or paused, PiP suppresses pet sounds and mic tests.

To replace a sound, enable custom WAV files and add a 16-bit PCM clip under `/PIP/SOUNDS/`. PiP uses up to one second per clip and falls back to its built-in sound for missing files.

| Event | File |
| --- | --- |
| Tap reactions | `HAPPY.WAV`, `LOVE.WAV`, `WINK.WAV`, `WOW.WAV` |
| Stroke or swipe | `LOVE.WAV` |
| Shake | `DIZZY.WAV` |
| Hold to sleep or wake | `SLEEP.WAV`, `WAKE.WAV` |
| Five-minute countdown ends | `TIMER.WAV` |

The THEMES, ANIM and CONFIG folders are reserved.

### Files and privacy

JSON export includes the hardware profile, nickname and any city coordinates. Playlist links, alarm schedules, sound settings, Wi-Fi credentials and trained voice features stay on the board. Import validates the layout, requires the matching schema and waits for manual confirmation before saving. A full flash backup can include passwords and personal voice data. Keep it private.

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

Run `npm run site` in `flasher/` to bundle the hosted site from the published catalog without a local firmware build. To test it, use Python with Playwright and Chromium and run `python3 tools/test_studio.py` and `python3 tools/test_ai.py` from the project root.

The self-contained installer is `flasher/out/Install-Pip.html`. It embeds your local beta image. The hosted `index.html` defaults to v1.1. Only approved release hashes are supported. Each entry in `flasher/releases.json` pins the version, digest and staging commit used by the release workflow. The workflow verifies existing assets and attaches missing firmware to existing releases.

For Pages, build with the exact published image using `PIP_IMAGE=/absolute/path/to/Pip-S3-Zero.bin npm run build` inside `flasher/`. From the project root run `python3 tools/sync_releases.py` to fetch and verify each GitHub Release attachment. Deploy `out/index.html`, `out/releases.json` and `out/downloads/` from the flasher folder to the root of `gh-pages`, preserving existing kits. The same-origin copies avoid cross-origin restrictions on release redirects. Studio verifies the selected file again before flashing.

## Credits

PiP builds on [XiaoZhi](https://github.com/78/xiaozhi-esp32), the KhanhDev54 S3-Zero fork, ESP-IDF and esptool-js. See [LICENSE](LICENSE), [Wi-Fi component license](tools/WIFI-LICENSE.txt) and the notices bundled with the installer. Weather data by [Open-Meteo](https://open-meteo.com/).
