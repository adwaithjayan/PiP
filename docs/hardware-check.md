# PiP v1.5 Beta 4 retest

Use [Beta 4](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.4) on the Waveshare ESP32-S3-Zero. Test this build only. Save a private backup before flashing. Choose Update PiP if offered. Install PiP clears settings. Read the [wiring guide](../README.md#default-wiring) before powering the board.

- [ ] With power disconnected, inspect ground, 3.3 V signals, amplifier power, and speaker across OUT+ and OUT−. Disconnect optional strips first. Stop immediately and disconnect power for unusual heat, smell or resets. Do not leave the unit unattended.
- [ ] Check the PiP version at boot and in Studio. Verify pins, alarms and nickname. Start at low volume. Compare the offline mic playback with online speech at the same volume. Record whether audio breaks up on one or both.
- [ ] Speak five times at the same distance. Check clipping in Diagnostics and reduce gain if needed. Compare with and without filtering, saving and restarting after each change. Record wrong words separately from unwanted wake-ups.
- [ ] Enable Talk only, restart and try both wake phrases. Neither should start a conversation. Tap Talk to start, tap again to send. Check the 15-second limit. Re-enable wake phrases and restart before training.
- [ ] Enable two pads and tap both together on the idle face. Check for a pair of animated hearts. Release, then swipe in both directions. Check for stray taps.
- [ ] Enable the external strip, save and restart. Try “Set the external LED to purple”, “External LED rainbow” and “External LED follow”. Check the onboard light separately. Choose a custom colour in Studio and on the phone.
- [ ] Start with Wi-Fi off, then restore it. Test normal boot, eyes, tilt and weather. The Wi-Fi symbol should never sit on top of the eyes.
- [ ] Ask for a 20-second timer and wait for the bell. Try a second timer and cancel it by voice.
- [ ] Choose a time two minutes ahead and say “Set an alarm for ...” with AM or PM. Check the OLED and Alarms panel. Verify the chime, snooze and dismissal. Set a second one-time alarm, cancel by voice and check the three weekly slots are unchanged.
- [ ] Check the custom wake phrase status in Overview with Talk only enabled and disabled.
- [ ] Build a playlist without USB and export the JSON. Reopen it on desktop, check each direct link, then save selected slots over USB. Keep links out of reports.
- [ ] In offline mode verify spiral eyes, stars and tilt. In Diagnostics check red, green, then blue. Test onboard and external lighting separately. Power down before rewiring Touch B to RX. Check both swipes.
- [ ] Stop playback. Hold Talk for over two seconds to go online. Verify Talk chat, then use Teach. Tap to record before each sample. Check that three samples save and try five wake-ups. Note the last prompt for any failure.
- [ ] Enable weather with city coordinates if desired. Ask “Show the clock”, “Show weather” and “Switch to pet mode”. Verify the screen during speech. Check that a Wi-Fi interruption shows an animation, then restore Wi-Fi.
- [ ] Test USB network changes and phone settings independently. Change the nap delay on the phone and verify it after resetting. Save no credentials in the report.
- [ ] Leave personal streaming off for the first audio test. Optionally enable it and check the double-tap handoff to voice. Repeat a scheduled alarm, snooze and dismissal.
- [ ] If temperatures stay normal, test sustained conversation and idle for 30 minutes, then longer under supervision. Repeat three cold boots. Record any unexpected restart, stuck audio, unusual warmth or lost settings.
- [ ] With a working FAT32 card, try offline MP3 and WAV, custom reactions and an alarm file. Mark untested if unavailable.

## Earlier builds and extended checks

These are checks to run on a physical Waveshare ESP32-S3-Zero. The boxes represent work to verify on your own assembly.

## Before connecting power

- [ ] Verify 4 MB flash and 2 MB Quad PSRAM, a 128 × 64 I²C SSD1306, common ground and 3.3 V GPIO signals.
- [ ] Compare every wire against the [default wiring table](../README.md#default-wiring) or your previously saved pin map.
- [ ] Keep the amplifier speaker terminals separate from ground. Leave the external strip disconnected for the first boot.
- [ ] Save a flash backup in [PiP Studio](https://adwaithjayan.github.io/PiP/). Store it privately. Check the target version before confirming.

## Optional historical comparisons

Only use this section to investigate a regression. Start with the default pin map. In [PiP Studio](https://adwaithjayan.github.io/PiP/), choose each version in order. Back up first. When offered, **Update PiP** keeps compatible settings. **Install PiP** clears settings. Record the version and result for each row. Save custom pin changes until the last test so older versions can use the original wiring.

| Done | Version | Check on the S3-Zero |
| --- | --- | --- |
| ☐ | [v1.0](https://adwaithjayan.github.io/PiP/?version=v1.0) | Face, touch, shake, countdown, microphone playback and Talk. |
| ☐ | [v1.1](https://adwaithjayan.github.io/PiP/?version=v1.1) | Built-in RGB modes and optional external pixel. |
| ☐ | [v1.2 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.1) | Connect device, original pin map, clock, swipe and 24 kHz PCM `/LUMI.WAV`. |
| ☐ | [v1.2 Beta 2](https://adwaithjayan.github.io/PiP/?version=v1.2.0-beta.2) | Diagnostics, nickname, calibration and `/PIP/MUSIC/START.WAV`. |
| ☐ | [v1.3 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.3.0-beta.1) | MP3, WAV, library order, pause, pet sounds and custom clips. |
| ☐ | [v1.4 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.4.0-beta.1) | Preserved settings, scheduling, chime, alarm song, snooze and OLED motion. |
| ☐ | [v1.5 Beta 1](https://adwaithjayan.github.io/PiP/?version=v1.5.0-beta.1) | Personal playlist, Wi-Fi playback, physical controls, voice handoff and offline fallback. |

Run the detailed checks below on the newest build. Earlier firmware only includes the features available at its release.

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

## v1.4 alarms and OLED motion

- [ ] Compare v1.3 and v1.4 nickname, calibration, SD and sound settings after an app-only upgrade. Confirm alarms start disabled on a fresh install.
- [ ] Verify UTC offset, save any changes and restart. Sync the time. Set an alarm two minutes ahead with today selected. Check the swinging bell, clock, speaker and light if enabled.
- [ ] Tap Touch A and check the sleeping moon. Confirm a single repeat after five minutes. Press Talk and verify the alarm stops. Check that it stays off for the rest of that minute.
- [ ] Choose a library track while paused and save it to a second slot. Stop playback and use Test alarm. Try Studio snooze and cancel. Test the numbered alarm file option with and without the file. Confirm missing audio uses the chime.
- [ ] Restart with the card in place, verify saved alarm choices and check the clock before rescheduling. Confirm timed ringing stops after a minute. Disable test alarms when finished.
- [ ] Verify weather setup and offline animations. With Wi-Fi connected, enable weather and check the moving scene and temperature against local conditions. Check the countdown bell separately.

## Network boot

- [ ] Release Talk and reset. Use the temporary Wi-Fi password on the OLED if setup is needed. Check that voice chat works with Talk before teaching a new wake phrase.
- [ ] Try the personal wake phrase in quiet surroundings and check for false triggers during ordinary conversation. **Forget phrase** clears the trained pattern.
- [ ] Try “Show the clock” and “Switch to pet mode” after waking the assistant. Confirm a normal reset restores Wi-Fi.
- [ ] If weather is enabled, verify the temperature for the chosen location. No location is required for clock mode.

## v1.5 personal playlist

In Beta 2 enable **Allow personal Wi-Fi playback** before testing.

- [ ] After upgrading from v1.4, verify the nickname, pins, saved alarms and SD settings. Boot online. Check time and lower the speaker volume.
- [ ] Save two direct HTTPS links to your own audio, one MP3 and one 16-bit PCM WAV. Keep USB connected for diagnostics. Play each and check sound, OLED title, elapsed time and dropouts.
- [ ] Try tap to pause, double Volume + to skip, Talk for previous and double Volume − to stop. Test repeat and shuffle separately. Confirm the tracks survive a normal restart.
- [ ] Enable voice preference. Wake PiP, say “Play my music” and check that a saved track starts. Stop and repeat with “Play track two”. Verify voice chat still works after stopping.
- [ ] Try a missing file and confirm PiP remains responsive. Remove the test slot. Check a scheduled alarm interrupts the player and that pet-only boot still plays SD files.
- [ ] When reporting problems, share only the format, displayed status and firmware version. Keep URLs, tokens, private audio and backups out of issues.

## Recovery

If PiP becomes unreachable, close the serial monitor, hold BOOT, tap RESET and release BOOT. Reconnect using **Connect to flash**. A full installation clears stored settings. Disconnect power and restore default wiring before booting firmware that uses the original assignments. Never post a flash backup or pairing code in an issue.
