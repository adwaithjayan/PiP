# PiP releases

## v1.5.0-beta.1

- Studio adds **My music**, with six saved direct HTTPS links and independent online playback preferences. The player reads MP3 and 16-bit PCM WAV audio in chunks without an SD card.
- Play a specific slot, pause, skip, stop, repeat or shuffle. The OLED shows the title and playback status.
- Recognized English requests such as “Play my music” and “Play track two” can select the personal playlist. XiaoZhi provides the speech transcript. The preference can be disabled.
- Studio keeps links out of readback and profile exports. Private flash backups can include saved links.
- Added host and browser tests for fragmented audio, invalid links, voice commands, switching tracks and older releases. S3 Wi-Fi, voice handoff and audio output still need hardware verification.

## v1.4.0-beta.1

- The OLED uses a swinging bell for alarms and the countdown, a moon for snooze, and animated weather scenes with daytime and nighttime variations.
- Studio adds three weekly alarms with individual weekdays, times and sounds. Each slot saves separately from the hardware profile.
- Choose a chime, numbered file or library track in pet-only mode. Tap to snooze for five minutes or press Talk to stop. Online audio alerts wait for idle.
- Tests cover schedule boundaries, invalid time, track selection, USB fallback, OLED motion and upgrades from v1.3. Physical verification is pending. See the [combined checklist](docs/hardware-check.md).

## v1.3.0-beta.1

- Browse up to 96 microSD tracks from PiP Studio. Play MP3 and 16-bit PCM WAV files in pet-only mode with pause, skip, repeat and shuffle.
- Use touch and physical buttons for transport controls. The OLED shows the track name or pause state.
- Choose a built-in voice and volume for eight offline reactions. Override individual sounds with short WAV files in `/PIP/SOUNDS/`.
- Keep v1.2 Beta 2 hardware settings and store audio preferences separately. Studio detects the two earlier beta protocols.
- Host and browser tests cover file handling, library limits, playback controls and settings. Physical S3 verification is pending.

## v1.2.0-beta.2

- PiP Studio now has separate firmware, hardware, diagnostic and customization pages.
- Versioned settings preserve the original pin map and add assistant nicknames, display configuration, audio limits, gesture timing and a nap delay. The browser checks the saved configuration and can export a JSON copy.
- New tests cover nickname parsing, calibration bounds, settings migration, Web Serial and older firmware.
- MicroSD checks report card space. An explicit action creates missing directories on FAT32. Playback checks /PIP/MUSIC/START.WAV first and then /LUMI.WAV.
- This prerelease needs [hardware verification](docs/hardware-check.md).

## v1.2.0-beta.1

Added USB pin configuration, experimental personal wake detection, swipe gestures, clock, weather, voice commands and pet-only WAV playback.

## v1.1

Added onboard and optional case lighting with Mood, Status and Off modes.

## v1.0

Introduced the OLED pet, touch and motion input, a local timer, microphone playback and XiaoZhi conversations.
