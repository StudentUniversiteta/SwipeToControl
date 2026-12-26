# Swipe to Control 0.9.0

Swipe inward with two fingers from the right, left, or either edge of the trackpad to open macOS Control Center. The default is the right edge. Both the Dock and menu bar icons are hidden by default.

## Build and run

Use a Mac with Xcode Command Line Tools and a recent macOS SDK. The deployment target is macOS 13. The original gesture prototype was tested on a MacBook Air M3 running macOS 27.2.

```sh
make app
open build/SwipeToControl.app
```

For regular use, run `make install` to build, copy to ~/Applications and open the app. Quit any previous copy first. Use a stable location before granting permissions or enabling launch at login. Local builds are ad hoc signed. Rebuilding may require granting access again.

1. Verify that Fn+C opens Control Center and Fn+N opens Notification Center.
2. In the first-run window, open Accessibility settings under Privacy & Security. Add the app with the + button if necessary, enable it and return to the app. If access does not update, quit and reopen.
3. For Right or Both, turn off Notification Center in System Settings → Trackpad → More Gestures. Notifications remain enabled.
4. Choose Right and enable “Move Notification Center to the left edge” to open Notification Center with an inward swipe from the left. This switch is off by default and ignored in Left and Both modes. Left and Both assign the left edge to Control Center.
5. Swipe inward with two fingers. For the custom recognizer, start one finger in the outer 14% of the trackpad and the other within the same outer 35%. Move both inward by about 5% of the pad width within 0.55 seconds. Lift both fingers before repeating.

**Reduce cursor jumps (Beta)** is experimental and off by default. It tries to keep the pointer steady when swiping from the MacBook case onto the trackpad.

The globe menu in the upper right lets you choose **System Default**, **English**, or **Русский**. The default follows the macOS language and falls back to English for unsupported languages. Changes apply immediately and persist across launches. A banner at the top explains when Accessibility access is missing.

Open the running app again in Finder or click its optional menu bar icon to change settings or quit. Closing the window keeps the listener running. Login registration uses macOS Login Items and may need approval in System Settings.

## Known limitations

- The pointer may briefly jump when a swipe starts on the MacBook case and crosses onto the trackpad.
- With **Reduce cursor jumps (Beta)** enabled, one-finger movement from the case may lag or stop responding. Two-finger back and forward navigation in browsers such as Chrome may also be disrupted, even near the center of the trackpad. Turn off the option if either issue occurs.

## Implementation and limits

SwiftUI and AppKit provide the interface. A C callback reads the default device through Apple's private MultitouchSupport framework. The scroll event tap stays disabled until two contacts qualify for an edge swipe. It switches off on rejection, a new unrelated touch, or the end of momentum. A timeout covers missing end events. During recognition it temporarily queues phased trackpad scroll events while an edge swipe is undecided. A match discards the queue, filters the remaining scroll and momentum, and sends Fn+C or Fn+N once. Rejected gestures replay queued events in order. Short or slow horizontal movements starting at an enabled edge can therefore feel delayed. The queue is bounded to 128 events and times out after 560 ms.

The recognizer remembers the pointer position at first contact. A confirmed swipe restores that position and suppresses pointer movement until lift, with a 1.5-second safety timeout. A brief shift is possible before recognition. Touch frames and scroll events arrive independently. Timing, simultaneous pointing devices, browser navigation and private framework compatibility need hardware testing on each macOS release. No third-party libraries, telemetry, network requests or persistent touch history.

Run `make test` for simulated contacts and, on macOS, synthetic Core Graphics scroll sequences. Tests do not install a global tap or send input to other apps.

## Remove

Disable launch at login, quit from settings, remove the Accessibility grant and trash the app. Restore the Notification Center gesture if desired.

[MIT license](LICENSE)
