# Black Dragon on Apple Silicon

This is an experimental local build. The standalone app ran a live Second Life session on an M4 Pro running macOS 27.2.1 with the 27.2 SDK. The renderer reported OpenGL 4.1 Metal. The viewer still uses OpenGL.

## Build and run

Use an Apple Silicon Mac with the Command Line Tools, Git and a native Python 3 installation. Python 3.13 was used for the initial build. Close any running local copy before rebuilding. From the repository root, run

```sh
./scripts/build-macos-arm64.sh
open "macOS-build/Black Dragon.app"
```

The first run installs Python tools into the project's `.venv`, downloads the dependencies listed in `autobuild.xml`, and builds with Ninja. The initial build directory occupied about 12 GB, plus download caches and the standalone app. Set `CMAKE_BUILD_PARALLEL_LEVEL` to reduce the default six parallel jobs if needed.

Use the copy in `macOS-build`. Inside a `build-darwin-*` directory the viewer intentionally uses source-tree skins, which can hide packaging errors. Ninja builds create the Cocoa window and menus in code. Xcode builds retain the XIB path. The local build uses OpenAL and the open-source physics implementation. Its ad hoc signature is for local use. This is not a notarized installer.

## Game Controls

See [the Xbox layout, calibration and FlyCam guide](macos-game-controls.md).
The Mac build uses the SDL3 library and controller font from the pinned Second Life packages. After building, run the virtual controller test with `python3 scripts/test-macos-gamecontrol.py`. This uses the compiled controller code and an in-memory settings store. It does not sign in or change your saved preferences.

## Checks

```sh
.venv/bin/python scripts/verify-macos-arm64.py "macOS-build/Black Dragon.app"
codesign --verify --strict "macOS-build/Black Dragon.app"
```

The verifier checks the arm64 slice of the viewer, SLPlugin, browser, media and audio libraries. It compares the bundled camera presets, poser and snapshot layouts, selected shaders, icon and settings to the checkout. Mac Preview 5 uses native WebRTC only. See [Voice Safety](macos-voice.md) for microphone approval, local playback and nearby recovery. The GLB importer includes [the official rotation fix](https://github.com/secondlife/viewer/pull/6627).

Look under `~/Library/Application Support/BlackDragon/logs/` for the newest BlackDragon log. A successful launch reaches `STATE_LOGIN_WAIT`. Check for shader compile or link errors, especially volumetric light and SMAA T2x. The original login page may report an HTTP 400 for its external Streamable video.

## In-world acceptance checks

- Sign in directly in the viewer. Confirm the region, avatar textures and inventory load.
- Switch among camera presets, adjust field of view, then test fullscreen and return to windowed mode.
- Pose your own avatar, reset the pose and check camera control again.
- Compare shadows, depth of field, volumetric lighting and anti-aliasing in a fixed scene.
- Capture a window-sized image and a 3840 × 2160 PNG. Check the large preview, saved dimensions, focus, transparency and tile seams.
- Test WebRTC voice and media, then quit and reopen to check persistence.

The first Mac test covered startup, the browser plugin handshake, shutdown, relaunch, user sign-in, live world rendering and a local 2560 × 1320 RGB PNG without the interface or HUDs. Command–Shift–S opened Snapshot. The large preview rendered correctly after minimizing Snapshot. A subsequent build places both windows on the same layer so Preview can come to the front. This last change still needs an in-world retest.

The remaining checks include 4K export, pose editing, camera preset switching, graphics comparisons, voice, and other M-series models.

## Make a disk image

Run `./scripts/package-macos-arm64.sh 1` from the repository root. Replace 1 with the Mac build number. The script stages a separate app, adds the Applications shortcut, and creates a compressed DMG plus a SHA-256 checksum under `macOS-build`. It refuses to overwrite an existing disk image. Use the matching source commit for the release tag.
