# Changelog

## 1.0.0 (2026-12-18)

First release as a separate repository. The program and the KWin script moved out of the device package
`device-google-oriole` (subpackage `zurueck`), the KWin plugin out of `kwin-rand-google-oriole`. Behaviour is unchanged;
everything was translated to English and renamed:

- Program `oriole-zurueck` is now `plasma-mobile-back-gesture` (installed as
  `/usr/lib/plasma-mobile-back-gesture/back-gesture`); user unit `oriole-zurueck.service` is now
  `plasma-mobile-back-gesture.service`; udev rule `72-oriole-zurueck.rules` is now `72-plasma-mobile-back-gesture.rules`.
- KWin script `oriole-zurueck` is now `backgesture`; its KWin config key `oriole-zurueckEnabled` (group `[Plugins]`) is
  now `backgestureEnabled`.
- KWin plugin `oriole-rand` is now `backgesture-edge` (plugin id and library).
- D-Bus: bus name and application id `org.oriole.Zurueck` is now `org.oriole.BackGesture`; interface
  `org.oriole.Rand` and object path `/org/oriole/Rand` are now `org.oriole.BackGestureEdge` and
  `/org/oriole/BackGestureEdge`; signals `Beginn`, `Bewegt`, `Oben`, `Abbruch` are now `Begin`, `Moved`,
  `Up`, `Cancel`.
- The Pixel 6 specific values (touchscreen name, vibrator path, calibration file, waveform indices, screen size,
  density) are now clearly marked constants at the top of the program with environment overrides
  (`BACK_GESTURE_TOUCH`, `BACK_GESTURE_HAPTICS`, `BACK_GESTURE_HAPTICS_CAL`, `BACK_GESTURE_TICK_INDEX`,
  `BACK_GESTURE_TICK_BACK_INDEX`, `BACK_GESTURE_SIZE`, `BACK_GESTURE_DENSITY`). The defaults are the old values.
- Migrating from the device package: `systemctl --user disable --now oriole-zurueck`, then enable the new unit.
  Remove the old `oriole-zurueckEnabled` line from `~/.config/kwinrc`.
