# no-display-capture

A [NotProton](https://github.com/notproton) plugin for macOS that stops Wine (`winemac.drv`) from blanking secondary monitors or forcing monitor mode/refresh-rate switches when running Windows games on a multi-monitor setup.

---

## Why This Exists

When running Windows games through CrossOver / NotProton on macOS with more than one display (for example, gaming on an external ultrawide while keeping a MacBook's internal display open), some games black out every other screen the moment they start.

In `winemac.so`, there are two separate call sites to CoreGraphics' `CGCaptureAllDisplays()`:

1. **Fullscreen window capture** (`updateFullscreenWindows`), guarded by `HKCU\Software\Wine\Mac Driver\CaptureDisplaysForFullscreen`. Setting this key to `"N"` disables this path.
2. **Display mode changes** (`setDisplayMode:`, triggered by `ChangeDisplaySettingsEx`), which calls `CGCaptureAllDisplays()` **unconditionally** whenever the mode requested by the game does not match macOS's current `CGDisplayMode`.

Because `CGCaptureAllDisplays()` places an opaque black shield across *every* display attached to the system—not just the target monitor—any secondary display goes completely black for the duration of the session.

This triggers constantly on modern macOS setups even when the game's resolution matches your monitor's logical resolution:

- **Refresh-rate mismatch:** Your monitor is set to 144 Hz / 160 Hz, and the game requests 60 Hz (e.g., GTA V Enhanced resets `<RefreshRate>` to `60` in `settings.xml` on launch).
- **HiDPI / BetterDisplay scaling mismatch:** With `RetinaMode=0` (NotProton's default), Wine compares a 1× LoDPI mode against macOS's active 2× HiDPI mode. `displayMode:matchesMode:` returns false, `winemac.so` calls `CGCaptureAllDisplays()` + `CGDisplaySetDisplayMode()`, and every other screen blacks out.

Editing game config files or Wine registry keys does not prevent this for games that validate/overwrite their video config at startup or insist on calling `ChangeDisplaySettingsEx`.

---

## How `no-display-capture` Works

`no_display_capture.dylib` is a small universal (`x86_64` + `arm64`) C library injected into Wine via NotProton's plugin system (`DYLD_INSERT_LIBRARIES`). It uses macOS's `__DATA,__interpose` section (`DYLD_INTERPOSE`) to intercept CoreGraphics display-capture and mode-switching calls made by `winemac.so`:

| Interposed Symbol | Behavior | Purpose |
|---|---|---|
| `CGCaptureAllDisplays` | Returns `kCGErrorSuccess` | Prevents macOS from shielding/blacking out secondary displays. |
| `CGCaptureAllDisplaysWithOptions` | Returns `kCGErrorSuccess` | Same as above for options variant. |
| `CGDisplayCapture` / `CGDisplayCaptureWithOptions` | Returns `kCGErrorSuccess` | Blocks single-display capture calls. |
| `CGDisplaySetDisplayMode` | Returns `kCGErrorSuccess` | Keeps your monitor at its native macOS resolution, HiDPI scaling, and refresh rate (no flicker or 60 Hz downgrade). |
| `CGReleaseAllDisplays` / `CGDisplayRelease` | Returns `kCGErrorSuccess` | Matching no-ops on focus loss / exit. |
| `CGRestorePermanentDisplayConfiguration` | No-op | Prevents display reconfiguration on Alt-Tab / exit. |
| `CGShieldingWindowLevel` | Returns `kCGMainMenuWindowLevel + 1` (`25`) | See note below. |

### Why `CGShieldingWindowLevel` Returns `25`

Because `CGCaptureAllDisplays()` returns `kCGErrorSuccess`, `winemac.so` believes displays are captured and places fullscreen windows at `CGShieldingWindowLevel() + 1`:

- Returning the real `CGShieldingWindowLevel()` (`2147483628`) puts the game above Cmd+Tab, Spotlight, and system UI.
- Returning `kCGNormalWindowLevel` (`0`) puts the game at level `1`, which is *below* the macOS menu bar (`kCGMainMenuWindowLevel = 24`), leaving the menu bar stuck across the top of the game.
- Returning `kCGMainMenuWindowLevel + 1` (`25`) makes `winemac.so` set the window level to **`26`**—the exact same level (`0x1a`) `winemac.so` uses for uncaptured fullscreen windows. That covers the menu bar (`24`) and Dock (`20`) cleanly while staying below Cmd+Tab and Spotlight.

---

## Requirements

- macOS (tested on Apple Silicon with CrossOver Preview 27 / NotProton)
- Xcode Command Line Tools (`xcode-select --install`) for `clang` and `codesign`
- NotProton installed

---

## Build & Install

```sh
make install
```

This compiles a universal (`x86_64` + `arm64`) binary at `build/no_display_capture.dylib`, ad-hoc signs it (`codesign -f -s -`), and copies both files into NotProton's plugins directory:

- `~/Library/Application Support/notproton/plugins/no_display_capture.dylib`
- `~/Library/Application Support/notproton/plugins/no_display_capture.conf`

### Verify Interposition

```sh
make test
```

Builds a temporary `x86_64` binary, runs it under Rosetta with `DYLD_INSERT_LIBRARIES` and `NO_DISPLAY_CAPTURE_DEBUG=1`, calls `CGCaptureAllDisplays()`, and asserts `CGDisplayIsCaptured(CGMainDisplayID()) == 0` and `CGShieldingWindowLevel() == 25`.

### Uninstall

```sh
make uninstall
```

---

## Enabling in Steam / NotProton

Pick either method per game:

1. **NotProton UI in Steam:** Right-click the game in Steam → **Properties → Compatibility / NotProton** → turn on **Keep Secondary Displays On**.
2. **Steam Launch Options:** Right-click the game → **Properties → General → Launch Options**:
   ```sh
   NOTPROTON_NO_DISPLAY_CAPTURE=1 %command%
   ```

Tip: If you plan to click apps on your secondary display while the game runs, turn off **Pause on Focus Loss** in the game's settings.

---

## Debugging

The dylib is silent by default. To confirm it loaded and intercepted calls, add `NO_DISPLAY_CAPTURE_DEBUG=1` to your game's Launch Options:

```sh
NOTPROTON_NO_DISPLAY_CAPTURE=1 NO_DISPLAY_CAPTURE_DEBUG=1 %command%
```

Then check the game's Wine log:

```sh
grep no_display_capture "$HOME/Library/Application Support/notproton/launchers/<appid>/notproton-wine.log"
```

Expected output when a game tries to capture displays or switch modes:

```text
[no_display_capture] loaded pid=...
[no_display_capture] blocked CGCaptureAllDisplays()
[no_display_capture] blocked CGDisplaySetDisplayMode()
```

---

## Limitations & Notes

- **No physical mode switching:** Because `CGDisplaySetDisplayMode` is stubbed, games that rely on physically lowering your monitor's resolution (instead of scaling internally or rendering at desktop resolution) will render inside your current desktop mode. Set the game's resolution to match your monitor's logical resolution.
- **Rosetta (`x86_64`) vs FEX (`arm64`):** NotProton injects plugin dylibs via `DYLD_INSERT_LIBRARIES` on Rosetta `x86_64` runners and via `NOTPROTON_PLUGIN_LIBS` / `npload.so` on ARM64/FEX runners. The dylib is built universal (`x86_64` + `arm64`), though `DYLD_INTERPOSE` requires `DYLD_INSERT_LIBRARIES` at process launch (Rosetta).
- **Non-invasive:** Does not modify game executables, CrossOver bundles, or Wine binaries. Everything lives in NotProton's plugin directory and can be toggled off per game or removed with `make uninstall`.

---

## License

MIT — see [LICENSE](LICENSE).
