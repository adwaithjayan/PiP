# PiP 2.0 Alpha 1 · Hardware checklist

Use the **2.0 installer** on the Waveshare ESP32-S3-Zero. Check the wiring with power disconnected and start with low speaker volume. Disconnect for unusual heat, smoke or repeated resets. Never post your flash backup, passwords, location or track URLs.

## First boot

- [ ] Save the private 4 MB flash backup. Check the firmware label before flashing.
- [ ] Confirm the OLED face appears without pairing. No microphone is required.
- [ ] In Studio, verify the saved pins and idle status. Make sure Wi-Fi stays off across a power cycle before saving a network.
- [ ] Try tap, double tap, nap and wake, quick strokes and two-pad hugs if fitted. Shake twice 3 to 8 seconds apart, then stroke. Check the dizzy, grumpy and affectionate reactions.
- [ ] Check pet sounds, speaker level, onboard LED and optional external LED. Try the OLED and LED checks in Diagnostics.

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
