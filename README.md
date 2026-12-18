# plasma-mobile-back-gesture

Android's back gesture for Plasma Mobile: swipe from the left or right screen edge towards the centre, with Android's
arrow animation and haptic tick, and `KEY_BACK` when you let go.

Part of the unofficial [Pixel 6 port of Nura (formerly postmarketOS)](https://github.com/Rocho-EL-Locho/pixel6-nura-postmarketos-unofficial).
Issues go to the main project.

> [!IMPORTANT]
> Code and text in this repository were written largely with AI (Claude). Nura, postmarketOS and KDE
> do not accept AI-generated contributions of this kind: do not submit anything from here to them, not even in
> parts or rewritten, and do not ask them for help with it. This is not an official project of Nura, postmarketOS,
> KDE or Google.

## What it does

The gesture mirrors Android's SystemUI (AOSP main) as closely as Plasma Mobile allows:

- **Recognition** follows `EdgeBackGestureHandler`: the touch must start in the outer 30 dp and not in the bottom
  48 dp; it counts as a back swipe once it moves horizontally further than 6 dp (touch slop 8 dp x 0.75) and more
  horizontally than vertically; it is given up after 250 ms (`gestures.back_timeout`), when it turns vertical or when a
  second finger touches the screen.
- **State machine and thresholds** follow `BackPanelController` (GONE, ENTRY, ACTIVE/INACTIVE, COMMITTED/CANCELLED):
  trigger 16 dp, deactivation and reactivation 32 dp, progress distance 412 dp, minimum 0.3 s active before the
  inactive animation.
- **Animation** follows `BackPanel` and `EdgePanelParams`: rounded background and arrow drawn as a layer-shell overlay
  with Android's spring constants and target sizes (fixed Material 3 base colours instead of Material You).
- **Haptics** copy the Pixel's vibrator HAL for the CS40L25: a tick when the gesture becomes active, a softer tick
  when you pull back, with Android's volume maths and the device calibration.

## How the parts work together

- **KWin plugin `backgesture-edge`** (`kwin-plugin/`, C++) keeps taps at the edge for the app. A touch that starts at
  the edge first goes to the app as usual; only when it turns out to be a swipe does the plugin cancel it for the app
  (like Android's `pilferPointers`) and report the swipe over D-Bus. It does nothing while the service is not running.
- **Service `plasma-mobile-back-gesture`** (`src/back-gesture`, Python, GTK 4 and gtk4-layer-shell) listens to the
  plugin, runs the state machine, draws the arrow, plays the haptics and sends `KEY_BACK` through uinput.
- **KWin script `backgesture`** (`kwin-script/`) is the fallback when KWin does not accept the plugin. It reserves a touch
  edge of 30 dp (`[ScreenEdges] TouchTarget`) so the swipe never reaches the app, and the service reads the finger itself
  from the touchscreen (evdev). Taps at the edge are lost in that mode, and the script is unloaded while the on-screen
  keyboard is open. The service picks the mode at start and switches the script on or off through the KWin config key
  `backgestureEnabled` in the `[Plugins]` group of `kwinrc`.

**The plugin must be rebuilt for every KWin version.** It uses KWin's private headers and only fits the exact version
it was built against; KWin refuses to load it otherwise. Until you rebuild it, the service falls back to the script.

## Current state

Written for the Google Pixel 6 (`oriole`) running Nura/postmarketOS with Plasma Mobile. The Pixel 6 values are
constants at the top of `src/back-gesture` ("Pixel 6 defaults"); other phones need the overrides below, and the same
density and edge values in `kwin-plugin/edge.cpp`, which has no overrides.

Environment overrides (put them in a drop-in for the user unit, `systemctl --user edit plasma-mobile-back-gesture`):

| Variable | Default | Meaning |
|---|---|---|
| `BACK_GESTURE_TOUCH` | `fts` | evdev name of the touchscreen (fallback mode only) |
| `BACK_GESTURE_SIZE` | `1080x2400` | touch coordinates = panel pixels, portrait, `WxH` |
| `BACK_GESTURE_DENSITY` | `2.625` | Android density (px per dp) of the phone |
| `BACK_GESTURE_HAPTICS` | `/sys/class/leds/vibrator` | sysfs directory of the CS40L25 vibrator |
| `BACK_GESTURE_HAPTICS_CAL` | `/var/lib/oriole/haptics.cal` | written by `oriole-haptics-calibration` from [oriole-system](https://github.com/Rocho-EL-Locho/oriole-system), copy of `persist/haptics/cs40l25a.cal` (`v_click`, `v_tick`); built-in defaults if missing |
| `BACK_GESTURE_TICK_INDEX` | `2` | waveform index of the active tick (EFFECT_TICK) |
| `BACK_GESTURE_TICK_BACK_INDEX` | `9` | waveform index of the pull-back tick (PRIMITIVE_TICK) |

## Install

Dependencies: KWin, `py3-evdev`, `py3-cairo`, `py3-gobject3`, `gtk4`, `gtk4-layer-shell`; to build the plugin also
`extra-cmake-modules`, `kwin-dev` and Ninja.

```sh
# Python service, KWin script, user unit, udev rule, wants link
make install DESTDIR=/ PREFIX=/usr

# KWin plugin, built separately and again after every KWin update
cd kwin-plugin
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr && cmake --build build && DESTDIR=/ cmake --install build
```

`make install` links the unit into `graphical-session.target.wants`, so it starts with the next Plasma session. The unit
only runs under KDE (`XDG_CURRENT_DESKTOP`). The KWin script path used by the keyboard handling in fallback mode is fixed
at `/usr/share/kwin/scripts/backgesture`.

Installed files:

- `/usr/lib/plasma-mobile-back-gesture/back-gesture`
- `/usr/lib/systemd/user/plasma-mobile-back-gesture.service` (and the `graphical-session.target.wants` link)
- `/usr/lib/udev/rules.d/72-plasma-mobile-back-gesture.rules` (uinput and touchscreen for the seat user, vibrator
  attributes for the group `feedbackd`)
- `/usr/share/kwin/scripts/backgesture/`
- the KWin plugin `backgesture-edge` under `kwin/plugins`

## Turning it off

```sh
systemctl --user disable --now plasma-mobile-back-gesture
```

The KWin plugin then intercepts nothing, because it only acts while the service owns its D-Bus name.

## Tests

`make check` compiles the program, checks the shell script and the JSON files and runs the unit tests for the haptics
maths, the springs and the state machine (`tests/test_back_gesture.py`, GTK and evdev stubbed). `tests/edge-test.sh`
starts a separate, invisible KWin and feeds fake touches through it to see what the app and the service receive; it needs
a built and installed plugin and runs without a phone.

## Documentation

German, with Android's values and sources: [docs/bedienung/2026-12-14-zurueck-geste.md](https://github.com/Rocho-EL-Locho/pixel6-nura-postmarketos-unofficial/blob/main/docs/bedienung/2026-12-14-zurueck-geste.md)

## License

GPL-2.0-or-later, see `LICENSE`; each file keeps its own SPDX line.
