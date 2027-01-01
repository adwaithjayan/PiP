# PiP 2.0 Alpha 5 · Hardware checklist

Use the **2.0 installer** on the Waveshare ESP32-S3-Zero. Check the wiring with power disconnected and start with low speaker volume. Disconnect for unusual heat, smoke or repeated resets. Never post your flash backup, passwords, location or track URLs.

## First boot

- [ ] Save the private 4 MB flash backup. Check the firmware label before flashing.
- [ ] Confirm the OLED face appears without pairing. No microphone is required.
- [ ] In Studio, verify the saved pins and idle status. Make sure Wi-Fi stays off across a power cycle before saving a network.
- [ ] Try tap, double tap, nap and wake, quick strokes and two-pad hugs if fitted. Shake twice 3 to 8 seconds apart, then stroke. Check the dizzy, grumpy and affectionate reactions.
- [ ] Check pet sounds, speaker level, onboard LED and optional external LED. Try the OLED and LED checks in Diagnostics.

## Alpha 5 personality

- [ ] Upgrade using **Update PiP** after saving a backup. Check your pins, alarms, network preference, voice commands, motion gestures and Alpha 4 touch rhythms. A full install clears settings.
- [ ] Open **Pet & touch → Personality**. Confirm Personality is on and sound play is off on first use. No microphone is needed for the rest of the personality tests.
- [ ] Try repeated taps about a second apart. Watch affection rise, energy fall and the favorite appear. Switch to frequent strokes and check that the favorite can change. Try the learned gestures and look for a star flourish.
- [ ] Play until PiP yawns. Let it rest. Check energy rises and a long press still controls sleep. Try **Reset play memory** and confirm saved gestures still work. Restart and check fresh session values.
- [ ] With a 90-second nap delay and daytime clock, leave PiP idle on the face page. Watch for a glance, one play invitation after about 45 seconds and the usual nap. Confirm the invitation never wakes PiP.
- [ ] With a valid local clock, watch for a sunrise greeting between 6 and 11 am and a moon between 9 pm and 6 am. Check that nighttime suppresses spontaneous invitations. Skip any time window you cannot check.
- [ ] Try Curious, Purr, Bounce and Yawn at low volume under Expression sounds. Turn sounds off and restart to check silent behavior. Confirm alarms and playing music still take priority.
- [ ] Toggle Personality off and back on. Verify trained gestures and the separate automatic touch switch still work.

## Optional sound game

- [ ] Only with an INMP441 and OLED fitted, allow sound play in Studio. Check the mic stays idle until you triple-press the physical Action button. No voice training is required.
- [ ] At MIC ON  CLAP, clap once. Try five rounds. Count detected claps, misses and responses to unrelated noises. Confirm the indicator clears on detection and after about 10 seconds of quiet.
- [ ] Start another round, press Action once to cancel, then try cancelling by touching A. Verify alarms interrupt listening. Disable sound play and confirm a triple press no longer starts it.
- [ ] Check the normal Action single press for offline commands or hearts, and double press for music. Report any unexpected starts.

## Touch rhythms and automatic reactions

- [ ] With PiP idle, tap A three times about one second apart for Giggle. Try three rapid taps separately and check the five-minute timer starts and cancels.
- [ ] Stroke A twice for Nuzzle. Shake, wait a moment and stroke A again. If an MPU6050 is present, tilt gently while stroking A for Drowse. Confirm a yawn finishes on its own and a long press still toggles sleep.
- [ ] In **Pet & touch → Touch rhythms**, turn automatic reactions off. Choose **Teach** for Giggle. At **TOUCH TWICE**, tap A for about 0.15 seconds, release for 0.2 seconds, touch for 0.7 seconds and release. Wait for the next prompt. Repeat for three accepted examples.
- [ ] Try the learned rhythm five times, leaving about three seconds between attempts. Note correct, missed and wrong reactions. Try the reversed timing, a single tap, a long hold and a triple. None should trigger the learned Giggle.
- [ ] Teach Nuzzle with the reversed rhythm and Drowse with two longer strokes. Optional tests include switching A and B in a sequence and adding a repeatable tilt. Try with one pad and no MPU6050 if available.
- [ ] Disconnect Studio, restart and check recognition offline. Pause learned rhythms and enable automatic reactions. Confirm they operate independently. Resume, cancel a new lesson with Action and check that the old rhythm remains. Forget one rhythm and check the others still work.
- [ ] During music and an alarm, verify pause, snooze and dismiss take priority. During training, confirm examples never start the timer or put PiP to sleep.

## Motion gestures

- [ ] In Diagnostics, verify the OLED and MPU6050 are detected. Stop music and finish voice training. Leave slack in the cable and hold the board by the edges.
- [ ] In Pet & touch → Motion gestures, choose Teach for Peekaboo. When prompted, lean about 30° left, then return in one second. Repeat for three accepted examples. Check that the paws appear on the OLED.
- [ ] Teach Dance with a right tilt and Kiss with a forward nod. Try each five times from the same starting pose. Record correct, missed and wrong reactions. Repeat a gesture within 18 seconds to check the extra animation.
- [ ] Disconnect Studio and test with Wi-Fi disabled. Leave PiP on the desk, nudge it lightly and move it normally. Record any unintended reactions. A deliberate shake should still trigger the usual dizzy or grumpy face.
- [ ] Pause and resume gestures. Cancel retraining with Action. Confirm the old movement still works after reset. Forget one reaction and check that the other two still work.
- [ ] If no MPU6050 is fitted, skip motion training. Confirm Studio explains the missing sensor and touch still works.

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
