# Changelog

## Unreleased (1.1.0)

- **Cinematic smoothing** (`[Cinematico]`, off by default): smooths the turn speed like a fluid-head tripod. The view
  eases into a pan (`AceleracaoMs`) and out of it (`FrenagemMs`), and never glides more than `ParadaMaxGraus` after you
  let go, so fast flicks still stop short. Frame-rate independent (2 ms sub-steps). Off during quick turns and with
  the mouse.
- While the smoothing is on, the game's own 0.1 s acceleration ramp (it restarts at 25% speed every time the stick
  crosses 10%) is held at its end, so slow pans no longer hitch.
- **Right stick response curve** (`[Analogico] Expoente`, default `1.0` = linear): turn speed = stick travel ^
  `Expoente`, so above 1 the first part of the travel is slower and fine aim uses more of the stick, while full travel
  is still full speed. Applies live, with or without `CorrigirZonaMorta`.
- **Steam Input layout** in `extras/steam-input/`: right stick with its own 4% round deadzone, linear, full output at
  98%; meant for `CorrigirZonaMorta = 1` with `ZonaMorta = 0.01`.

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
