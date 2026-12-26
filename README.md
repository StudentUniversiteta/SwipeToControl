# Swipe to Control

Open macOS Control Center with a two-finger swipe from either edge of your trackpad.

![Deployment target: macOS 13+](https://img.shields.io/badge/macOS-13%2B-555555) [![MIT license](https://img.shields.io/badge/license-MIT-blue)](LICENSE) [![macOS build](https://github.com/StudentUniversiteta/SwipeToControl/actions/workflows/build.yml/badge.svg)](https://github.com/StudentUniversiteta/SwipeToControl/actions/workflows/build.yml)

**[Releases and downloads](https://github.com/StudentUniversiteta/SwipeToControl/releases)** · [Build from source](#building-from-source)

<p align="center">
  <img src="docs/settings.webp" width="460" alt="Swipe to Control settings with Control Center on the right edge and Notification Center on the left">
</p>

## Features

- Choose the left edge, right edge, or both.
- Keep Control Center on the right and move Notification Center to the left.
- Launch at login and choose whether to show the Dock and menu bar icons.
- Follow the system language or select English or Russian.

## Installation

1. On an Apple Silicon Mac, look for the `arm64` app ZIP under [Releases](https://github.com/StudentUniversiteta/SwipeToControl/releases). If only source code is available, [build the app locally](#building-from-source).
2. Unzip the archive, move `SwipeToControl.app` to Applications, then open it. Builds made with the included Makefile are ad hoc signed and not notarized by Apple.
3. In **System Settings → Privacy & Security → Accessibility**, enable Swipe to Control. Use **+** to add it if missing. Reopen the app if the permission status doesn't update.
4. If you choose **Right** or **Both**, turn off **Notification Center** in **System Settings → Trackpad → More Gestures**. This disables the gesture only. Notifications still arrive.

The deployment target is macOS 13. The original gesture prototype was tested on a MacBook Air M3 running macOS 27.2.

## Usage

Swipe inward with two fingers from the **right edge** by default. Lift both fingers before repeating.

| Swipe from | Left edge | Right edge |
| --- | --- | --- |
| Right | Optional Notification Center | Control Center |
| Left | Control Center | Available for the macOS gesture |
| Both | Control Center | Control Center |

To use both panels, choose **Right** and enable **Move Notification Center to the left edge**. This option is off by default. If a panel doesn't open, check that **Fn+C** opens Control Center and **Fn+N** opens Notification Center.

Both icons are hidden by default. Open the app again in Finder to change settings or quit. Closing the window keeps gestures active. Use the globe menu to change the language.

## Known limitations

- The pointer may briefly jump when a swipe starts on the MacBook case and crosses onto the trackpad.
- With **Reduce cursor jumps (Beta)** enabled, one-finger movement from the case may lag or stop responding. Two-finger back and forward navigation in browsers such as Chrome may also be disrupted, even near the center of the trackpad. Turn off the option if either issue occurs.
- Short or slow horizontal movements near an active edge can feel delayed.

## Building from source

With Xcode Command Line Tools and a recent macOS SDK installed, run these commands from the repository root.

```sh
make app
open build/SwipeToControl.app
```

For regular use, quit any running copy and run `make install` to build and open the app in `~/Applications`. Rebuilding may require granting Accessibility access again.

Run `make test` for simulated contacts and synthetic Core Graphics event sequences on macOS. Tests do not install a global event tap or send input to other apps.

## How it works

The SwiftUI and AppKit interface uses a C callback to read the default trackpad through Apple's private MultitouchSupport framework. Compatibility may change with macOS updates. The app has no third-party dependencies, telemetry, network requests or persistent touch history.

<details>
<summary>Gesture recognition and event handling</summary>

Start one finger within the outer 14% of the trackpad and the other within the outer 35% on the same side. Move both inward by about 5% of the pad width within 0.55 seconds.

The scroll filter activates once two contacts qualify. It queues up to 128 events for up to 560 ms. A match discards the queue, suppresses remaining scroll and momentum events, and sends Fn+C or Fn+N once. Rejected gestures replay queued events in order.

A confirmed swipe restores the pointer position recorded at first contact and suppresses movement until lift, with a 1.5-second safety timeout. Touch frames and pointer events arrive independently, so the cursor can move briefly before recognition.

</details>

## Uninstall

Disable launch at login, quit the app, remove its Accessibility permission and move it to the Trash. Restore the macOS Notification Center gesture if desired.

## License

[MIT](LICENSE)
