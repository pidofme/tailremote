# Development, Packaging & Testing

This document covers building TailRemote from source, signing/notarizing macOS releases, and running end-to-end tests.

---

## Build from Source

### macOS
Requires Xcode Command Line Tools (Swift 5.10+) on Apple Silicon (macOS 13.0+):

```sh
./macos/install.sh
open ~/Applications/TailRemote.app
```

This builds `TailRemote.app`, installs it to `~/Applications/TailRemote.app`, and symlinks the CLI to `/opt/homebrew/bin/tailremote`.

Settings are persisted in `~/Library/Application Support/TailRemote/settings.json`.

### Windows
Requires CMake 3.24+ and Visual Studio 2022 Build Tools. See [windows/README.md](../windows/README.md) for full Windows setup and build instructions:

```powershell
.\windows\build.ps1 -Architecture x64
```

### Arch Linux and CachyOS

Build the native Wayland host from the repository root. The Linux build uses system OpenSSL.

```sh
sudo pacman -S --needed base-devel cmake ninja pkgconf wayland wayland-protocols libpipewire wl-clipboard curl openssl
cmake -S linux -B linux/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build linux/build
ctest --test-dir linux/build --output-on-failure
```

#### Niri on Wayland

Run the host in a logged-in Niri session. Niri 26.04 provides `wl_output` v4, `zwlr_screencopy_manager_v1`, `zwlr_virtual_pointer_manager_v1` v2 and `zwp_virtual_keyboard_manager_v1`. The host also needs a working VA-API or NVENC encoder. On AMD, check that `mesa` and `libva` are installed and the user can access the render node.

```sh
niri msg -j outputs
./linux/build/tailremote up --web-dir ./web
# In a second terminal
./linux/build/tailremote status
```

For a packaged install, `systemctl --user enable --now tailremote-host.service` starts the host with `niri.service` or the Hyprland session. If upgrading an already enabled unit, run `systemctl --user reenable tailremote-host.service` and restart it to update the startup links. If no displays appear, check `WAYLAND_DISPLAY`, `NIRI_SOCKET` and `XDG_CURRENT_DESKTOP` in the host environment. A manually launched compositor can start `tailremote up` directly.

The viewer initially selects the focused output. Switch between active connectors in the display menu. The host uses the current mode for pixels and refresh rate, preserves Niri’s logical dimensions for fractional scaling, and binds the pointer to the selected `wl_output`. Disconnecting that output ends its capture. Select another output to reconnect.

Niri supports existing screens. Creating virtual displays, changing modes and identifying individual drop targets require Hyprland. Files dropped onto the Niri desktop go to Downloads. Clipboard and explicit file transfers use the existing Wayland paths.

### Slim WebRTC Source Build (macOS Benchmark / Receiver Harness Only)
Production macOS, Windows, and Linux builds use the in-tree C `tailrtc/` engine. If you want to run the macOS head-to-head `MediaTransport` benchmark against libwebrtc M158 as a reference receiver:

```sh
# macOS: build slim WebRTC.xcframework for the reference receiver / benchmark harness
./scripts/webrtc/build-macos.sh
TAILREMOTE_WEBRTC_LOCAL_PATH=/path/to/WebRTC.xcframework swift test --package-path macos
```

---

## Packaging & Notarization (macOS Release)

To build a signed `.dmg` and `.zip` for distribution (requires a `Developer ID Application` certificate):

```sh
# One-time setup for Apple notarization credentials
xcrun notarytool store-credentials tailremote \
  --apple-id <your-apple-id> \
  --team-id <YOUR_TEAM_ID> \
  --password <app-specific-password>

# Build, sign with hardened runtime, notarize, and staple
NOTARY_PROFILE=tailremote ./macos/release.sh
```

Output artifacts are written to `macos/dist/`.

---

## End-to-End Tests

With a virtual display active on macOS, run the visual input fixture on the host:

```sh
swift tests/e2e/input-fixture.swift
```

On the viewer machine (Chrome + Node.js 22+):

```sh
HEADED=1 node tests/e2e/viewer.mjs "$HOST_URL/display/virtual" --fixture
```
