# Contributing to PiP 2

Use the [build and test guide](README.md#build-and-test) for ESP-IDF and the self-contained Studio installer. Keep the application independent of assistant accounts, microphone input and AI services. Document any change to the external network requests or stored preferences.

Test the affected device logic and editor. Report which [hardware checks](docs/hardware-check.md) ran on a real board. Keep backups, credentials, URLs with tokens, location data and generated builds out of commits.

Develop PiP 2 on `main`. The `release/v1.5` branch preserves the final voice-enabled release at `v1.5.0`. Keep it unchanged. Mark 2.0 builds as prereleases until hardware validation is complete.
