# PiP releases

## v2.0.0-alpha.5 · Hardware testing

- Add short-term play memory, favorite activities, energy, affection, expressive chirps, day and night routines, curiosity and an occasional invitation to play. The session resets on restart.
- Show live personality meters and a memory reset button in USB Studio. Leave taught touch, motion and voice patterns in their separate storage.
- Add optional sound play. Allow it in Studio and triple-press Action for a single round of up to 10 seconds. The S3 checks short bursts locally and never saves a recording.
- Add Alpha 4 to the recognized upgrade paths and keep PiP 1.5.0 as the stable release.

## v2.0.0-alpha.4 · Hardware testing

- Add Giggle, Nuzzle and Drowse with automatic reactions to repeated taps, strokes, soothing after a shake and optional tilt.
- Teach a distinct two-touch rhythm for each reaction using one or two pads. An independent 80-byte classifier learns timing, pad order and optional tilt on the S3.
- Add OLED prompts and USB Studio controls for teaching, pausing, resuming and forgetting rhythms. Automatic reactions have their own switch.
- Keep trained motion and voice patterns on compatible app-only updates. Retain the earlier firmware choices in Studio and keep v1.5.0 as the stable release.

## v2.0.0-alpha.3 · Hardware testing

- Teach Peekaboo, Dance and Kiss from three tilt examples each. Training and recognition run on the S3 using an 80-byte nearest-centroid model.
- Add animated OLED training prompts, progress in USB Studio and controls to pause, cancel, resume or forget a gesture. The microphone stays independent.
- Keep touch, shake and offline voice available. Recognized 1.5.0, Alpha 1 and Alpha 2 boards can update through Studio after saving a backup.

## v2.0.0-alpha.2 · Hardware testing

- Scan both pads every 5 ms with immediate visual feedback. Remove the post-gesture lockout and the gap between strokes and holds. Add a wink for Touch B and directional swipes.
- Teach four local commands with a physical Action press for each example. PiP stores sound patterns on the device. USB Studio supports teaching, cancellation, removal and microphone gain.
- Keep Alpha 1 available for installations without microphone input.

## PiP Studio

- Choose 2.0 Alpha, 1.5 Stable, 1.0 or 0.5 under Firmware. USB settings open in the matching 1.5 or 2.0 editor.
- The finished v1.5.0 source is preserved on `release/v1.5`. Development continues on `main`.

## v2.0.0-alpha.1 · Development

- Standalone ESP-IDF build for the Waveshare S3-Zero. No local or cloud AI, microphone input or assistant account.
- Wi-Fi starts disabled. Connect for optional music streaming, city weather and time sync. The phone editor uses a separate temporary hotspot.
- Action replaces Talk. Repeat shakes for a grumpy reaction and use a stroke to calm PiP.
- USB Studio for PiP 2.0 includes an offline installer with settings-preserving upgrades from verified v1.5.0 images.
- See the [hardware checklist](docs/hardware-check.md) for remaining physical tests. The public stable release is still v1.5.0.

## v1.5.0 · Stable

- Promote the Beta 4 feature set and update the OLED, phone setup and USB version to 1.5.0. Firmware behaviour and saved settings are unchanged.
- Make this release the default in PiP Studio. Keep the original OLED pet as v0.5 and the RGB milestone as v1.0. Their full release tags are `v0.5.0` and `v1.0.0`. Both firmware images retain their original checksums.
- Archive the intermediate builds and retain their checksums for settings-preserving upgrades.
- Build, host and flasher tests passed. Hardware verification is still open for voice, heat, alarms and microSD.

<details>
<summary>Archived prerelease history</summary>

## v1.5.0-beta.4

- Set and cancel a local countdown or one-time alarm by voice while online. Check the OLED confirmation. Weekly slots remain separate.
- Give the startup and lost Wi-Fi animations their own frames, away from the regular eyes.
- Build a private six-track playlist without USB. Generate direct links from filenames for files already uploaded to a public Supabase bucket. Save selected slots over USB.
- Remove the cloud account editor from the website and phone setup. Clarify the custom wake phrase status. Prior releases remain archived.
- This is a hardware test release. v1.1 remains the stable default.

## v1.5.0-beta.3

- Adjust raw microphone gain before clipping. Check clipped samples in Diagnostics. Test low-frequency filtering, WebRTC noise reduction and a Talk-only setting in USB Studio or Wi-Fi setup.
- Control the external strip independently by voice, USB or phone. PiP also registers an external LED tool in the device session.
- Tap both pads together for a hug. Directional swipes and single-pad strokes remain separate.
- Prepare private drafts for four XiaoZhi tabs in Studio. An optional desktop helper fills supported visible form controls. Review and save in XiaoZhi. No live account access is included.
- Hardware, heat, voice and SD tests remain open. The default stable firmware stays at v1.1.

## v1.5.0-beta.2

- Tap Touch A or use Record sample for each wake example. Quiet captures give retry feedback. PiP shows its own version at startup.
- More English command variations select the clock, weather, lights or pet mode. A requested screen stays visible during speech. Shake for spirals and stars, tilt to move the eyes and look for the animated lost-connection symbol.
- USB Studio can queue a preferred Wi-Fi network. The password-protected setup hotspot adds a mobile settings editor. Hold Talk when idle in pet mode to start Wi-Fi.
- Touch B can use RX (GPIO44). GPIO43 remains reserved for boot output. The onboard light uses RGB order with independent enable. External pixels keep GRB.
- Personal streaming is now opt-in. Double-tap Touch A while streaming to request a conversation. A short startup buffer for decoded speech helps absorb jitter. Physical audio stability, thermal behavior, Wi-Fi, microphone and SD checks remain pending.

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

</details>

## v1.0 · RGB lighting (formerly v1.1)

Added onboard and optional case lighting with Mood, Status and Off modes.

## v0.5 · Original OLED pet (formerly v1.0)

Introduced the OLED pet, touch and motion input, a local timer, microphone playback and XiaoZhi conversations.
