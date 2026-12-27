# First hardware check

These are checks to run on a physical Waveshare ESP32-S3-Zero. The boxes represent work to verify on your own assembly.

## Before connecting power

- [ ] Verify 4 MB flash and 2 MB Quad PSRAM, a 128 × 64 I²C SSD1306, common ground and 3.3 V GPIO signals.
- [ ] Compare every wire against the [default wiring table](../README.md#default-wiring) or your previously saved pin map.
- [ ] Keep the amplifier speaker terminals separate from ground. Leave the external strip disconnected for the first boot.
- [ ] Save a flash backup in [PiP Studio](https://adwaithjayan.github.io/PiP/). Store it privately. Check the target version before confirming.

## Pet-only boot

- [ ] Hold Talk while pressing RESET. Release Talk when the face appears. PiP should stay offline.
- [ ] Use **Connect device** and open **Diagnostics**. Check for an OLED address and the optional MPU6050.
- [ ] Test the OLED border and RGB sequence. Confirm the entire border is visible. If upside down, set **Rotate display 180°** in Hardware, save and restart.
- [ ] Hold the touch pad for half a second and release. Check the hearts and pad reading. With both pads enabled, check a swipe in each direction.
- [ ] Move the board gently with all wiring secured. Check the motion reading. Raise the threshold if small desk movements cause a dizzy face.
- [ ] Lower the volume, test the speaker and record three seconds. In Diagnostics, reduce mic gain if the meter consistently reaches 100%. Record again after saving and restarting.
- [ ] Use **Clock & weather** to sync time and select an offset. Double-press Volume + to cycle screens.
- [ ] Enable microSD and restart offline with a FAT32 card. Check capacity before creating directories. Verify an unrelated test file is unchanged. Stop playback before powering down to remove the card.

## v1.3 music and expressions

- [ ] With SD disabled and the volume low, try Happy and Love under **Pet & touch** in pet-only mode. Change voice and volume in **MicroSD**, save sound settings and verify them after restarting.
- [ ] On a FAT32 card, copy a known 24 kHz PCM WAV and a 44.1 kHz stereo MP3 into `/PIP/MUSIC/`. Put a third file in a subfolder. Use **Check card** and compare the list with the files.
- [ ] Play both formats and check pitch, volume and dropouts. Tap to pause and resume. Double-press Volume + to skip, press Talk for the previous song and double-press Volume − to stop. Verify gestures return after stopping.
- [ ] Change the order and check end-of-track behavior. A mic test should be unavailable during playback and available again after stop.
- [ ] Test a short `/PIP/SOUNDS/LOVE.WAV` with a swipe or stroke. Check that a missing clip falls back to the built-in reaction. Try the five-minute timer with music stopped.
- [ ] If a test fails, record the firmware version, file type, sample rate, wiring, OLED message and Studio card status. Keep personal files, credentials and flash backups private.

## Network boot

- [ ] Release Talk and reset. Use the temporary Wi-Fi password on the OLED if setup is needed. Check that voice chat works with Talk before teaching a new wake phrase.
- [ ] Try the personal wake phrase in quiet surroundings and check for false triggers during ordinary conversation. **Forget phrase** clears the trained pattern.
- [ ] Try “Show the clock” and “Switch to pet mode” after waking the assistant. Confirm a normal reset restores Wi-Fi.
- [ ] If weather is enabled, verify the temperature for the chosen location. No location is required for clock mode.

## Recovery

If PiP becomes unreachable, close the serial monitor, hold BOOT, tap RESET and release BOOT. Reconnect using **Connect to flash**. A full installation clears stored settings. Disconnect power and restore default wiring before booting firmware that uses the original assignments. Never post a flash backup or pairing code in an issue.
