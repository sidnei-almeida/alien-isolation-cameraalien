# Changelog

## 1.0.1 (2026-11-30)

- **Shorter turn cooldown:** `IntervaloMs` now defaults to 100 ms (was 600). A new turn also waits until QuickTurn's
  push has been gone for 3 frames, so its tail can't start a double turn even at 0.
- The left stick hand-back after a turn now runs on its own clock (700 ms after the turn ends), so a short cooldown
  doesn't bring back QuickTurn's ~650 ms stick block.

## 1.0.0 (2026-11-30)

First public release.

- **Camera inertia control** (`[Camera] Inercia`, default `0`): the view stops with the stick instead of drifting
  after you let go. `1` restores the stock feel.
- **Quick turn** (`[GiroRapido]`): when the QuickTurn mod starts a turn, CameraAlien turns the camera 180° itself in
  `DuracaoMs` (350 ms) on an eased curve, keeps Amanda still while turning, hands the real left stick back at the
  end (`LiberarAntesMs`, `TrasDepoisDeMs`) and blocks a second turn for `IntervaloMs` (600 ms).
- **Right stick deadzone fix** (`[Analogico] CorrigirZonaMorta`, off by default): replaces the game's measured 31%
  radial deadzone with `ZonaMorta` (8%).
- **Diagnostics** (`[Diagnostico] Ativo`, off by default): raw stick against camera input, per frame.
- Every patch site byte-checked at startup; the ini reloads while the game runs.
