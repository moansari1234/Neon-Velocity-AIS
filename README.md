<div align="center">

# NEON VELOCITY

**Android C++20 Synthwave Rhythm Racer**

[![Build Android APK](https://github.com/moansari1234/Neon-Velocity-AIS/actions/workflows/build-apk.yml/badge.svg)](https://github.com/moansari1234/Neon-Velocity-AIS/actions/workflows/build-apk.yml)
[![Latest APK](https://img.shields.io/badge/Download-Latest_APK-00F0FF?logo=android&logoColor=white)](https://github.com/moansari1234/Neon-Velocity-AIS/releases/latest)
![Platform](https://img.shields.io/badge/Android-8.0%2B_(API_26--35)-3DDC84?logo=android&logoColor=white)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![OpenGL ES 3.0](https://img.shields.io/badge/OpenGL_ES-3.0-5586A4?logo=opengl&logoColor=white)

<br/>

![Neon Velocity Gameplay Preview](docs/images/neon-velocity-hero.jpg)

*Ride curved neon highways synced to every beat — built with C++20, OpenGL ES 3.0, Google Oboe, KissFFT, and Dear ImGui.*

</div>

---

<!-- APK_DOWNLOADS_START -->
## Downloads (Latest APK)

> **Latest Build:** [`d96d611`](https://github.com/moansari1234/Neon-Velocity-AIS/actions/runs/50140922671) · Built **2026-12-17 19:45 UTC** · **Signed (Fallback Key)** · [View Workflow Run](https://github.com/moansari1234/Neon-Velocity-AIS/actions/runs/50140922671)

| Package | Size | Direct Download | Notes |
| :--- | :--- | :--- | :--- |
| **Release APK** | 11.8 MB | [**Download `neon-velocity-release.apk`**](https://github.com/moansari1234/Neon-Velocity-AIS/releases/download/latest/neon-velocity-release.apk) | Signed (Fallback Key) — install directly on Android 8.0+ |
| **Release Bundle** | 10.8 MB | [**Download `neon-velocity-release.aab`**](https://github.com/moansari1234/Neon-Velocity-AIS/releases/download/latest/neon-velocity-release.aab) | Signed (Fallback Key) Android App Bundle |
| **Debug APK** | 17.0 MB | [**Download `neon-velocity-debug.apk`**](https://github.com/moansari1234/Neon-Velocity-AIS/releases/download/latest/neon-velocity-debug.apk) | Debuggable build for local testing |
<!-- APK_DOWNLOADS_END -->

---

## Highlights

- **Race to Any Beat** — Play **5 built-in procedural synthwave tracks**, import local **MP3 / WAV / OGG** files, or race live **YouTube Music** streams with real-time beat prediction and Tap-BPM fallback.
- **Audio-Reactive 3D Worlds** — **5 distinct maps**, **4 procedural vehicles**, **6 neon palettes** + custom paint/neon slots, HDR `RGBA16F` Bloom + ACES tonemapping, and **Low / Medium / High** scaling up to **120 Hz**.
- **Polished Arcade Menu UI** — Custom **Orbitron** & **Rajdhani** typography, frosted glass HUD/menu cards, procedural vector icons, and a left-docked main menu that keeps the live 3D car and sunset highway unobstructed.
- **Built for Tight Sync** — Low-latency **Google Oboe** audio clock, interactive `-200 ms` to `+200 ms` calibration, and crisp Android haptic feedback.
- **Play Your Way** — **4 race modes** (*Standard*, *Zen*, *Hardcore*, *Cinematic*) with **Swipe**, **Split-Tap**, **Direct 3-Lane Drag Bar**, keyboard, and gamepad controls.

---

## Build & Install Locally

```bash
# Build APKs & App Bundle
./gradlew assembleDebug assembleRelease bundleRelease

# Install debug APK onto a connected device
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Every push to GitHub automatically runs the C++20 Catch2 test suite, compiles and signs the Release APK and Release AAB (using `RELEASE_KEYSTORE_BASE64`, `RELEASE_STORE_PASSWORD`, `RELEASE_KEY_ALIAS`, and `RELEASE_KEY_PASSWORD` repository secrets when configured, or a consistent fallback key otherwise), uploads build artifacts, updates the **`latest`** Release, and refreshes the download table above.

---

## Documentation

| Document | Contents |
| :--- | :--- |
| **[`docs/INFO.md`](docs/INFO.md)** | Architecture, audio/rendering pipelines, tech stack, repository tree, build/test commands, and CI details |
| **[`HANDOFF.md`](HANDOFF.md)** | Complete design specification, physics/scoring formulas, and QA invariants |
