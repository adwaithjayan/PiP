# Contributing to PiP

Use the [build guide](README.md#build-and-test) to prepare the pinned framework. Make changes under `firmware/`, `flasher/` or `tools/`. Keep the generated checkout private and out of commits.

Run `sh tools/test.sh` for device logic and build the S3-Zero image after firmware changes. For Studio changes, run `npm ci && npm run site` in the flasher folder and run `python3 tools/test_studio.py` from the root with Playwright and Chromium available. Include a regression test for a bug fix.

Describe how you tested your change and which items on the [hardware checklist](docs/hardware-check.md) still need physical testing. Preserve earlier release images and the USB handshake for supported devices. Keep backups, credentials, voice features and location data out of issues and pull requests.
