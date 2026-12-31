# PiP 2.0 Alpha 3 · Hardware checklist

Use the **2.0 installer** on the Waveshare ESP32-S3-Zero. Check the wiring with power disconnected and start with low speaker volume. Disconnect for unusual heat, smoke or repeated resets. Never post your flash backup, passwords, location or track URLs.

## First boot

- [ ] Save the private 4 MB flash backup. Check the firmware label before flashing.
- [ ] Confirm the OLED face appears without pairing. No microphone is required.
- [ ] In Studio, verify the saved pins and idle status. Make sure Wi-Fi stays off across a power cycle before saving a network.
- [ ] Try tap, double tap, nap and wake, quick strokes and two-pad hugs if fitted. Shake twice 3 to 8 seconds apart, then stroke. Check the dizzy, grumpy and affectionate reactions.
- [ ] Check pet sounds, speaker level, onboard LED and optional external LED. Try the OLED and LED checks in Diagnostics.

## Motion gestures

- [ ] If upgrading Alpha 2, verify the pin layout, network preference and any trained voice commands survived **Update PiP**.
- [ ] In Diagnostics, verify the OLED and MPU6050 are detected. Stop music and finish voice training. Leave slack in the cable and hold the board by the edges.
- [ ] In Pet & touch → Motion gestures, choose Teach for Peekaboo. When prompted, lean about 30° left, then return in one second. Repeat for three accepted examples. Check that the paws appear on the OLED.
- [ ] Teach Dance with a right tilt and Kiss with a forward nod. Try each five times from the same starting pose. Record correct, missed and wrong reactions. Repeat a gesture within 18 seconds to check the extra animation.
- [ ] Disconnect Studio and test with Wi-Fi disabled. Leave PiP on the desk, nudge it lightly and move it normally. Record any unintended reactions. A deliberate shake should still trigger the usual dizzy or grumpy face.
- [ ] Pause and resume gestures. Cancel retraining with Action. Confirm the old movement still works after reset. Forget one reaction and check that the other two still work.
- [ ] If no MPU6050 is fitted, skip gesture training. Confirm Studio explains the missing sensor and touch still works.

## Touch and voice

- [ ] Open Diagnostics and tap A ten times about one second apart. Compare visible reactions with pad readings. For one pad, disable the second pad. Confirm TTP223 momentary active-high operation, common GND, 3V3 and correct GPIO.
- [ ] Try a half-second stroke followed immediately by one tap. Check single, double, triple and hold separately. If B is fitted and enabled, check B alone for a wink, both together for a hug and swipes in each direction.
- [ ] With Wi-Fi disabled and no commands saved, press Action. Expect hearts. Connect an INMP441 with L/R grounded and choose Teach under Pet & touch. Verify teaching waits for the physical button.
- [ ] Press Action, wait for SPEAK NOW and say “Show the clock”. Repeat for three accepted samples. Try the phrase after a restart, then try silence and unrelated speech. Check for false matches. Test the other three commands and confirm a second timer request leaves the countdown running.
- [ ] Cancel during retraining and confirm the old command still works. Forget all commands, reset and check Action gives hearts. Keep your full backups private.

## Network and privacy

- [ ] Hold Action for two seconds and release. Use the OLED password to join the phone hotspot. Open http://192.168.4.1 and save a 2.4 GHz network. Press RESET.
- [ ] Check the current time and UTC offset. With weather disabled, verify no city request is made. Enable weather and set coordinates in Studio. Save, reset and double-press Volume + to reach the weather page.
- [ ] Enable Wi-Fi playback. Save a direct HTTPS MP3 or PCM WAV link. Start from Studio and then with a double press of Action. Check pause, previous, next, volume and stop.
- [ ] Interrupt Wi-Fi, check the disconnected animation and confirm local touch still works. Reconnect and try the track again.
- [ ] If available, inspect your router's connection log. Expect network setup, DNS and time sync, then Open-Meteo or your chosen music host only when those features are used. Check for unexpected assistant connections.
- [ ] Hold Action while resetting, release when the face appears, then reset normally. Confirm Wi-Fi stays off. Re-enable in Studio when desired.

## Time and playback

- [ ] Triple-tap Touch A. Confirm the five-minute countdown, chime and bell animation. Try cancellation.
- [ ] Sync the clock, then test a weekly alarm, five-minute snooze and Action to stop. Try while music is playing.
- [ ] With a working FAT32 card, check SD scanning and MP3/WAV playback, a custom pet sound and an alarm file. Repeat with Wi-Fi enabled. Mark this skipped if no card is available.
- [ ] Run on a stable supply for 20 minutes. Check temperature, sound glitches and unexpected resets.

Record firmware label, wiring changes, the steps that failed and what happened. Redact any private settings.
